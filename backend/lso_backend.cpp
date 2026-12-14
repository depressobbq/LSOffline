// Los Santos Offline — Standalone Authoritative Multi-Player Local Backend Server
// Runs natively on Linux alongside GTA V (Story Mode -nobattleye):
//   - 127.0.0.1:47510 (UDP Telemetry): receives live script calls, audio/cutscene/interior/web
//     events, and ROS->Local telemetry from LSO.asi.
//   - 127.0.0.1:47511 (UDP Authoritative RPC): required session, economy, RP, Story Activity,
//     and Heist authority with multi-player / multi-character UUID persistence:
//       HELLO / HEARTBEAT / PING / LIST_CHARS
//       TX_SPEND / TX_EARN / TX_BUY_PROP / TX_BUY_VEH / TX_DEPOSIT
//       GET_ECONOMY / GET_TUNABLE / GET_ACTIVITIES / ACT_START / ACT_COMPLETE
//       HEIST_LIST / HEIST_START_PREP / HEIST_COMPLETE_PREP / HEIST_START_FINALE / HEIST_COMPLETE_FINALE
//
// Editable config files in data/config/ (hot-reloadable via 'reload' console command):
//   - data/config/server.ini      (ports, server name, logging, persistence paths)
//   - data/config/economy.ini     (global prices, payouts, real-world RP rates, rules)
//   - data/config/activities.ini  (17 Story Mode & side activities: enabled, payout, RP, cooldown)
//   - data/config/heists.ini      (6 scaffolded Heists: setup cost, preps, finale cash & RP)

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <shellapi.h>
#include <sys/stat.h>
using sock_t = SOCKET;
#define CLOSE_SOCK(s) ::closesocket(s)
#define MKDIR_DIR(d) ::_mkdir(d)
#define IS_TTY_STDIN() (::_isatty(::_fileno(stdin)) != 0)
#else
#include <arpa/inet.h>
#include <dirent.h>
#include <limits.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
using sock_t = int;
#define INVALID_SOCKET (-1)
#define CLOSE_SOCK(s) ::close(s)
#define MKDIR_DIR(d) ::mkdir((d), 0755)
#define IS_TTY_STDIN() (::isatty(STDIN_FILENO) != 0)
#endif

#include "admin_ui.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

volatile sig_atomic_t g_running = 1;
void OnSignal(int) { g_running = 0; }
#ifdef _WIN32
BOOL WINAPI OnConsoleCtrl(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT || ctrlType == CTRL_CLOSE_EVENT) {
        g_running = 0;
        return TRUE;
    }
    return FALSE;
}
#endif

// ANSI Colors
constexpr const char* C_RESET  = "\033[0m";
constexpr const char* C_BOLD   = "\033[1m";
constexpr const char* C_DIM    = "\033[2m";
constexpr const char* C_RED    = "\033[31m";
constexpr const char* C_GREEN  = "\033[32m";
constexpr const char* C_YELLOW = "\033[33m";
constexpr const char* C_BLUE   = "\033[34m";
constexpr const char* C_MAG    = "\033[35m";
constexpr const char* C_CYAN   = "\033[36m";

struct GtaoModuleInfo {
    std::string script;
    std::string subsystem;
    std::string status; // NATIVE_LOADED, OFFLINE_DRIVER, STUBBED_ROS, NOT_HOOKED_YET
    int lines = 0;
    bool hasRosNet = false;
    std::string assets;

    uint64_t callCount = 0;
    std::string lastDetail;
    std::string lastResult;
    std::string lastTime;
};

struct RosCallRecord {
    std::string category;
    std::string name;
    uint64_t count = 0;
    std::string lastPayload;
};

struct TransactionRecord {
    uint64_t id = 0;
    std::string time;
    std::string playerUuid;
    std::string type;     // SPEND, EARN, BUY_PROP, BUY_VEH, DEPOSIT, SP_ACT, HEIST_PREP, HEIST_FIN, ADMIN
    std::string item;
    int64_t deltaCash = 0;
    int64_t deltaRp = 0;
    int64_t balanceAfter = 0;
    std::string status;   // APPROVED / DENIED
};

struct SpActivityConfig {
    std::string id;
    std::string name;
    std::string script;
    bool enabled = true;
    int64_t payout = 15000;
    int64_t rp = 1500;
    int cooldownSec = 15;
    uint64_t totalServerRuns = 0;
};

struct HeistConfig {
    std::string id;
    std::string name;
    std::string script;
    bool enabled = true;
    int64_t setupCost = 25000;
    int prepCount = 2;
    int64_t prepPayout = 25000;
    int64_t prepRp = 2500;
    int64_t finalePayout = 250000;
    int64_t finaleRp = 6000;
    int cooldownSec = 60;
    std::vector<std::string> prepNames;
};

struct PlayerActivityStat {
    int completions = 0;
    int64_t bestScore = 0;
    int bestTimeSec = 0;
    uint64_t lastCompletedEpoch = 0;
};

struct PlayerHeistState {
    uint32_t prepMask = 0;
    bool setupPaid = false;
    int completions = 0;
    int bestTimeSec = 0;
    uint64_t lastFinaleEpoch = 0;
};

struct PlayerRecord {
    std::string uuid;        // Deterministic hash UUID: lso-xxxxxxxx-xxxxxxxx
    std::string playerId;    // Client profile identifier
    std::string accountId;   // Owner account key (supports multiple characters per player)
    std::string displayName = "Los Santos Citizen";
    int charSlot = 0;

    int64_t bank = 250000;
    int64_t cash = 25000;
    int64_t rp = 0;
    int rank = 1;

    std::set<std::string> ownedProps;
    std::map<std::string, std::string> propTypeById;
    std::map<std::string, PlayerActivityStat> activityStats;
    std::map<std::string, PlayerHeistState> heistStats;

    uint64_t lastHeartbeatEpoch = 0;
    bool online = false;
    bool banned = false;
    std::string banReason;
};

std::string NowTimeStr() {
    auto now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

bool FileExists(const std::string& p) {
    struct stat st{};
    return (::stat(p.c_str(), &st) == 0);
}

std::string Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}

std::vector<std::string> Split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim)) out.push_back(item);
    return out;
}

// Deterministic 64-bit UUID hash (FNV-1a + SplitMix64 avalanche) for player/character differentiation
std::string HashPlayerUuid(const std::string& rawKey) {
    if (rawKey.rfind("lso-", 0) == 0 && rawKey.size() == 21 && rawKey[12] == '-') {
        return rawKey;
    }
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : rawKey) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ULL;
    }
    h ^= (h >> 30);
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= (h >> 27);
    h *= 0x94d049bb133111ebULL;
    h ^= (h >> 31);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "lso-%08x-%08x",
                  static_cast<uint32_t>(h >> 32),
                  static_cast<uint32_t>(h & 0xFFFFFFFFULL));
    return buf;
}

// Authentic GTA Online cumulative RP thresholds — exact 1..99 table & 100..8000 formula
// extracted from Rockstar's decompiled freemode.c:167278-167594 (func_2140).
int64_t RpThresholdForRank(int rank) {
    static constexpr int64_t kExact[100] = {
        0,       // unused (0)
        0,       800,     2100,    3800,    6100,    9500,    12500,   16000,   19800,   24000,   // 1..10
        28500,   33400,   38700,   44200,   50200,   56400,   63000,   69900,   77100,   84700,   // 11..20
        92500,   100700,  109200,  118000,  127100,  136500,  146200,  156200,  166500,  177100,  // 21..30
        188000,  199200,  210700,  222400,  234500,  246800,  259400,  272300,  285500,  299000,  // 31..40
        312700,  326800,  341000,  355600,  370500,  385600,  401000,  416600,  432600,  448800,  // 41..50
        465200,  482000,  499000,  516300,  533800,  551600,  569600,  588000,  606500,  625400,  // 51..60
        644500,  663800,  683400,  703300,  723400,  743800,  764500,  785400,  806500,  827900,  // 61..70
        849600,  871500,  893600,  916000,  938700,  961600,  984700,  1008100, 1031800, 1055700, // 71..80
        1079800, 1104200, 1128800, 1153700, 1178800, 1204200, 1229800, 1255600, 1281700, 1308100, // 81..90
        1334600, 1361400, 1388500, 1415800, 1443300, 1471100, 1499100, 1527300, 1555800           // 91..99
    };
    if (rank <= 1) return 0;
    if (rank > 8000) rank = 8000;
    if (rank < 100) return kExact[rank];
    int64_t v0 = rank - 99;
    int64_t v1 = (v0 * v0 + 1) / 2;
    return 1555800 + v0 * 28500 + v1 * 50;
}

// Authentic GTA Online max health scaling (freemode.c:442006-442026)
int MaxHealthForRank(int rank) {
    if (rank >= 99) return 328;
    if (rank >= 79) return 310;
    if (rank >= 59) return 292;
    if (rank >= 39) return 274;
    if (rank >= 19) return 256;
    return 238;
}

int ComputeRankFromRP(int64_t totalRp) {
    if (totalRp < 800) return 1;
    int lo = 1, hi = 8000;
    while (lo < hi) {
        int mid = lo + (hi - lo + 1) / 2;
        if (RpThresholdForRank(mid) <= totalRp) lo = mid;
        else hi = mid - 1;
    }
    return lo;
}

std::string ResolveDataDir(const std::string& cliArg) {
    if (!cliArg.empty() && FileExists(cliArg + "/gtao_modules.tsv")) return cliArg;
    if (FileExists("./data/gtao_modules.tsv")) return "./data";
    if (FileExists("../data/gtao_modules.tsv")) return "../data";

#ifdef _WIN32
    char exeBuf[MAX_PATH] = {};
    DWORD len = ::GetModuleFileNameA(nullptr, exeBuf, MAX_PATH);
    if (len > 0) {
        std::string exePath(exeBuf, len);
        auto slash = exePath.find_last_of("\\/");
        if (slash != std::string::npos) {
            std::string exeDir = exePath.substr(0, slash);
            if (FileExists(exeDir + "/data/gtao_modules.tsv")) return exeDir + "/data";
            if (FileExists(exeDir + "/../data/gtao_modules.tsv")) return exeDir + "/../data";
        }
    }
#else
    char exeBuf[PATH_MAX] = {};
    ssize_t len = ::readlink("/proc/self/exe", exeBuf, sizeof(exeBuf) - 1);
    if (len > 0) {
        exeBuf[len] = '\0';
        std::string exePath(exeBuf);
        auto slash = exePath.find_last_of('/');
        if (slash != std::string::npos) {
            std::string exeDir = exePath.substr(0, slash);
            if (FileExists(exeDir + "/data/gtao_modules.tsv")) return exeDir + "/data";
            if (FileExists(exeDir + "/../data/gtao_modules.tsv")) return exeDir + "/../data";
        }
    }
#endif
    return cliArg.empty() ? "./data" : cliArg;
}

struct PropertyDataRow {
    std::string id;
    std::string extCoord;   // x,y,z,h
    std::string intCoord;   // x,y,z,h
    std::string exitCoord;  // x,y,z
    std::string termCoord;  // x,y,z
    std::string dropCoord;  // x,y,z
    std::string primaryIpl;
    std::string unsetupSets;
    std::string entitySets;
};

struct CutsceneDataRow {
    std::string key;
    std::string cutsceneName;
    int64_t pbMale = 0;
    int64_t pbFemale = 0;
    int useOrigin = 0;
    std::string originCoord; // x,y,z,h
    std::string extraIpl;
    std::string extraIntCoord; // x,y,z
    std::string extraSets;
    std::string secondaryEntities;
};

struct SpawnDataRow {
    std::string category;
    std::string id;
    std::string x, y, z;
    std::string model;
    int guards = 0;
    std::string enemyModel;
    std::string weapon;
    std::string label;
};

struct InteractionDataRow {
    std::string scope;
    std::string action;
    std::string x, y, z, radius;
    std::string label;
    std::string helpText;
    int64_t cashDelta = 0;
    int64_t rpReward = 0;
};

struct ShopDataRow {
    std::string kind;     // "shop" or "item"
    std::string shopType; // customs, clothing, convenience, ammunation
    std::string id;
    std::string x, y, z, radius;
    int sprite = 0;
    int color = 0;
    std::string label;
    int64_t price = 0;
    std::string extra;
};

class BackendServer {
public:
    static constexpr uint16_t kDefaultPort = 47510;
    static constexpr uint16_t kDefaultRpcPort = 47511;

    uint16_t telemetryPort = kDefaultPort;
    uint16_t rpcPort = kDefaultRpcPort;
    std::string serverName = "Los Santos Offline Local Server";
    std::string motd = "Welcome to Los Santos Offline";
    bool allowAdminCommands = true;
    bool trackSpActivities = true;
    bool verboseStream = true;

    std::string resolvedDataDir;
    std::string configDir;
    std::string serverConfigPath;
    std::string economyConfigPath;
    std::string activitiesConfigPath;
    std::string heistsConfigPath;
    std::string tunablesPath;
    std::string playersDir;
    std::string txLogPath;

    std::vector<GtaoModuleInfo> modules;
    std::unordered_map<std::string, size_t> moduleByName;
    std::map<std::string, std::string> serverCfg;
    std::map<std::string, std::string> tunables;
    std::map<std::string, SpActivityConfig> spActivities;
    std::vector<std::string> spActivityOrder;
    std::map<std::string, HeistConfig> heists;
    std::vector<std::string> heistOrder;

    // World Data Tables served to LSO.asi (properties, cutscenes, exotic exports, spawns)
    std::vector<PropertyDataRow> propertyRows;
    std::vector<CutsceneDataRow> cutsceneRows;
    std::string exoticDropoff = "1170.1599,-2973.4897,4.902108,7.0,780,5";
    std::string exoticModelsCsv = "adder,autarch,baller4,banshee2,bestiagts,novak,cheetah2,comet5,coquette,emerus,furia,huntley,infernus2,italigto,krieger,locust,mamba,monroe,neo,neon,nero,paragon,penetrator,pfister811,reaper,ruston,s80,sc1,schwarzer,seven70,stafford,stingergt,surano,swinger,t20,taipan,tempesta,tigon,torero,turismor";
    std::vector<std::string> exoticSpawns;
    std::vector<SpawnDataRow> spawnRows;
    std::vector<InteractionDataRow> interactionRows;
    std::vector<ShopDataRow> shopRows;

    // Multi-Player / Multi-Character Database keyed by deterministic UUID (`lso-xxxxxxxx-xxxxxxxx`)
    std::map<std::string, PlayerRecord> playersByUuid;
    std::unordered_map<std::string, std::string> playerIdToUuid;
    std::set<std::string> resetPendingIds;
    bool globalResetPending = false;
    std::string activePlayerUuid;

    std::map<std::string, RosCallRecord> rosCalls;
    std::vector<TransactionRecord> txLedger;

    std::string activeMode = "Waiting for LSO.asi handshake";
    std::string activeInterior = "Exterior";
    std::string activeMission = "None";

    uint64_t totalEvents = 0;
    uint64_t totalRosSwapped = 0;
    uint64_t totalRpcServed = 0;
    uint64_t totalTxApproved = 0;
    uint64_t totalTxDenied = 0;
    uint64_t totalMisses = 0;
    uint64_t nextTxId = 1;
    std::string lastPacketTime = "never";

    bool LoadKeyValueFile(const std::string& path, std::map<std::string, std::string>& dest) {
        std::ifstream f(path);
        if (!f) return false;
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            auto eq = t.find('=');
            if (eq == std::string::npos) continue;
            dest[Trim(t.substr(0, eq))] = Trim(t.substr(eq + 1));
        }
        return true;
    }

    bool LoadManifest(const std::string& path) {
        std::ifstream f(path);
        if (!f) return false;
        modules.clear();
        moduleByName.clear();
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#') continue;
            auto parts = Split(line, '\t');
            if (parts.size() < 5) continue;
            GtaoModuleInfo m;
            m.script = parts[0];
            m.subsystem = parts[1];
            m.status = parts[2];
            m.lines = std::atoi(parts[3].c_str());
            m.hasRosNet = (parts[4] == "1");
            if (parts.size() >= 6) m.assets = parts[5];

            size_t idx = modules.size();
            modules.push_back(m);
            moduleByName[m.script] = idx;
            if (m.script.size() > 2 && m.script.substr(m.script.size() - 2) == ".c") {
                moduleByName[m.script.substr(0, m.script.size() - 2)] = idx;
            }
        }
        return !modules.empty();
    }

    void LoadServerConfig(const std::string& path) {
        serverConfigPath = path;
        serverCfg.clear();
        if (!LoadKeyValueFile(path, serverCfg)) return;
        if (serverCfg.count("SERVER_NAME")) serverName = serverCfg["SERVER_NAME"];
        if (serverCfg.count("MOTD")) motd = serverCfg["MOTD"];
        if (serverCfg.count("TELEMETRY_PORT")) {
            int p = std::atoi(serverCfg["TELEMETRY_PORT"].c_str());
            if (p > 1024 && p < 65535) telemetryPort = static_cast<uint16_t>(p);
        }
        if (serverCfg.count("RPC_PORT")) {
            int p = std::atoi(serverCfg["RPC_PORT"].c_str());
            if (p > 1024 && p < 65535) rpcPort = static_cast<uint16_t>(p);
        }
        if (serverCfg.count("VERBOSE_LOG")) verboseStream = (std::atoi(serverCfg["VERBOSE_LOG"].c_str()) != 0);
        if (serverCfg.count("ALLOW_ADMIN_COMMANDS")) allowAdminCommands = (std::atoi(serverCfg["ALLOW_ADMIN_COMMANDS"].c_str()) != 0);
        if (serverCfg.count("TRACK_SP_ACTIVITIES")) trackSpActivities = (std::atoi(serverCfg["TRACK_SP_ACTIVITIES"].c_str()) != 0);
        if (serverCfg.count("SAVE_PLAYERS_DIR") && !serverCfg["SAVE_PLAYERS_DIR"].empty()) {
            playersDir = resolvedDataDir + "/" + serverCfg["SAVE_PLAYERS_DIR"];
        }
        if (serverCfg.count("TX_LOG_FILE") && !serverCfg["TX_LOG_FILE"].empty()) {
            txLogPath = resolvedDataDir + "/" + serverCfg["TX_LOG_FILE"];
        }
    }

    void LoadActivitiesConfig(const std::string& path) {
        activitiesConfigPath = path;
        std::map<std::string, uint64_t> prevRuns;
        for (const auto& kv : spActivities) prevRuns[kv.first] = kv.second.totalServerRuns;
        spActivities.clear();
        spActivityOrder.clear();

        std::ifstream f(path);
        if (!f) return;
        std::string line;
        while (std::getline(f, line)) {
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            auto dot = t.find('.');
            auto eq = t.find('=');
            if (dot == std::string::npos || eq == std::string::npos || dot > eq) continue;
            std::string id = Trim(t.substr(0, dot));
            std::string field = Trim(t.substr(dot + 1, eq - dot - 1));
            std::string val = Trim(t.substr(eq + 1));
            if (id.empty()) continue;

            if (!spActivities.count(id)) {
                SpActivityConfig cfg;
                cfg.id = id;
                cfg.name = id;
                cfg.script = id + ".c";
                if (prevRuns.count(id)) cfg.totalServerRuns = prevRuns[id];
                spActivities[id] = cfg;
                spActivityOrder.push_back(id);
            }
            auto& a = spActivities[id];
            if (field == "enabled") a.enabled = (std::atoi(val.c_str()) != 0);
            else if (field == "name") a.name = val;
            else if (field == "script") a.script = val;
            else if (field == "payout") a.payout = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "rp") a.rp = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "cooldown_sec") a.cooldownSec = std::max(0, std::atoi(val.c_str()));
        }
    }

    bool SaveActivitiesConfig() const {
        if (activitiesConfigPath.empty()) return false;
        std::ofstream f(activitiesConfigPath, std::ios::trunc);
        if (!f) return false;
        f << "# Los Santos Offline — Story Mode & Side Activities (data/config/activities.ini)\n"
          << "# Edit enabled (1/0), payout ($), rp, or cooldown_sec and type 'reload' in lso_backend!\n\n";
        for (const auto& id : spActivityOrder) {
            auto it = spActivities.find(id);
            if (it == spActivities.end()) continue;
            const auto& a = it->second;
            f << a.id << ".enabled=" << (a.enabled ? 1 : 0) << "\n"
              << a.id << ".name=" << a.name << "\n"
              << a.id << ".script=" << a.script << "\n"
              << a.id << ".payout=" << a.payout << "\n"
              << a.id << ".rp=" << a.rp << "\n"
              << a.id << ".cooldown_sec=" << a.cooldownSec << "\n\n";
        }
        return true;
    }

    void LoadHeistsConfig(const std::string& path) {
        heistsConfigPath = path;
        heists.clear();
        heistOrder.clear();

        std::ifstream f(path);
        if (!f) return;
        std::string line;
        while (std::getline(f, line)) {
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            auto dot = t.find('.');
            auto eq = t.find('=');
            if (dot == std::string::npos || eq == std::string::npos || dot > eq) continue;
            std::string id = Trim(t.substr(0, dot));
            std::string field = Trim(t.substr(dot + 1, eq - dot - 1));
            std::string val = Trim(t.substr(eq + 1));
            if (id.empty()) continue;

            if (!heists.count(id)) {
                HeistConfig hc;
                hc.id = id;
                hc.name = id;
                hc.script = "fm_mission_controller.c";
                heists[id] = hc;
                heistOrder.push_back(id);
            }
            auto& h = heists[id];
            if (field == "enabled") h.enabled = (std::atoi(val.c_str()) != 0);
            else if (field == "name") h.name = val;
            else if (field == "script") h.script = val;
            else if (field == "setup_cost") h.setupCost = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "prep_count") h.prepCount = std::max(1, std::min(6, std::atoi(val.c_str())));
            else if (field == "prep_payout") h.prepPayout = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "prep_rp") h.prepRp = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "finale_payout") h.finalePayout = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "finale_rp") h.finaleRp = std::max<int64_t>(0, std::strtoll(val.c_str(), nullptr, 10));
            else if (field == "cooldown_sec") h.cooldownSec = std::max(0, std::atoi(val.c_str()));
            else if (field == "preps") h.prepNames = Split(val, '|');
        }
        for (auto& kv : heists) {
            auto& h = kv.second;
            while (static_cast<int>(h.prepNames.size()) < h.prepCount) {
                h.prepNames.push_back("Prep Mission " + std::to_string(h.prepNames.size() + 1));
            }
        }
    }

    bool SaveHeistsConfig() const {
        if (heistsConfigPath.empty()) return false;
        std::ofstream f(heistsConfigPath, std::ios::trunc);
        if (!f) return false;
        f << "# Los Santos Offline — Heists Scaffolding Config (data/config/heists.ini)\n"
          << "# Edit anytime and type 'reload' in lso_backend!\n\n";
        for (const auto& id : heistOrder) {
            auto it = heists.find(id);
            if (it == heists.end()) continue;
            const auto& h = it->second;
            f << h.id << ".enabled=" << (h.enabled ? 1 : 0) << "\n"
              << h.id << ".name=" << h.name << "\n"
              << h.id << ".script=" << h.script << "\n"
              << h.id << ".setup_cost=" << h.setupCost << "\n"
              << h.id << ".prep_count=" << h.prepCount << "\n"
              << h.id << ".prep_payout=" << h.prepPayout << "\n"
              << h.id << ".prep_rp=" << h.prepRp << "\n"
              << h.id << ".finale_payout=" << h.finalePayout << "\n"
              << h.id << ".finale_rp=" << h.finaleRp << "\n"
              << h.id << ".cooldown_sec=" << h.cooldownSec << "\n"
              << h.id << ".preps=";
            for (size_t i = 0; i < h.prepNames.size(); ++i) {
                if (i) f << "|";
                f << h.prepNames[i];
            }
            f << "\n\n";
        }
        return true;
    }

    bool SaveTunables() const {
        bool ok = false;
        if (!economyConfigPath.empty()) {
            std::ofstream f(economyConfigPath, std::ios::trunc);
            if (f) {
                f << "# Los Santos Offline — Global Economy & RP Rates (data/config/economy.ini)\n"
                  << "# Edit anytime and type 'reload' in lso_backend!\n";
                for (const auto& kv : tunables) f << kv.first << "=" << kv.second << "\n";
                ok = true;
            }
        }
        if (!tunablesPath.empty()) {
            std::ofstream f(tunablesPath, std::ios::trunc);
            if (f) {
                f << "# Los Santos Offline - Local Tunables\n";
                for (const auto& kv : tunables) f << kv.first << "=" << kv.second << "\n";
                ok = true;
            }
        }
        return ok;
    }

    void ReloadAllConfigs() {
        configDir = resolvedDataDir + "/config";
        MKDIR_DIR(configDir.c_str());
        LoadServerConfig(configDir + "/server.ini");
        MKDIR_DIR(playersDir.c_str());

        tunables.clear();
        tunablesPath = resolvedDataDir + "/tunables.ini";
        LoadKeyValueFile(tunablesPath, tunables);
        economyConfigPath = configDir + "/economy.ini";
        LoadKeyValueFile(economyConfigPath, tunables);

        LoadActivitiesConfig(configDir + "/activities.ini");
        LoadHeistsConfig(configDir + "/heists.ini");
        LoadWorldDataFiles();
    }

    void LoadWorldDataFiles() {
        propertyRows.clear();
        std::ifstream pf(resolvedDataDir + "/properties.tsv");
        std::string line;
        while (std::getline(pf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() < 9) continue;
            PropertyDataRow r;
            r.id = Trim(cols[0]);
            r.extCoord = Trim(cols[1]);
            r.intCoord = Trim(cols[2]);
            r.exitCoord = Trim(cols[3]);
            r.termCoord = Trim(cols[4]);
            r.dropCoord = Trim(cols[5]);
            r.primaryIpl = Trim(cols[6]);
            r.unsetupSets = Trim(cols[7]);
            r.entitySets = Trim(cols[8]);
            propertyRows.push_back(std::move(r));
        }

        cutsceneRows.clear();
        std::ifstream cf(resolvedDataDir + "/cutscenes.tsv");
        while (std::getline(cf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() < 10) continue;
            CutsceneDataRow c;
            c.key = Trim(cols[0]);
            c.cutsceneName = Trim(cols[1]);
            c.pbMale = std::strtoll(cols[2].c_str(), nullptr, 10);
            c.pbFemale = std::strtoll(cols[3].c_str(), nullptr, 10);
            c.useOrigin = std::atoi(cols[4].c_str());
            c.originCoord = Trim(cols[5]);
            c.extraIpl = Trim(cols[6]);
            c.extraIntCoord = Trim(cols[7]);
            c.extraSets = Trim(cols[8]);
            c.secondaryEntities = Trim(cols[9]);
            cutsceneRows.push_back(std::move(c));
        }

        exoticSpawns.clear();
        std::ifstream ef(resolvedDataDir + "/exotic_exports.tsv");
        while (std::getline(ef, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() >= 7 && cols[0] == "DROPOFF") {
                exoticDropoff = Trim(cols[1]) + "," + Trim(cols[2]) + "," + Trim(cols[3]) + "," +
                                Trim(cols[4]) + "," + Trim(cols[5]) + "," + Trim(cols[6]);
            } else if (cols.size() >= 2 && cols[0] == "MODELS") {
                exoticModelsCsv = Trim(cols[1]);
            } else if (cols.size() >= 4 && cols[0] == "SPAWN") {
                exoticSpawns.push_back(Trim(cols[1]) + "," + Trim(cols[2]) + "," + Trim(cols[3]));
            }
        }

        spawnRows.clear();
        std::ifstream sf(resolvedDataDir + "/spawns.tsv");
        while (std::getline(sf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() < 10) continue;
            SpawnDataRow s;
            s.category = Trim(cols[0]);
            s.id = Trim(cols[1]);
            s.x = Trim(cols[2]); s.y = Trim(cols[3]); s.z = Trim(cols[4]);
            s.model = Trim(cols[5]);
            s.guards = std::atoi(cols[6].c_str());
            s.enemyModel = Trim(cols[7]);
            s.weapon = Trim(cols[8]);
            s.label = Trim(cols[9]);
            spawnRows.push_back(std::move(s));
        }

        interactionRows.clear();
        std::ifstream inf(resolvedDataDir + "/interactions.tsv");
        while (std::getline(inf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() < 10) continue;
            InteractionDataRow ir;
            ir.scope = Trim(cols[0]);
            ir.action = Trim(cols[1]);
            ir.x = Trim(cols[2]); ir.y = Trim(cols[3]); ir.z = Trim(cols[4]); ir.radius = Trim(cols[5]);
            ir.label = Trim(cols[6]);
            ir.helpText = Trim(cols[7]);
            ir.cashDelta = std::strtoll(cols[8].c_str(), nullptr, 10);
            ir.rpReward  = std::strtoll(cols[9].c_str(), nullptr, 10);
            interactionRows.push_back(std::move(ir));
        }

        shopRows.clear();
        std::ifstream shf(resolvedDataDir + "/shops.tsv");
        while (std::getline(shf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = Trim(line);
            if (t.empty() || t[0] == '#') continue;
            auto cols = Split(t, '\t');
            if (cols.size() < 6) continue;
            ShopDataRow sr;
            sr.kind = Trim(cols[0]);
            sr.shopType = Trim(cols[1]);
            sr.id = Trim(cols[2]);
            if (sr.kind == "shop" && cols.size() >= 10) {
                sr.x = Trim(cols[3]); sr.y = Trim(cols[4]); sr.z = Trim(cols[5]); sr.radius = Trim(cols[6]);
                sr.sprite = std::atoi(cols[7].c_str());
                sr.color  = std::atoi(cols[8].c_str());
                sr.label  = Trim(cols[9]);
                shopRows.push_back(std::move(sr));
            } else if (sr.kind == "item" && cols.size() >= 6) {
                sr.label = Trim(cols[3]);
                sr.price = std::strtoll(cols[4].c_str(), nullptr, 10);
                sr.extra = Trim(cols[5]);
                shopRows.push_back(std::move(sr));
            }
        }
    }

    double GetTunableDouble(const std::string& key, double fallback) const {
        auto it = tunables.find(key);
        if (it == tunables.end()) return fallback;
        char* endp = nullptr;
        double v = std::strtod(it->second.c_str(), &endp);
        return (endp == it->second.c_str()) ? fallback : v;
    }

    bool GetTunableBool(const std::string& key, bool fallback) const {
        auto it = tunables.find(key);
        if (it == tunables.end()) return fallback;
        return (std::atoi(it->second.c_str()) != 0);
    }

    double GetVehiclePriceMult() const {
        return std::max(0.0, GetTunableDouble("WEB_PRICE_MULTIPLIER", 1.0)) *
               std::max(0.0, GetTunableDouble("VEH_PRICE_MULTIPLIER", 1.0));
    }

    double GetPropertyPriceMult() const {
        return std::max(0.0, GetTunableDouble("WEB_PRICE_MULTIPLIER", 1.0)) *
               std::max(0.0, GetTunableDouble("PROP_PRICE_MULTIPLIER", 1.0));
    }

    void TouchModule(const std::string& mod, const std::string& action,
                     const std::string& result, const std::string& detail) {
        auto it = moduleByName.find(mod);
        if (it != moduleByName.end()) {
            auto& m = modules[it->second];
            m.callCount++;
            m.lastDetail = action + (detail.empty() ? "" : (" (" + detail + ")"));
            m.lastResult = result;
            m.lastTime = NowTimeStr();
        }
    }

    // --- MULTI-PLAYER / MULTI-CHARACTER UUID DATABASE ---
    std::string PlayerDbPathByUuid(const std::string& uuid) const {
        return playersDir + "/" + uuid + ".db";
    }

    bool LoadPlayerFile(const std::string& path, PlayerRecord& out) const {
        std::ifstream f(path);
        if (!f.is_open()) return false;
        out = PlayerRecord{};
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            if (k == "uuid") out.uuid = v;
            else if (k == "playerId") out.playerId = v;
            else if (k == "accountId") out.accountId = v;
            else if (k == "displayName") out.displayName = v;
            else if (k == "charSlot") out.charSlot = std::atoi(v.c_str());
            else if (k == "bank") out.bank = std::strtoll(v.c_str(), nullptr, 10);
            else if (k == "cash") out.cash = std::strtoll(v.c_str(), nullptr, 10);
            else if (k == "rp") out.rp = std::strtoll(v.c_str(), nullptr, 10);
            else if (k == "rank") out.rank = std::max(1, std::atoi(v.c_str()));
            else if (k == "banned") out.banned = (std::atoi(v.c_str()) != 0);
            else if (k == "banReason") out.banReason = v;
            else if (k == "prop") {
                auto kv = Split(v, ':');
                if (!kv.empty() && !kv[0].empty()) {
                    out.ownedProps.insert(kv[0]);
                    if (kv.size() >= 2 && !kv[1].empty()) out.propTypeById[kv[0]] = kv[1];
                }
            }
            else if (k == "act") {
                auto kv = Split(v, ':');
                if (kv.size() >= 2 && !kv[0].empty()) {
                    PlayerActivityStat st;
                    st.completions = std::atoi(kv[1].c_str());
                    if (kv.size() >= 3) st.bestScore = std::strtoll(kv[2].c_str(), nullptr, 10);
                    if (kv.size() >= 4) st.bestTimeSec = std::atoi(kv[3].c_str());
                    out.activityStats[kv[0]] = st;
                }
            }
            else if (k == "heist") {
                auto kv = Split(v, ':');
                if (kv.size() >= 4 && !kv[0].empty()) {
                    PlayerHeistState hs;
                    hs.prepMask = static_cast<uint32_t>(std::strtoul(kv[1].c_str(), nullptr, 10));
                    hs.setupPaid = (std::atoi(kv[2].c_str()) != 0);
                    hs.completions = std::atoi(kv[3].c_str());
                    if (kv.size() >= 5) hs.bestTimeSec = std::atoi(kv[4].c_str());
                    out.heistStats[kv[0]] = hs;
                }
            }
        }
        if (out.uuid.empty() && !out.playerId.empty()) {
            out.uuid = HashPlayerUuid(out.playerId);
        }
        if (out.accountId.empty()) out.accountId = out.playerId;
        out.rank = ComputeRankFromRP(out.rp);
        return !out.uuid.empty();
    }

    void SavePlayerIndex() const {
        if (playersDir.empty()) return;
        std::string idxPath = playersDir + "/index.db";
        std::string tmp = idxPath + ".tmp";
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) return;
        f << "# Los Santos Offline — Multi-Player / Multi-Character UUID Index\n"
          << "# uuid\tplayerId\taccountId\tcharSlot\tdisplayName\trank\trp\tbank\tcash\n";
        for (const auto& kv : playersByUuid) {
            const auto& p = kv.second;
            f << p.uuid << "\t" << p.playerId << "\t" << p.accountId << "\t"
              << p.charSlot << "\t" << p.displayName << "\t"
              << p.rank << "\t" << p.rp << "\t" << p.bank << "\t" << p.cash << "\n";
        }
        f.flush();
        f.close();
        ::rename(tmp.c_str(), idxPath.c_str());
    }

    void SavePlayerDb(const PlayerRecord& p) const {
        if (p.uuid.empty() || playersDir.empty()) return;
        MKDIR_DIR(playersDir.c_str());
        std::string path = PlayerDbPathByUuid(p.uuid);
        std::string tmp = path + ".tmp";
        std::ofstream f(tmp, std::ios::trunc);
        if (!f.is_open()) return;
        f << "uuid=" << p.uuid << "\n"
          << "playerId=" << p.playerId << "\n"
          << "accountId=" << p.accountId << "\n"
          << "displayName=" << p.displayName << "\n"
          << "charSlot=" << p.charSlot << "\n"
          << "bank=" << p.bank << "\n"
          << "cash=" << p.cash << "\n"
          << "rp=" << p.rp << "\n"
          << "rank=" << p.rank << "\n"
          << "banned=" << (p.banned ? 1 : 0) << "\n"
          << "banReason=" << p.banReason << "\n";
        for (const auto& pid : p.ownedProps) {
            auto it = p.propTypeById.find(pid);
            std::string btype = (it != p.propTypeById.end()) ? it->second : "";
            f << "prop=" << pid << ":" << btype << "\n";
        }
        for (const auto& kv : p.activityStats) {
            f << "act=" << kv.first << ":" << kv.second.completions
              << ":" << kv.second.bestScore << ":" << kv.second.bestTimeSec << "\n";
        }
        for (const auto& kv : p.heistStats) {
            f << "heist=" << kv.first << ":" << kv.second.prepMask
              << ":" << (kv.second.setupPaid ? 1 : 0)
              << ":" << kv.second.completions
              << ":" << kv.second.bestTimeSec << "\n";
        }
        f.flush();
        f.close();
        ::rename(tmp.c_str(), path.c_str());
        SavePlayerIndex();
    }

    void LoadAllPlayersFromDisk() {
        playersByUuid.clear();
        playerIdToUuid.clear();
#ifdef _WIN32
        WIN32_FIND_DATAA fd{};
        HANDLE hFind = ::FindFirstFileA((playersDir + "\\*.db").c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return;
        do {
            std::string name(fd.cFileName);
            if (name == "index.db") continue;
            PlayerRecord rec;
            if (LoadPlayerFile(playersDir + "/" + name, rec)) {
                playersByUuid[rec.uuid] = rec;
                if (!rec.playerId.empty()) playerIdToUuid[rec.playerId] = rec.uuid;
            }
        } while (::FindNextFileA(hFind, &fd));
        ::FindClose(hFind);
#else
        DIR* dir = ::opendir(playersDir.c_str());
        if (!dir) return;
        while (dirent* ent = ::readdir(dir)) {
            std::string name(ent->d_name);
            if (name == "index.db" || name.size() < 4 || name.substr(name.size() - 3) != ".db") continue;
            PlayerRecord rec;
            if (LoadPlayerFile(playersDir + "/" + name, rec)) {
                playersByUuid[rec.uuid] = rec;
                if (!rec.playerId.empty()) playerIdToUuid[rec.playerId] = rec.uuid;
            }
        }
        ::closedir(dir);
#endif
    }

    // --- MODERATION & HOT-CONFIG MANAGEMENT ---
    bool SetPlayerBanned(const std::string& uuidOrId, bool ban, const std::string& reason) {
        PlayerRecord* p = FindPlayer(uuidOrId);
        if (!p) return false;
        p->banned = ban;
        p->banReason = ban ? (reason.empty() ? "Banned by server admin" : reason) : "";
        if (ban) p->online = false;
        SavePlayerDb(*p);
        return true;
    }

    bool DeletePlayer(const std::string& uuidOrId) {
        PlayerRecord* p = FindPlayer(uuidOrId);
        if (!p) return false;
        std::string uuid = p->uuid;
        std::string pid = p->playerId;
        if (!pid.empty()) resetPendingIds.insert(pid);
        std::remove(PlayerDbPathByUuid(uuid).c_str());
        playersByUuid.erase(uuid);
        if (!pid.empty()) playerIdToUuid.erase(pid);
        if (activePlayerUuid == uuid) activePlayerUuid.clear();
        SavePlayerIndex();
        return true;
    }

    bool GrantPlayerLevelAndMoney(const std::string& uuidOrId, int64_t addCash, int64_t addBank, int setRank, int64_t addRp) {
        PlayerRecord* p = FindPlayer(uuidOrId);
        if (!p) return false;
        p->cash = std::max<int64_t>(0, p->cash + addCash);
        p->bank = std::max<int64_t>(0, p->bank + addBank);
        if (setRank > 0) {
            setRank = std::min(8000, setRank);
            p->rp = RpThresholdForRank(setRank);
            p->rank = setRank;
        } else if (addRp != 0) {
            p->rp = std::max<int64_t>(0, p->rp + addRp);
            p->rank = ComputeRankFromRP(p->rp);
        }
        SavePlayerDb(*p);
        RecordTx(*p, "ADMIN", "Admin Grant", addCash + addBank, addRp, true);
        return true;
    }

    bool GrantOrRevokeProperty(const std::string& uuidOrId, const std::string& propId, bool grant) {
        PlayerRecord* p = FindPlayer(uuidOrId);
        if (!p || propId.empty()) return false;
        if (grant) p->ownedProps.insert(propId);
        else p->ownedProps.erase(propId);
        SavePlayerDb(*p);
        return true;
    }

    int ResetAllServerCharacters() {
        int count = static_cast<int>(playersByUuid.size());
        for (const auto& kv : playersByUuid) {
            if (!kv.second.playerId.empty()) resetPendingIds.insert(kv.second.playerId);
            std::remove(PlayerDbPathByUuid(kv.first).c_str());
        }
        globalResetPending = true;
        {
            std::ofstream rf(playersDir + "/reset.flag", std::ios::trunc);
            if (rf) rf << "1\n";
        }
        playersByUuid.clear();
        playerIdToUuid.clear();
        activePlayerUuid.clear();
        SavePlayerIndex();
        return count;
    }

    bool SetTunableAndSave(const std::string& key, const std::string& val) {
        if (key.empty()) return false;
        tunables[key] = val;
        // Persist into economy.ini (update existing key or append)
        std::vector<std::string> lines;
        bool updated = false;
        {
            std::ifstream in(economyConfigPath);
            std::string line;
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                std::string t = Trim(line);
                if (!t.empty() && t[0] != '#' && t[0] != ';') {
                    auto eq = t.find('=');
                    if (eq != std::string::npos && Trim(t.substr(0, eq)) == key) {
                        lines.push_back(key + "=" + val);
                        updated = true;
                        continue;
                    }
                }
                lines.push_back(line);
            }
        }
        if (!updated) lines.push_back(key + "=" + val);
        std::ofstream out(economyConfigPath, std::ios::trunc);
        if (!out) return false;
        for (const auto& l : lines) out << l << "\n";
        return true;
    }

    PlayerRecord* FindPlayer(const std::string& rawId) {
        if (rawId.empty()) {
            if (!activePlayerUuid.empty() && playersByUuid.count(activePlayerUuid)) {
                return &playersByUuid[activePlayerUuid];
            }
            return nullptr;
        }
        auto direct = playersByUuid.find(rawId);
        if (direct != playersByUuid.end()) return &direct->second;

        auto mapIt = playerIdToUuid.find(rawId);
        if (mapIt != playerIdToUuid.end() && playersByUuid.count(mapIt->second)) {
            return &playersByUuid[mapIt->second];
        }

        std::string hashed = HashPlayerUuid(rawId);
        auto hit = playersByUuid.find(hashed);
        if (hit != playersByUuid.end()) return &hit->second;
        return nullptr;
    }

    bool DeductPlayerFunds(PlayerRecord& p, int64_t amount) {
        if (amount <= 0) return true;
        if (p.bank + p.cash < amount) return false;
        if (p.bank >= amount) {
            p.bank -= amount;
        } else {
            int64_t rem = amount - p.bank;
            p.bank = 0;
            p.cash -= rem;
        }
        return true;
    }

    void AppendTxLog(const TransactionRecord& rec, const std::string& detail) const {
        if (txLogPath.empty()) return;
        std::ofstream f(txLogPath, std::ios::app);
        if (!f.is_open()) return;
        f << rec.time << "\t#" << rec.id << "\t" << rec.playerUuid << "\t"
          << rec.type << "\t" << rec.item << "\t" << rec.deltaCash << "\t"
          << rec.deltaRp << "\t" << rec.balanceAfter << "\t" << rec.status;
        if (!detail.empty()) f << "\t" << detail;
        f << "\n";
    }

    void RecordTx(PlayerRecord& p, const std::string& type, const std::string& item,
                  int64_t deltaCash, int64_t deltaRp, bool approved, const std::string& detail = "") {
        std::string ts = NowTimeStr();
        TransactionRecord rec;
        rec.id = nextTxId++;
        rec.time = ts;
        rec.playerUuid = p.uuid;
        rec.type = type;
        rec.item = item;
        rec.deltaCash = deltaCash;
        rec.deltaRp = deltaRp;
        rec.balanceAfter = p.bank + p.cash;
        rec.status = approved ? "APPROVED" : "DENIED";
        txLedger.push_back(rec);

        if (approved) {
            totalTxApproved++;
            SavePlayerDb(p);
        } else {
            totalTxDenied++;
        }
        AppendTxLog(rec, detail);

        if (verboseStream || !approved) {
            std::cout << C_DIM << "[" << ts << "] " << C_RESET
                      << (approved ? C_GREEN : C_RED) << "[TX #" << std::setw(4) << std::left << rec.id << "]" << C_RESET << " "
                      << C_CYAN << p.uuid << C_RESET << " "
                      << C_BOLD << std::setw(10) << std::left << type << C_RESET << " "
                      << item
                      << " => " << (approved ? C_GREEN : C_RED) << rec.status << C_RESET
                      << " (cash=" << (deltaCash >= 0 ? "+" : "") << deltaCash
                      << (deltaRp != 0 ? (", rp=+" + std::to_string(deltaRp)) : "")
                      << ", bank=$" << p.bank << ", wallet=$" << p.cash << ", rank=" << p.rank << ")";
            if (!detail.empty()) std::cout << C_DIM << " [" << detail << "]" << C_RESET;
            std::cout << "\n" << std::flush;
        }
    }

    std::string FormatTxOkReply(const PlayerRecord& p, int64_t finalCash, int64_t finalRp, const std::string& extra = "") const {
        int64_t curThresh = RpThresholdForRank(p.rank);
        int64_t nextThresh = RpThresholdForRank(p.rank + 1);
        std::ostringstream oss;
        oss << "TX_OK|" << p.bank << "|" << p.cash << "|" << p.rp << "|" << p.rank
            << "|" << finalCash << "|" << finalRp << "|" << curThresh << "|" << nextThresh;
        if (!extra.empty()) oss << "|" << extra;
        return oss.str();
    }

    void PrintBanner() const {
        int cNative = 0, cDriver = 0, cStub = 0;
        for (const auto& m : modules) {
            if (m.status == "NATIVE_LOADED") cNative++;
            else if (m.status == "OFFLINE_DRIVER") cDriver++;
            else if (m.status == "STUBBED_ROS") cStub++;
        }
        int enabledActs = 0, enabledHeists = 0;
        for (const auto& kv : spActivities) if (kv.second.enabled) enabledActs++;
        for (const auto& kv : heists) if (kv.second.enabled) enabledHeists++;

        std::cout << C_BOLD << C_CYAN
                  << "======================================================================\n"
                  << "  " << serverName << "\n"
                  << "======================================================================\n"
                  << C_RESET;
        std::cout << "  Data & Config Dir:          " << C_BOLD << resolvedDataDir << C_RESET
                  << C_DIM << " (config/{server,economy,activities,heists}.ini)" << C_RESET << "\n";
        std::cout << "  Telemetry / RPC Ports:      " << C_GREEN << "udp://127.0.0.1:" << telemetryPort
                  << "  |  RPC udp://127.0.0.1:" << rpcPort << C_RESET << "\n";
        std::cout << "  Script Catalog:             " << C_BOLD << modules.size() << C_RESET << " scripts "
                  << "(" << C_GREEN << cNative << " native" << C_RESET << ", "
                  << C_CYAN << cDriver << " active drivers" << C_RESET << ", "
                  << C_YELLOW << cStub << " ROS stubs" << C_RESET << ")\n";
        std::cout << "  Player UUID Database:       " << C_BOLD << playersByUuid.size() << C_RESET
                  << " saved character(s) in " << playersDir << "\n";
        std::cout << "  Side Activities / Heists:   " << C_GREEN << enabledActs << "/" << spActivities.size() << " activities" << C_RESET
                  << "  |  " << C_MAG << enabledHeists << "/" << heists.size() << " heists scaffolded" << C_RESET << "\n";
        std::cout << "  Global Rates:               "
                  << "Veh x" << GetVehiclePriceMult()
                  << " | Prop x" << GetPropertyPriceMult()
                  << " | Cash x" << GetTunableDouble("PAYOUT_MULTIPLIER", 1.0)
                  << " | RP x" << GetTunableDouble("RP_MULTIPLIER", 1.0) << "\n";
        std::cout << "  Commands: " << C_BOLD
                  << "status | players | activities | heists | toggle <id> | toggle_heist <id> | config | reload | tx | set <K> <V> | give [uuid] <$> [rp] | quit\n"
                  << C_CYAN << "----------------------------------------------------------------------\n" << C_RESET;
    }

    std::string HandleRpc(const std::string& raw) {
        std::string msg = raw;
        while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r')) msg.pop_back();
        if (msg.empty()) return "ERR|EMPTY";

        std::string ts = NowTimeStr();
        lastPacketTime = ts;
        totalRpcServed++;

        auto parts = Split(msg, '|');
        std::string op = parts.empty() ? "" : parts[0];

        if (op == "PING") return "PONG|LSO_BACKEND|OK";

        // HELLO|playerId|bank|cash|rp|rank|ownedPropCsv[|displayName|charSlot|accountId]
        if (op == "HELLO" && parts.size() >= 6) {
            std::string rawPid = parts[1];
            int64_t cBank = std::strtoll(parts[2].c_str(), nullptr, 10);
            int64_t cCash = std::strtoll(parts[3].c_str(), nullptr, 10);
            int64_t cRp   = std::strtoll(parts[4].c_str(), nullptr, 10);
            std::string dispName = (parts.size() >= 8 && !parts[7].empty()) ? parts[7] : "Los Santos Citizen";
            int charSlot = (parts.size() >= 9) ? std::atoi(parts[8].c_str()) : 0;
            std::string accountId = (parts.size() >= 10 && !parts[9].empty()) ? parts[9] : rawPid;

            std::string uuid = HashPlayerUuid(rawPid);
            bool existed = (playersByUuid.count(uuid) > 0);
            auto& p = playersByUuid[uuid];
            if (!existed) {
                bool wasReset = globalResetPending || FileExists(playersDir + "/reset.flag") || (resetPendingIds.count(rawPid) > 0);
                resetPendingIds.erase(rawPid);
                p = PlayerRecord{};
                p.uuid = uuid;
                p.playerId = rawPid;
                p.accountId = accountId;
                p.displayName = dispName;
                p.charSlot = charSlot;
                if (wasReset) {
                    p.bank = static_cast<int64_t>(GetTunableDouble("STARTING_BANK", 250000));
                    p.cash = static_cast<int64_t>(GetTunableDouble("STARTING_CASH", 25000));
                    p.rp   = 0;
                    p.rank = 1;
                } else {
                    p.bank = (cBank > 0) ? cBank : static_cast<int64_t>(GetTunableDouble("STARTING_BANK", 250000));
                    p.cash = (cCash >= 0) ? cCash : static_cast<int64_t>(GetTunableDouble("STARTING_CASH", 25000));
                    p.rp   = std::max<int64_t>(0, cRp);
                    p.rank = ComputeRankFromRP(p.rp);
                    if (parts.size() >= 7 && !parts[6].empty()) {
                        for (const auto& propId : Split(parts[6], ',')) {
                            if (!propId.empty()) p.ownedProps.insert(propId);
                        }
                    }
                }
                SavePlayerDb(p);
                std::cout << C_DIM << "[" << ts << "] " << C_RESET
                          << C_CYAN << "[PERSIST  ] " << C_RESET
                          << "Registered new UUID " << C_BOLD << p.uuid << C_RESET
                          << " (profile=" << p.playerId << ", slot=" << p.charSlot << (wasReset ? ", RESET" : "") << ")\n" << std::flush;
                p.online = true;
                p.lastHeartbeatEpoch = static_cast<uint64_t>(std::time(nullptr));
                playerIdToUuid[rawPid] = uuid;
                activePlayerUuid = uuid;
                activeMode = "Los Santos Offline (" + std::to_string(CountOnlinePlayers()) + " player active)";
                TouchModule("freemode", "SESSION_HELLO", "OK", p.uuid);
                int64_t curTh = RpThresholdForRank(p.rank);
                int64_t nextTh = RpThresholdForRank(p.rank + 1);
                return "WELCOME|" + std::to_string(p.bank) + "|" + std::to_string(p.cash) + "|" +
                       std::to_string(p.rp) + "|" + std::to_string(p.rank) + "|" +
                       p.uuid + "|" + std::to_string(curTh) + "|" + std::to_string(nextTh) +
                       (wasReset ? "|RESET" : "");
            } else {
                if (p.banned) {
                    return "ERR|BANNED|" + (p.banReason.empty() ? "Account banned" : p.banReason);
                }
                if (parts.size() >= 8 && !parts[7].empty()) p.displayName = dispName;
                p.rank = ComputeRankFromRP(p.rp);
                std::cout << C_DIM << "[" << ts << "] " << C_RESET
                          << C_CYAN << "[PERSIST  ] " << C_RESET
                          << "Loaded UUID " << C_BOLD << p.uuid << C_RESET
                          << " (Bank $" << p.bank << " | Cash $" << p.cash
                          << " | Rank " << p.rank << " [" << p.rp << " RP])\n" << std::flush;
            }
            p.online = true;
            p.lastHeartbeatEpoch = static_cast<uint64_t>(std::time(nullptr));
            playerIdToUuid[rawPid] = uuid;
            activePlayerUuid = uuid;
            activeMode = "Los Santos Offline (" + std::to_string(CountOnlinePlayers()) + " player active)";
            TouchModule("freemode", "SESSION_HELLO", "OK", p.uuid);

            int64_t curTh = RpThresholdForRank(p.rank);
            int64_t nextTh = RpThresholdForRank(p.rank + 1);
            return "WELCOME|" + std::to_string(p.bank) + "|" + std::to_string(p.cash) + "|" +
                   std::to_string(p.rp) + "|" + std::to_string(p.rank) + "|" +
                   p.uuid + "|" + std::to_string(curTh) + "|" + std::to_string(nextTh);
        }

        // LIST_CHARS|accountId (multi-character & multi-player roster query)
        if (op == "LIST_CHARS") {
            std::string filterAcc = (parts.size() >= 2) ? parts[1] : "";
            std::ostringstream oss;
            oss << "CHARS|";
            bool first = true;
            for (const auto& kv : playersByUuid) {
                const auto& p = kv.second;
                if (!filterAcc.empty() && p.accountId != filterAcc) continue;
                if (!first) oss << ";";
                first = false;
                oss << p.uuid << "~" << p.playerId << "~" << p.displayName << "~"
                    << p.charSlot << "~" << p.rank << "~" << p.bank << "~" << (p.online ? 1 : 0);
            }
            return oss.str();
        }


        // HEARTBEAT|playerId
        if (op == "HEARTBEAT" && parts.size() >= 2) {
            if (resetPendingIds.count(parts[1]) > 0) {
                resetPendingIds.erase(parts[1]);
                return "ERR|RESET";
            }
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return globalResetPending ? "ERR|RESET" : "ERR|NO_SESSION";
            if (p->banned) return "ERR|BANNED|" + (p->banReason.empty() ? "Account banned" : p->banReason);
            p->online = true;
            p->lastHeartbeatEpoch = static_cast<uint64_t>(std::time(nullptr));
            std::string propCsv;
            for (const auto& pr : p->ownedProps) {
                if (!propCsv.empty()) propCsv += ",";
                propCsv += pr;
            }
            if (propCsv.empty()) propCsv = "-";
            return "SYNC|" + std::to_string(p->bank) + "|" + std::to_string(p->cash) + "|" +
                   std::to_string(p->rp) + "|" + std::to_string(p->rank) + "|" + propCsv;
        }

        // GET_ECONOMY
        if (op == "GET_ECONOMY") {
            std::ostringstream oss;
            oss << "ECON|" << GetVehiclePriceMult()
                << "|" << GetPropertyPriceMult()
                << "|" << std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0))
                << "|" << std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0))
                << "|" << std::max(0.1, GetTunableDouble("SP_ACTIVITY_PAYOUT_MULT", 1.0))
                << "|" << std::max(0.1, GetTunableDouble("BUSINESS_PRODUCTION_MULT", 1.0));
            return oss.str();
        }


        // GET_ACTIVITIES[|playerId]
        if (op == "GET_ACTIVITIES") {
            PlayerRecord* p = FindPlayer(parts.size() >= 2 ? parts[1] : "");
            double spCashMult = std::max(0.1, GetTunableDouble("SP_ACTIVITY_PAYOUT_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double spRpMult   = std::max(0.1, GetTunableDouble("SP_ACTIVITY_RP_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            std::ostringstream oss;
            oss << "ACTIVITIES|";
            bool first = true;
            for (const auto& id : spActivityOrder) {
                auto it = spActivities.find(id);
                if (it == spActivities.end()) continue;
                const auto& a = it->second;
                int comps = 0;
                int64_t bestScore = 0;
                if (p && p->activityStats.count(id)) {
                    comps = p->activityStats.at(id).completions;
                    bestScore = p->activityStats.at(id).bestScore;
                }
                int64_t effPay = static_cast<int64_t>(std::llround(a.payout * spCashMult));
                int64_t effRp  = static_cast<int64_t>(std::llround(a.rp * spRpMult));
                if (!first) oss << ";";
                first = false;
                oss << a.id << "~" << a.name << "~" << (a.enabled ? 1 : 0) << "~"
                    << effPay << "~" << effRp << "~" << comps << "~" << bestScore;
            }
            return oss.str();
        }


        // ACT_START|playerId|activityId
        if (op == "ACT_START" && parts.size() >= 3) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "ACT_DENY|No active backend session";
            if (!trackSpActivities) return "ACT_DENY|Story activities disabled in server.ini";
            std::string actId = parts[2];
            auto it = spActivities.find(actId);
            if (it == spActivities.end()) return "ACT_DENY|Unknown activity: " + actId;
            auto& a = it->second;
            if (!a.enabled) return "ACT_DENY|" + a.name + " is disabled in activities.ini";

            uint64_t nowEpoch = static_cast<uint64_t>(std::time(nullptr));
            auto& pst = p->activityStats[actId];
            if (a.cooldownSec > 0 && pst.lastCompletedEpoch > 0 &&
                nowEpoch < pst.lastCompletedEpoch + static_cast<uint64_t>(a.cooldownSec)) {
                uint64_t rem = (pst.lastCompletedEpoch + static_cast<uint64_t>(a.cooldownSec)) - nowEpoch;
                return "ACT_DENY|Cooldown active (" + std::to_string(rem) + "s remaining)";
            }

            double spCashMult = std::max(0.1, GetTunableDouble("SP_ACTIVITY_PAYOUT_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double spRpMult   = std::max(0.1, GetTunableDouble("SP_ACTIVITY_RP_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t effPay = static_cast<int64_t>(std::llround(a.payout * spCashMult));
            int64_t effRp  = static_cast<int64_t>(std::llround(a.rp * spRpMult));

            a.totalServerRuns++;
            activeMission = "Activity: " + a.name;
            TouchModule(a.script, "ACT_START", "OK", p->uuid + " " + a.name);
            return "ACT_OK|" + std::to_string(effPay) + "|" + std::to_string(effRp) + "|" + a.name;
        }

        // ACT_COMPLETE|playerId|activityId|score|elapsedSec
        if (op == "ACT_COMPLETE" && parts.size() >= 5) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string actId = parts[2];
            int64_t score = std::strtoll(parts[3].c_str(), nullptr, 10);
            int elapsedSec = std::max(1, std::atoi(parts[4].c_str()));

            auto it = spActivities.find(actId);
            if (it == spActivities.end()) return "TX_DENY|Unknown activity: " + actId;
            auto& a = it->second;

            double spCashMult = std::max(0.1, GetTunableDouble("SP_ACTIVITY_PAYOUT_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double spRpMult   = std::max(0.1, GetTunableDouble("SP_ACTIVITY_RP_MULT", 1.0)) *
                                std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t finalCash = std::max<int64_t>(0, static_cast<int64_t>(std::llround(a.payout * spCashMult)));
            int64_t finalRp   = std::max<int64_t>(0, static_cast<int64_t>(std::llround(a.rp * spRpMult)));

            p->bank += finalCash;
            p->rp   += finalRp;
            p->rank = ComputeRankFromRP(p->rp);

            auto& st = p->activityStats[actId];
            st.completions++;
            st.lastCompletedEpoch = static_cast<uint64_t>(std::time(nullptr));
            if (score > st.bestScore) st.bestScore = score;
            if (st.bestTimeSec == 0 || elapsedSec < st.bestTimeSec) st.bestTimeSec = elapsedSec;

            activeMission = "None";
            TouchModule(a.script, "ACT_COMPLETE", "OK", p->uuid + " " + std::to_string(elapsedSec) + "s");
            totalRosSwapped++;
            auto& r = rosCalls["SP_ACTIVITY::" + actId];
            r.category = "SP_ACTIVITY"; r.name = actId; r.count++;
            r.lastPayload = "COMPLETED #" + std::to_string(st.completions) + " (+$" + std::to_string(finalCash) + ", +" + std::to_string(finalRp) + " RP)";
            RecordTx(*p, "SP_ACT", a.name, finalCash, finalRp, true,
                     "runs=" + std::to_string(st.completions) + " time=" + std::to_string(elapsedSec) + "s");

            return FormatTxOkReply(*p, finalCash, finalRp, std::to_string(st.completions));
        }

        // --- HEIST SCAFFOLDING RPCs ---
        // HEIST_LIST[|playerId]
        if (op == "HEIST_LIST") {
            PlayerRecord* p = FindPlayer(parts.size() >= 2 ? parts[1] : "");
            double hCashMult = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRpMult   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            bool reqPreps = GetTunableBool("HEIST_REQUIRE_PREPS", true);

            std::ostringstream oss;
            oss << "HEISTS|" << (reqPreps ? 1 : 0) << "|";
            bool first = true;
            for (const auto& id : heistOrder) {
                const auto& h = heists.at(id);
                uint32_t mask = 0;
                int comps = 0;
                if (p && p->heistStats.count(id)) {
                    mask = p->heistStats.at(id).prepMask;
                    comps = p->heistStats.at(id).completions;
                }
                int64_t effPrepPay = static_cast<int64_t>(std::llround(h.prepPayout * hCashMult));
                int64_t effPrepRp  = static_cast<int64_t>(std::llround(h.prepRp * hRpMult));
                int64_t effFinPay  = static_cast<int64_t>(std::llround(h.finalePayout * hCashMult));
                int64_t effFinRp   = static_cast<int64_t>(std::llround(h.finaleRp * hRpMult));

                if (!first) oss << ";";
                first = false;
                oss << h.id << "~" << h.name << "~" << (h.enabled ? 1 : 0) << "~"
                    << h.setupCost << "~" << mask << "~" << h.prepCount << "~"
                    << effPrepPay << "~" << effPrepRp << "~"
                    << effFinPay << "~" << effFinRp << "~" << comps << "~";
                for (size_t i = 0; i < h.prepNames.size(); ++i) {
                    if (i) oss << ",";
                    oss << h.prepNames[i];
                }
            }
            return oss.str();
        }


        // HEIST_START_PREP|playerId|heistId|prepIdx
        if (op == "HEIST_START_PREP" && parts.size() >= 4) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "HEIST_DENY|No active backend session";
            std::string hid = parts[2];
            int prepIdx = std::atoi(parts[3].c_str());
            if (!heists.count(hid)) return "HEIST_DENY|Unknown heist: " + hid;
            const auto& h = heists.at(hid);
            if (!h.enabled) return "HEIST_DENY|" + h.name + " is disabled in heists.ini";
            if (prepIdx < 0 || prepIdx >= h.prepCount) return "HEIST_DENY|Invalid prep index";

            auto& hs = p->heistStats[hid];
            int64_t setupCharged = 0;
            if (!hs.setupPaid && h.setupCost > 0) {
                if (!DeductPlayerFunds(*p, h.setupCost)) {
                    RecordTx(*p, "HEIST_FEE", h.name + " Setup", -h.setupCost, 0, false, "Insufficient funds");
                    return "HEIST_DENY|Need $" + std::to_string(h.setupCost) + " setup fee";
                }
                hs.setupPaid = true;
                setupCharged = h.setupCost;
                RecordTx(*p, "HEIST_FEE", h.name + " Setup", -h.setupCost, 0, true);
            }

            double hCashMult = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRpMult   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t effPay = static_cast<int64_t>(std::llround(h.prepPayout * hCashMult));
            int64_t effRp  = static_cast<int64_t>(std::llround(h.prepRp * hRpMult));
            std::string pName = h.prepNames[prepIdx];

            activeMission = "Heist Prep: " + pName;
            TouchModule(h.script, "HEIST_START_PREP", "OK", p->uuid + " " + pName);
            return "HEIST_OK|" + std::to_string(effPay) + "|" + std::to_string(effRp) + "|" +
                   pName + "|" + std::to_string(setupCharged) + "|" + std::to_string(p->bank) + "|" + std::to_string(p->cash);
        }

        // HEIST_COMPLETE_PREP|playerId|heistId|prepIdx|elapsedSec
        if (op == "HEIST_COMPLETE_PREP" && parts.size() >= 5) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string hid = parts[2];
            int prepIdx = std::atoi(parts[3].c_str());
            int elapsedSec = std::max(1, std::atoi(parts[4].c_str()));
            if (!heists.count(hid)) return "TX_DENY|Unknown heist";
            const auto& h = heists.at(hid);
            if (prepIdx < 0 || prepIdx >= h.prepCount) return "TX_DENY|Invalid prep index";

            double hCashMult = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRpMult   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t finalCash = static_cast<int64_t>(std::llround(h.prepPayout * hCashMult));
            int64_t finalRp   = static_cast<int64_t>(std::llround(h.prepRp * hRpMult));

            p->bank += finalCash;
            p->rp   += finalRp;
            p->rank = ComputeRankFromRP(p->rp);

            auto& hs = p->heistStats[hid];
            hs.prepMask |= (1u << prepIdx);

            activeMission = "None";
            TouchModule(h.script, "HEIST_COMPLETE_PREP", "OK", h.prepNames[prepIdx]);
            RecordTx(*p, "HEIST_PREP", h.name + ": " + h.prepNames[prepIdx], finalCash, finalRp, true,
                     "mask=" + std::to_string(hs.prepMask) + " time=" + std::to_string(elapsedSec) + "s");
            return FormatTxOkReply(*p, finalCash, finalRp, std::to_string(hs.prepMask));
        }

        // HEIST_START_FINALE|playerId|heistId
        if (op == "HEIST_START_FINALE" && parts.size() >= 3) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "HEIST_DENY|No active backend session";
            std::string hid = parts[2];
            if (!heists.count(hid)) return "HEIST_DENY|Unknown heist";
            const auto& h = heists.at(hid);
            if (!h.enabled) return "HEIST_DENY|" + h.name + " is disabled in heists.ini";

            auto& hs = p->heistStats[hid];
            uint32_t fullMask = (1u << h.prepCount) - 1u;
            if (GetTunableBool("HEIST_REQUIRE_PREPS", true) && ((hs.prepMask & fullMask) != fullMask)) {
                return "HEIST_DENY|Complete all " + std::to_string(h.prepCount) + " prep missions first";
            }

            uint64_t nowEpoch = static_cast<uint64_t>(std::time(nullptr));
            if (h.cooldownSec > 0 && hs.lastFinaleEpoch > 0 &&
                nowEpoch < hs.lastFinaleEpoch + static_cast<uint64_t>(h.cooldownSec)) {
                uint64_t rem = (hs.lastFinaleEpoch + static_cast<uint64_t>(h.cooldownSec)) - nowEpoch;
                return "HEIST_DENY|Heist cooldown active (" + std::to_string(rem) + "s)";
            }

            double hCashMult = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRpMult   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t effPay = static_cast<int64_t>(std::llround(h.finalePayout * hCashMult));
            int64_t effRp  = static_cast<int64_t>(std::llround(h.finaleRp * hRpMult));

            activeMission = "Heist Finale: " + h.name;
            TouchModule(h.script, "HEIST_START_FINALE", "OK", p->uuid + " " + h.name);
            return "HEIST_OK|" + std::to_string(effPay) + "|" + std::to_string(effRp) + "|" + h.name;
        }

        // HEIST_COMPLETE_FINALE|playerId|heistId|elapsedSec
        if (op == "HEIST_COMPLETE_FINALE" && parts.size() >= 4) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string hid = parts[2];
            int elapsedSec = std::max(1, std::atoi(parts[3].c_str()));
            if (!heists.count(hid)) return "TX_DENY|Unknown heist";
            const auto& h = heists.at(hid);

            double hCashMult = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRpMult   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                               std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t finalCash = static_cast<int64_t>(std::llround(h.finalePayout * hCashMult));
            int64_t finalRp   = static_cast<int64_t>(std::llround(h.finaleRp * hRpMult));

            p->bank += finalCash;
            p->rp   += finalRp;
            p->rank = ComputeRankFromRP(p->rp);

            auto& hs = p->heistStats[hid];
            hs.prepMask = 0;
            hs.setupPaid = false;
            hs.completions++;
            hs.lastFinaleEpoch = static_cast<uint64_t>(std::time(nullptr));
            if (hs.bestTimeSec == 0 || elapsedSec < hs.bestTimeSec) hs.bestTimeSec = elapsedSec;

            activeMission = "None";
            TouchModule(h.script, "HEIST_COMPLETE_FINALE", "OK", h.name + " #" + std::to_string(hs.completions));
            RecordTx(*p, "HEIST_FIN", h.name + " Finale", finalCash, finalRp, true,
                     "runs=" + std::to_string(hs.completions) + " time=" + std::to_string(elapsedSec) + "s");
            return FormatTxOkReply(*p, finalCash, finalRp, std::to_string(hs.completions));
        }

        // GET_TUNABLE|key
        if (op == "GET_TUNABLE" && parts.size() >= 2) {
            const std::string& key = parts[1];
            auto it = tunables.find(key);
            std::string val = (it != tunables.end()) ? it->second : "NOT_FOUND";
            totalRosSwapped++;
            auto& rec = rosCalls["TUNABLES::" + key];
            rec.category = "TUNABLES"; rec.name = key; rec.count++; rec.lastPayload = "RPC -> " + val;
            return "TUNABLE|" + key + "|" + val;
        }

        // GET_RANK_INFO|rp
        if (op == "GET_RANK_INFO" && parts.size() >= 2) {
            int64_t rp = std::max<int64_t>(0, std::strtoll(parts[1].c_str(), nullptr, 10));
            int rank = ComputeRankFromRP(rp);
            int64_t curTh = RpThresholdForRank(rank);
            int64_t nextTh = RpThresholdForRank(std::min(8000, rank + 1));
            int maxHp = MaxHealthForRank(rank);
            std::string unlock;
            if (rank >= 11 && rank < 19) unlock = "Parachute Unlocked";
            else if (rank == 19 || rank == 39 || rank == 59 || rank == 79 || rank == 99) unlock = "Max Health Increased";
            return "RANK_INFO|" + std::to_string(rank) + "|" + std::to_string(curTh) + "|" +
                   std::to_string(nextTh) + "|" + std::to_string(maxHp) + "|" + unlock;
        }

        // GET_PROPERTIES|offset|limit
        if (op == "GET_PROPERTIES") {
            size_t offset = (parts.size() >= 2) ? static_cast<size_t>(std::max(0, std::atoi(parts[1].c_str()))) : 0;
            size_t limit  = (parts.size() >= 3) ? static_cast<size_t>(std::max(1, std::atoi(parts[2].c_str()))) : 5;
            size_t total  = propertyRows.size();
            size_t endIdx = std::min(total, offset + limit);
            size_t count  = (offset < endIdx) ? (endIdx - offset) : 0;
            std::ostringstream oss;
            oss << "PROPS|" << total << "|" << count << "|";
            for (size_t i = offset; i < endIdx; ++i) {
                const auto& r = propertyRows[i];
                if (i > offset) oss << ";";
                oss << r.id << "~" << r.extCoord << "~" << r.intCoord << "~" << r.exitCoord
                    << "~" << r.termCoord << "~" << r.dropCoord << "~" << r.primaryIpl
                    << "~" << r.unsetupSets << "~" << r.entitySets;
            }
            TouchModule("freemode", "GET_PROPERTIES", "OK", std::to_string(count) + "/" + std::to_string(total));
            return oss.str();
        }


        // GET_CUTSCENES|offset|limit
        if (op == "GET_CUTSCENES") {
            size_t offset = (parts.size() >= 2) ? static_cast<size_t>(std::max(0, std::atoi(parts[1].c_str()))) : 0;
            size_t limit  = (parts.size() >= 3) ? static_cast<size_t>(std::max(1, std::atoi(parts[2].c_str()))) : 6;
            size_t total  = cutsceneRows.size();
            size_t endIdx = std::min(total, offset + limit);
            size_t count  = (offset < endIdx) ? (endIdx - offset) : 0;
            std::ostringstream oss;
            oss << "CUTSCENES|" << total << "|" << count << "|";
            for (size_t i = offset; i < endIdx; ++i) {
                const auto& c = cutsceneRows[i];
                if (i > offset) oss << ";";
                oss << c.key << "~" << c.cutsceneName << "~" << c.pbMale << "~" << c.pbFemale
                    << "~" << c.useOrigin << "~" << c.originCoord << "~" << c.extraIpl
                    << "~" << c.extraIntCoord << "~" << c.extraSets << "~" << c.secondaryEntities;
            }
            TouchModule("freemode", "GET_CUTSCENES", "OK", std::to_string(count) + "/" + std::to_string(total));
            return oss.str();
        }


        // GET_EXOTIC_EXPORTS
        if (op == "GET_EXOTIC_EXPORTS") {
            std::ostringstream oss;
            oss << "EXOTICS|" << exoticDropoff << "|" << exoticModelsCsv << "|";
            for (size_t i = 0; i < exoticSpawns.size(); ++i) {
                if (i > 0) oss << ";";
                oss << exoticSpawns[i];
            }
            TouchModule("freemode", "GET_EXOTIC_EXPORTS", "OK", std::to_string(exoticSpawns.size()) + " spawns");
            return oss.str();
        }


        // GET_SPAWNS|category|offset|limit
        if (op == "GET_SPAWNS") {
            std::string cat = (parts.size() >= 2) ? parts[1] : "";
            size_t offset = (parts.size() >= 3) ? static_cast<size_t>(std::max(0, std::atoi(parts[2].c_str()))) : 0;
            size_t limit  = (parts.size() >= 4) ? static_cast<size_t>(std::max(1, std::atoi(parts[3].c_str()))) : 20;
            std::vector<const SpawnDataRow*> filtered;
            for (const auto& s : spawnRows) {
                if (cat.empty() || cat == "*" || s.category == cat) filtered.push_back(&s);
            }
            size_t total = filtered.size();
            size_t endIdx = std::min(total, offset + limit);
            size_t count = (offset < endIdx) ? (endIdx - offset) : 0;
            std::ostringstream oss;
            oss << "SPAWNS|" << total << "|" << count << "|";
            for (size_t i = offset; i < endIdx; ++i) {
                const auto* s = filtered[i];
                if (i > offset) oss << ";";
                oss << s->category << "~" << s->id << "~" << s->x << "," << s->y << "," << s->z
                    << "~" << s->model << "~" << s->guards << "~" << s->enemyModel
                    << "~" << s->weapon << "~" << s->label;
            }
            return oss.str();
        }


        // GET_INTERACTIONS|offset|limit
        if (op == "GET_INTERACTIONS") {
            size_t offset = (parts.size() >= 2) ? static_cast<size_t>(std::max(0, std::atoi(parts[1].c_str()))) : 0;
            size_t limit  = (parts.size() >= 3) ? static_cast<size_t>(std::max(1, std::atoi(parts[2].c_str()))) : 10;
            size_t total  = interactionRows.size();
            size_t endIdx = std::min(total, offset + limit);
            size_t count  = (offset < endIdx) ? (endIdx - offset) : 0;
            std::ostringstream oss;
            oss << "INTERACTIONS|" << total << "|" << count << "|";
            for (size_t i = offset; i < endIdx; ++i) {
                const auto& r = interactionRows[i];
                if (i > offset) oss << ";";
                oss << r.scope << "~" << r.action << "~" << r.x << "," << r.y << "," << r.z << "," << r.radius
                    << "~" << r.label << "~" << r.helpText << "~" << r.cashDelta << "~" << r.rpReward;
            }
            return oss.str();
        }

        // GET_SHOPS|offset|limit
        if (op == "GET_SHOPS") {
            size_t offset = (parts.size() >= 2) ? static_cast<size_t>(std::max(0, std::atoi(parts[1].c_str()))) : 0;
            size_t limit  = (parts.size() >= 3) ? static_cast<size_t>(std::max(1, std::atoi(parts[2].c_str()))) : 15;
            size_t total  = shopRows.size();
            size_t endIdx = std::min(total, offset + limit);
            size_t count  = (offset < endIdx) ? (endIdx - offset) : 0;
            std::ostringstream oss;
            oss << "SHOPS|" << total << "|" << count << "|";
            for (size_t i = offset; i < endIdx; ++i) {
                const auto& s = shopRows[i];
                if (i > offset) oss << ";";
                oss << s.kind << "~" << s.shopType << "~" << s.id << "~"
                    << (s.kind == "shop" ? (s.x + "," + s.y + "," + s.z + "," + s.radius) : s.extra)
                    << "~" << s.sprite << "~" << s.color << "~" << s.price << "~" << s.label;
            }
            return oss.str();
        }

        // TX_SPEND|playerId|reason|amount
        if (op == "TX_SPEND" && parts.size() >= 4) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string reason = parts[2];
            int64_t amount = std::strtoll(parts[3].c_str(), nullptr, 10);
            TouchModule("shop_controller", "TX_SPEND", "OK", reason);
            totalRosSwapped++;

            if (amount < 0 || !DeductPlayerFunds(*p, amount)) {
                RecordTx(*p, "SPEND", reason, -amount, 0, false, "Insufficient funds");
                return "TX_DENY|Insufficient funds (need $" + std::to_string(amount) + ")";
            }
            RecordTx(*p, "SPEND", reason, -amount, 0, true);
            return FormatTxOkReply(*p, amount, 0);
        }

        // TX_EARN|playerId|reason|baseCash|rp|toBank
        if (op == "TX_EARN" && parts.size() >= 6) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string reason = parts[2];
            int64_t baseCash = std::strtoll(parts[3].c_str(), nullptr, 10);
            int64_t rpDelta  = std::strtoll(parts[4].c_str(), nullptr, 10);
            bool toBank      = (std::atoi(parts[5].c_str()) != 0);

            double payMult = std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double rpMult  = std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            int64_t finalCash = std::max<int64_t>(0, static_cast<int64_t>(std::llround(baseCash * payMult)));
            int64_t finalRp   = std::max<int64_t>(0, static_cast<int64_t>(std::llround(rpDelta * rpMult)));

            if (toBank) p->bank += finalCash;
            else p->cash += finalCash;
            p->rp += finalRp;
            p->rank = ComputeRankFromRP(p->rp);

            TouchModule("freemode", "TX_EARN", "OK", reason);
            totalRosSwapped++;
            RecordTx(*p, "EARN", reason, finalCash, finalRp, true);
            return FormatTxOkReply(*p, finalCash, finalRp);
        }

        // TX_BUY_PROP|playerId|propId|bizType|basePrice
        if (op == "TX_BUY_PROP" && parts.size() >= 5) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string propId  = parts[2];
            std::string bizType = parts[3];
            int64_t basePrice   = std::strtoll(parts[4].c_str(), nullptr, 10);
            TouchModule("appinternet", "TX_BUY_PROP", "OK", propId);

            if (p->ownedProps.count(propId)) {
                RecordTx(*p, "BUY_PROP", propId, 0, 0, false, "Already owned");
                return "TX_DENY|Property already owned";
            }
            if (!GetTunableBool("ALLOW_MULTI_OWNERSHIP", true) && bizType != "safehouse" && bizType != "garage") {
                for (const auto& kv : p->propTypeById) {
                    if (kv.second == bizType) {
                        RecordTx(*p, "BUY_PROP", propId, 0, 0, false, "Multi-ownership disabled");
                        return "TX_DENY|Multi-ownership disabled for " + bizType;
                    }
                }
            }

            int64_t finalPrice = std::max<int64_t>(0, static_cast<int64_t>(std::llround(basePrice * GetPropertyPriceMult())));
            if (!DeductPlayerFunds(*p, finalPrice)) {
                RecordTx(*p, "BUY_PROP", propId, -finalPrice, 0, false, "Insufficient funds");
                return "TX_DENY|Insufficient funds (need $" + std::to_string(finalPrice) + ")";
            }

            p->ownedProps.insert(propId);
            p->propTypeById[propId] = bizType;
            totalRosSwapped++;
            RecordTx(*p, "BUY_PROP", propId, -finalPrice, 0, true);
            return FormatTxOkReply(*p, finalPrice, 0);
        }

        // TX_BUY_VEH|playerId|modelHash|displayName|basePrice
        if (op == "TX_BUY_VEH" && parts.size() >= 5) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            std::string displayName = parts[3];
            int64_t basePrice = std::strtoll(parts[4].c_str(), nullptr, 10);
            TouchModule("appinternet", "TX_BUY_VEH", "OK", displayName);

            std::string low = displayName;
            std::transform(low.begin(), low.end(), low.begin(), ::tolower);
            if (low.find("shark") != std::string::npos || low.find("store") != std::string::npos) {
                RecordTx(*p, "BUY_VEH", displayName, 0, 0, false, "Store/SharkCard blocked");
                return "TX_DENY|Store and Shark Cards are disabled";
            }

            int64_t finalPrice = std::max<int64_t>(0, static_cast<int64_t>(std::llround(basePrice * GetVehiclePriceMult())));
            if (!DeductPlayerFunds(*p, finalPrice)) {
                RecordTx(*p, "BUY_VEH", displayName, -finalPrice, 0, false, "Insufficient funds");
                return "TX_DENY|Insufficient funds (need $" + std::to_string(finalPrice) + ")";
            }

            totalRosSwapped++;
            RecordTx(*p, "BUY_VEH", displayName, -finalPrice, 0, true);
            return FormatTxOkReply(*p, finalPrice, 0);
        }

        // TX_DEPOSIT|playerId|amount
        if (op == "TX_DEPOSIT" && parts.size() >= 3) {
            PlayerRecord* p = FindPlayer(parts[1]);
            if (!p) return "TX_DENY|No active backend session";
            int64_t amt = std::strtoll(parts[2].c_str(), nullptr, 10);
            if (amt <= 0 || p->cash < amt) return "TX_DENY|No wallet cash to deposit";
            p->cash -= amt;
            p->bank += amt;
            RecordTx(*p, "DEPOSIT", "Maze Bank Deposit", 0, 0, true, "$" + std::to_string(amt));
            return FormatTxOkReply(*p, amt, 0);
        }

        return "ERR|UNKNOWN_RPC|" + op;
    }

    int CountOnlinePlayers() const {
        int c = 0;
        for (const auto& kv : playersByUuid) if (kv.second.online) c++;
        return c;
    }

    void HandlePacket(const std::string& raw) {
        std::string msg = raw;
        while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r')) msg.pop_back();
        if (msg.empty()) return;

        auto parts = Split(msg, '|');
        std::string kind   = parts.size() > 0 ? parts[0] : "INFO";
        std::string mod    = parts.size() > 1 ? parts[1] : "unknown";
        std::string action = parts.size() > 2 ? parts[2] : "";
        std::string result = parts.size() > 3 ? parts[3] : "";
        std::string detail = parts.size() > 4 ? parts[4] : "";

        std::string ts = NowTimeStr();
        lastPacketTime = ts;
        totalEvents++;

        if (kind == "STATE") {
            if (action == "MODE") activeMode = detail;
            else if (action == "INTERIOR") activeInterior = detail;
            else if (action == "MISSION") activeMission = detail;
        }
        TouchModule(mod, action, result, detail);

        if (kind == "ROS_LOCAL" || kind == "ROS_STUB") {
            totalRosSwapped++;
            std::string key = mod + "::" + action;
            auto& rec = rosCalls[key];
            rec.category = mod; rec.name = action; rec.count++;
            rec.lastPayload = result + (detail.empty() ? "" : (" -> " + detail));
        }

        bool isMiss = (kind == "MISS" || result == "FAIL" || result == "UNHANDLED");
        if (isMiss) totalMisses++;
        if (!verboseStream && !isMiss && kind != "STATE") return;

        const char* color = C_GREEN;
        if (kind == "ROS_LOCAL" || kind == "WEB") color = C_CYAN;
        else if (kind == "ROS_STUB") color = C_YELLOW;
        else if (kind == "AUDIO" || kind == "PHONE") color = C_MAG;
        else if (kind == "CUTSCENE" || kind == "INTERIOR") color = C_BLUE;
        else if (isMiss) color = C_RED;
        else if (kind == "STATE") color = C_BOLD;

        std::cout << C_DIM << "[" << ts << "] " << C_RESET
                  << color << "[" << std::setw(9) << std::left << kind << "]" << C_RESET << " "
                  << C_BOLD << mod << C_RESET;
        if (!action.empty()) std::cout << " :: " << action;
        if (!result.empty()) std::cout << " => " << (isMiss ? C_RED : C_GREEN) << result << C_RESET;
        if (!detail.empty()) std::cout << C_DIM << "  (" << detail << ")" << C_RESET;
        std::cout << "\n" << std::flush;
    }

    void HandleCommand(const std::string& cmdLine) {
        std::stringstream ss(cmdLine);
        std::string cmd, arg1, arg2, arg3;
        ss >> cmd >> arg1 >> arg2 >> arg3;
        if (cmd.empty()) return;

        if (cmd == "quit" || cmd == "exit" || cmd == "q") { g_running = 0; return; }
        if (cmd == "help" || cmd == "?") {
            std::cout << "Commands:\n"
                      << "  status                   Show server summary, active player, tx & module stats\n"
                      << "  players                  List all characters/players in the multi-player UUID DB\n"
                      << "  activities               List all 17 Story/Side activities, cash/RP & completions\n"
                      << "  heists                   List all 6 scaffolded Heists, preps, payouts & completions\n"
                      << "  toggle <act_id>          Enable/disable an activity & save to config/activities.ini\n"
                      << "  toggle_heist <heist_id>  Enable/disable a heist & save to config/heists.ini\n"
                      << "  config                   Show loaded config files and live multipliers\n"
                      << "  reload                   Hot-reload all 4 config INI files from disk\n"
                      << "  tx                       Show authoritative transaction ledger\n"
                      << "  called / notcalled       Inspect hooked modules called / not called this session\n"
                      << "  unhooked [filter]        Search unhooked GTAO scripts in manifest\n"
                      << "  tunables / set <K> <V>   Inspect or hot-edit economy & RP rates\n"
                      << "  give [uuid] <$> [rp]     Grant bank cash & RP to active player or specific UUID\n"
                      << "  setrank <uuid> <rank>    Set character rank (1..8000)\n"
                      << "  grantprop/revokeprop <uuid> <propId>\n"
                      << "  ban/unban <uuid> [why]   Ban or unban a character\n"
                      << "  delchar <uuid>           Delete a character from DB\n"
                      << "  reset_all                Delete ALL characters on server\n"
                      << "  quiet / verbose / quit   Toggle stream verbosity or exit\n";
            return;
        }
        if (cmd == "ban" && !arg1.empty()) {
            if (SetPlayerBanned(arg1, true, arg2)) std::cout << C_RED << "Banned." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "unban" && !arg1.empty()) {
            if (SetPlayerBanned(arg1, false, "")) std::cout << C_GREEN << "Unbanned." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "delchar" && !arg1.empty()) {
            if (DeletePlayer(arg1)) std::cout << C_GREEN << "Character deleted." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "grantprop" && !arg1.empty() && !arg2.empty()) {
            if (GrantOrRevokeProperty(arg1, arg2, true)) std::cout << C_GREEN << "Property granted." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "revokeprop" && !arg1.empty() && !arg2.empty()) {
            if (GrantOrRevokeProperty(arg1, arg2, false)) std::cout << C_GREEN << "Property revoked." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "setrank" && !arg1.empty() && !arg2.empty()) {
            int rk = std::max(1, std::atoi(arg2.c_str()));
            if (GrantPlayerLevelAndMoney(arg1, 0, 0, rk, 0)) std::cout << C_GREEN << "Rank updated." << C_RESET << "\n";
            else std::cout << C_YELLOW << "Player not found." << C_RESET << "\n";
            return;
        }
        if (cmd == "reset_all") {
            int n = ResetAllServerCharacters();
            std::cout << C_RED << "Reset " << n << " character(s) on server." << C_RESET << "\n";
            return;
        }
        if (cmd == "quiet") { verboseStream = false; std::cout << C_YELLOW << "Live stream muted." << C_RESET << "\n"; return; }
        if (cmd == "verbose") { verboseStream = true; std::cout << C_GREEN << "Live stream enabled." << C_RESET << "\n"; return; }
        if (cmd == "reload") {
            ReloadAllConfigs();
            std::cout << C_GREEN << "Reloaded server.ini, economy.ini (" << tunables.size()
                      << " keys), activities.ini (" << spActivities.size()
                      << " activities), heists.ini (" << heists.size() << " heists), "
                      << "properties (" << propertyRows.size() << "), cutscenes (" << cutsceneRows.size()
                      << "), spawns (" << spawnRows.size() << ")." << C_RESET << "\n";
            return;
        }
        if (cmd == "config") {
            std::cout << C_CYAN << "--- SERVER CONFIG FILES ---" << C_RESET << "\n"
                      << "  Server:     " << serverConfigPath << "\n"
                      << "  Economy:    " << economyConfigPath << "\n"
                      << "  Activities: " << activitiesConfigPath << "\n"
                      << "  Heists:     " << heistsConfigPath << "\n"
                      << "  Players DB: " << playersDir << " (" << playersByUuid.size() << " UUIDs)\n"
                      << "  Rates:      Veh x" << GetVehiclePriceMult()
                      << " | Prop x" << GetPropertyPriceMult()
                      << " | Cash x" << GetTunableDouble("PAYOUT_MULTIPLIER", 1.0)
                      << " | RP x" << GetTunableDouble("RP_MULTIPLIER", 1.0)
                      << " | SP Act RP x" << GetTunableDouble("SP_ACTIVITY_RP_MULT", 1.0)
                      << " | Heist x" << GetTunableDouble("HEIST_PAYOUT_MULT", 1.0) << "\n";
            return;
        }
        if (cmd == "players") {
            std::cout << C_CYAN << "--- MULTI-PLAYER / MULTI-CHARACTER UUID DATABASE ---" << C_RESET << "\n";
            if (playersByUuid.empty()) { std::cout << "  (No players registered yet.)\n"; return; }
            for (const auto& kv : playersByUuid) {
                const auto& p = kv.second;
                int actRuns = 0, heistRuns = 0;
                for (const auto& a : p.activityStats) actRuns += a.second.completions;
                for (const auto& h : p.heistStats) heistRuns += h.second.completions;
                std::cout << "  " << (p.online ? C_GREEN : C_DIM) << (p.online ? "[ONLINE ] " : "[OFFLINE] ") << C_RESET
                          << C_BOLD << p.uuid << C_RESET << "  slot=" << p.charSlot
                          << "  " << std::setw(18) << std::left << p.displayName
                          << " Rank " << std::setw(3) << std::left << p.rank
                          << " (" << p.rp << " RP)  Bank $" << p.bank
                          << "  Props=" << p.ownedProps.size()
                          << "  Acts=" << actRuns << "  Heists=" << heistRuns << "\n";
            }
            return;
        }
        if (cmd == "status") {
            int calledMods = 0, hookedMods = 0;
            for (const auto& m : modules) {
                if (m.status == "NATIVE_LOADED" || m.status == "OFFLINE_DRIVER") hookedMods++;
                if (m.callCount > 0) calledMods++;
            }
            PlayerRecord* p = FindPlayer("");
            std::cout << C_CYAN << "--- LSO AUTHORITATIVE BACKEND STATUS ---" << C_RESET << "\n"
                      << "  Players DB:    " << playersByUuid.size() << " registered (" << CountOnlinePlayers() << " online, last pkt: " << lastPacketTime << ")\n"
                      << "  Active UUID:   " << (p ? (p->uuid + " (" + p->displayName + ")") : "None") << "\n"
                      << "  Mode / Job:    " << activeMode << "  |  " << activeMission << "\n";
            if (p) {
                std::cout << "  Auth Wallet:   Rank " << p->rank << " (" << p->rp << "/" << RpThresholdForRank(p->rank + 1)
                          << " RP) | Cash $" << p->cash << " | Bank $" << p->bank << " | Props " << p->ownedProps.size() << "\n";
            }
            std::cout << "  Transactions:  " << C_GREEN << totalTxApproved << " approved" << C_RESET
                      << " | " << (totalTxDenied ? C_RED : C_DIM) << totalTxDenied << " denied" << C_RESET
                      << " | " << totalRpcServed << " RPCs\n"
                      << "  Modules:       " << calledMods << " called / " << hookedMods << " hooked / " << modules.size() << " total\n";
            return;
        }
        if (cmd == "activities") {
            PlayerRecord* p = FindPlayer("");
            double spCash = std::max(0.1, GetTunableDouble("SP_ACTIVITY_PAYOUT_MULT", 1.0)) *
                            std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double spRp   = std::max(0.1, GetTunableDouble("SP_ACTIVITY_RP_MULT", 1.0)) *
                            std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            std::cout << C_CYAN << "--- STORY & SIDE ACTIVITIES (config/activities.ini) ---" << C_RESET << "\n";
            for (const auto& id : spActivityOrder) {
                const auto& a = spActivities.at(id);
                int comps = (p && p->activityStats.count(id)) ? p->activityStats.at(id).completions : 0;
                int64_t effPay = static_cast<int64_t>(std::llround(a.payout * spCash));
                int64_t effRp  = static_cast<int64_t>(std::llround(a.rp * spRp));
                std::cout << "  " << (a.enabled ? C_GREEN : C_RED) << (a.enabled ? "[ON ] " : "[OFF] ") << C_RESET
                          << C_BOLD << std::setw(16) << std::left << a.id << C_RESET
                          << std::setw(32) << std::left << a.name
                          << " $" << std::setw(7) << std::left << effPay
                          << " +" << std::setw(5) << std::left << effRp << "RP"
                          << " done=" << std::setw(3) << std::left << comps
                          << C_DIM << " (" << a.script << ")" << C_RESET << "\n";
            }
            return;
        }
        if (cmd == "heists") {
            PlayerRecord* p = FindPlayer("");
            double hCash = std::max(0.1, GetTunableDouble("HEIST_PAYOUT_MULT", 1.0)) *
                           std::max(0.1, GetTunableDouble("PAYOUT_MULTIPLIER", 1.0));
            double hRp   = std::max(0.1, GetTunableDouble("HEIST_RP_MULT", 1.0)) *
                           std::max(0.1, GetTunableDouble("RP_MULTIPLIER", 1.0));
            std::cout << C_CYAN << "--- HEISTS SCAFFOLDING (config/heists.ini) ---" << C_RESET << "\n";
            for (const auto& id : heistOrder) {
                const auto& h = heists.at(id);
                uint32_t mask = (p && p->heistStats.count(id)) ? p->heistStats.at(id).prepMask : 0;
                int comps = (p && p->heistStats.count(id)) ? p->heistStats.at(id).completions : 0;
                int donePreps = 0;
                for (int i = 0; i < h.prepCount; ++i) if (mask & (1u << i)) donePreps++;
                std::cout << "  " << (h.enabled ? C_GREEN : C_RED) << (h.enabled ? "[ON ] " : "[OFF] ") << C_RESET
                          << C_BOLD << std::setw(17) << std::left << h.id << C_RESET
                          << std::setw(29) << std::left << h.name
                          << " preps=" << donePreps << "/" << h.prepCount
                          << "  fin=$" << std::setw(8) << std::left << static_cast<int64_t>(std::llround(h.finalePayout * hCash))
                          << " +" << std::setw(5) << std::left << static_cast<int64_t>(std::llround(h.finaleRp * hRp)) << "RP"
                          << " done=" << comps << "\n";
            }
            return;
        }
        if (cmd == "toggle") {
            if (arg1.empty() || !spActivities.count(arg1)) {
                std::cout << C_YELLOW << "Usage: toggle <activity_id>  (run 'activities' to list IDs)" << C_RESET << "\n";
                return;
            }
            auto& a = spActivities[arg1];
            a.enabled = !a.enabled;
            SaveActivitiesConfig();
            std::cout << (a.enabled ? C_GREEN : C_YELLOW) << a.name << " is now "
                      << (a.enabled ? "ENABLED" : "DISABLED") << " (saved to config/activities.ini)" << C_RESET << "\n";
            return;
        }
        if (cmd == "toggle_heist") {
            if (arg1.empty() || !heists.count(arg1)) {
                std::cout << C_YELLOW << "Usage: toggle_heist <heist_id>  (run 'heists' to list IDs)" << C_RESET << "\n";
                return;
            }
            auto& h = heists[arg1];
            h.enabled = !h.enabled;
            SaveHeistsConfig();
            std::cout << (h.enabled ? C_GREEN : C_YELLOW) << h.name << " is now "
                      << (h.enabled ? "ENABLED" : "DISABLED") << " (saved to config/heists.ini)" << C_RESET << "\n";
            return;
        }
        if (cmd == "tx") {
            std::cout << C_CYAN << "--- AUTHORITATIVE TRANSACTION LEDGER ---" << C_RESET << "\n";
            if (txLedger.empty()) { std::cout << "  (No transactions yet.)\n"; return; }
            for (const auto& t : txLedger) {
                std::cout << "  #" << std::setw(4) << std::left << t.id << " [" << t.time << "] "
                          << t.playerUuid << " " << std::setw(10) << std::left << t.type << " "
                          << std::setw(26) << std::left << t.item
                          << " " << std::setw(10) << std::right << (t.deltaCash >= 0 ? ("+$" + std::to_string(t.deltaCash)) : ("-$" + std::to_string(-t.deltaCash)))
                          << " +" << t.deltaRp << "RP  "
                          << (t.status == "APPROVED" ? C_GREEN : C_RED) << t.status << C_RESET << "\n";
            }
            return;
        }
        if (cmd == "give") {
            if (!allowAdminCommands) {
                std::cout << C_RED << "Admin commands disabled in server.ini" << C_RESET << "\n";
                return;
            }
            PlayerRecord* target = nullptr;
            int64_t addCash = 0, addRp = 0;
            if (arg1.rfind("lso-", 0) == 0) {
                target = FindPlayer(arg1);
                addCash = std::strtoll(arg2.c_str(), nullptr, 10);
                addRp   = arg3.empty() ? 0 : std::strtoll(arg3.c_str(), nullptr, 10);
            } else {
                target = FindPlayer("");
                addCash = std::strtoll(arg1.c_str(), nullptr, 10);
                addRp   = arg2.empty() ? 0 : std::strtoll(arg2.c_str(), nullptr, 10);
            }
            if (!target || arg1.empty()) {
                std::cout << C_YELLOW << "Usage: give [uuid] <bankCash> [rp]" << C_RESET << "\n";
                return;
            }
            target->bank = std::max<int64_t>(0, target->bank + addCash);
            target->rp   = std::max<int64_t>(0, target->rp + addRp);
            target->rank = ComputeRankFromRP(target->rp);
            RecordTx(*target, "ADMIN", "Backend Grant", addCash, addRp, true, "Synced on heartbeat");
            return;
        }
        if (cmd == "tunables") {
            std::cout << C_CYAN << "--- GLOBAL ECONOMY & RP TUNABLES ---" << C_RESET << "\n";
            for (const auto& kv : tunables) {
                std::cout << "  " << std::setw(34) << std::left << kv.first << " = " << kv.second << "\n";
            }
            return;
        }
        if (cmd == "set") {
            if (arg1.empty() || arg2.empty()) {
                std::cout << C_YELLOW << "Usage: set <KEY> <VALUE>" << C_RESET << "\n";
                return;
            }
            tunables[arg1] = arg2;
            SaveTunables();
            std::cout << C_GREEN << "Updated " << arg1 << " = " << arg2 << " (saved to config/economy.ini)" << C_RESET << "\n";
            return;
        }
        if (cmd == "called") {
            std::cout << C_GREEN << "--- MODULES CALLED THIS SESSION ---" << C_RESET << "\n";
            int shown = 0;
            for (const auto& m : modules) {
                if (m.callCount == 0) continue;
                std::cout << "  " << std::setw(34) << std::left << m.script
                          << " [" << std::setw(14) << m.status << "] calls=" << m.callCount
                          << " last=" << m.lastTime << " " << m.lastDetail << "\n";
                shown++;
            }
            if (!shown) std::cout << "  (None yet.)\n";
            return;
        }
        if (cmd == "notcalled") {
            std::cout << C_YELLOW << "--- HOOKED MODULES NOT YET CALLED ---" << C_RESET << "\n";
            for (const auto& m : modules) {
                if ((m.status == "NATIVE_LOADED" || m.status == "OFFLINE_DRIVER") && m.callCount == 0) {
                    std::cout << "  " << std::setw(34) << std::left << m.script << " " << m.subsystem << "\n";
                }
            }
            return;
        }
        if (cmd == "unhooked") {
            std::string filt = arg1;
            std::transform(filt.begin(), filt.end(), filt.begin(), ::tolower);
            int shown = 0, total = 0;
            for (const auto& m : modules) {
                if (m.status != "NOT_HOOKED_YET") continue;
                std::string low = m.script + " " + m.subsystem;
                std::transform(low.begin(), low.end(), low.begin(), ::tolower);
                if (!filt.empty() && low.find(filt) == std::string::npos) continue;
                total++;
                if (shown < 40) {
                    std::cout << "  " << std::setw(36) << std::left << m.script << " " << m.subsystem << "\n";
                    shown++;
                }
            }
            std::cout << "  Showing " << shown << " of " << total << " unhooked scripts.\n";
            return;
        }
        std::cout << C_RED << "Unknown command: " << cmd << C_RESET << " (type 'help')\n";
    }

    static std::string JsonEsc(const std::string& s) {
        std::string o;
        o.reserve(s.size() + 8);
        for (char c : s) {
            if (c == '"' || c == '\\') { o.push_back('\\'); o.push_back(c); }
            else if (c == '\n') o += "\\n";
            else if (c == '\r') {}
            else if (static_cast<unsigned char>(c) < 0x20) {}
            else o.push_back(c);
        }
        return o;
    }

    static std::string JsonStrField(const std::string& body, const std::string& key) {
        std::string pat = "\"" + key + "\"";
        auto p = body.find(pat);
        if (p == std::string::npos) return "";
        p = body.find(':', p + pat.size());
        if (p == std::string::npos) return "";
        p++;
        while (p < body.size() && (body[p] == ' ' || body[p] == '\t')) p++;
        if (p >= body.size()) return "";
        if (body[p] == '"') {
            size_t e = p + 1;
            std::string val;
            while (e < body.size() && body[e] != '"') {
                if (body[e] == '\\' && e + 1 < body.size()) e++;
                val.push_back(body[e++]);
            }
            return val;
        }
        size_t e = p;
        while (e < body.size() && body[e] != ',' && body[e] != '}' && body[e] != ' ') e++;
        return body.substr(p, e - p);
    }

    static int64_t JsonIntField(const std::string& body, const std::string& key, int64_t def = 0) {
        std::string s = JsonStrField(body, key);
        if (s.empty()) return def;
        return std::strtoll(s.c_str(), nullptr, 10);
    }

    std::string BuildStateJson() const {
        std::ostringstream o;
        o << "{\"serverName\":\"" << JsonEsc(serverName) << "\","
          << "\"activeMode\":\"" << JsonEsc(activeMode) << "\","
          << "\"activeInterior\":\"" << JsonEsc(activeInterior) << "\","
          << "\"activeMission\":\"" << JsonEsc(activeMission) << "\","
          << "\"totalRpcs\":" << totalRpcServed << ","
          << "\"totalTxApproved\":" << totalTxApproved << ",";

        o << "\"tunables\":{";
        bool first = true;
        for (const auto& kv : tunables) {
            if (!first) o << ",";
            first = false;
            o << "\"" << JsonEsc(kv.first) << "\":\"" << JsonEsc(kv.second) << "\"";
        }
        o << "},\"allProps\":[";
        for (size_t i = 0; i < propertyRows.size(); ++i) {
            if (i) o << ",";
            o << "\"" << JsonEsc(propertyRows[i].id) << "\"";
        }
        o << "],\"players\":[";
        first = true;
        for (const auto& kv : playersByUuid) {
            const auto& p = kv.second;
            if (!first) o << ",";
            first = false;
            o << "{\"uuid\":\"" << JsonEsc(p.uuid) << "\","
              << "\"displayName\":\"" << JsonEsc(p.displayName) << "\","
              << "\"charSlot\":" << p.charSlot << ","
              << "\"rank\":" << p.rank << ","
              << "\"rp\":" << p.rp << ","
              << "\"bank\":" << p.bank << ","
              << "\"cash\":" << p.cash << ","
              << "\"online\":" << (p.online ? "true" : "false") << ","
              << "\"banned\":" << (p.banned ? "true" : "false") << ","
              << "\"banReason\":\"" << JsonEsc(p.banReason) << "\","
              << "\"props\":[";
            bool fp = true;
            for (const auto& pr : p.ownedProps) {
                if (!fp) o << ",";
                fp = false;
                o << "\"" << JsonEsc(pr) << "\"";
            }
            o << "]}";
        }
        o << "],\"activities\":[";
        first = true;
        for (const auto& id : spActivityOrder) {
            auto it = spActivities.find(id);
            if (it == spActivities.end()) continue;
            const auto& a = it->second;
            if (!first) o << ",";
            first = false;
            o << "{\"id\":\"" << JsonEsc(a.id) << "\",\"name\":\"" << JsonEsc(a.name)
              << "\",\"enabled\":" << (a.enabled ? "true" : "false")
              << ",\"payout\":" << a.payout << ",\"rp\":" << a.rp << "}";
        }
        o << "],\"heists\":[";
        first = true;
        for (const auto& id : heistOrder) {
            auto it = heists.find(id);
            if (it == heists.end()) continue;
            const auto& h = it->second;
            if (!first) o << ",";
            first = false;
            o << "{\"id\":\"" << JsonEsc(h.id) << "\",\"name\":\"" << JsonEsc(h.name)
              << "\",\"enabled\":" << (h.enabled ? "true" : "false")
              << ",\"finalePayout\":" << h.finalePayout << ",\"finaleRp\":" << h.finaleRp << "}";
        }
        o << "],\"tx\":[";
        size_t startTx = (txLedger.size() > 30) ? (txLedger.size() - 30) : 0;
        for (size_t i = startTx; i < txLedger.size(); ++i) {
            const auto& t = txLedger[i];
            if (i > startTx) o << ",";
            o << "{\"time\":\"" << JsonEsc(t.time) << "\",\"uuid\":\"" << JsonEsc(t.playerUuid)
              << "\",\"kind\":\"" << JsonEsc(t.type) << "\",\"reason\":\"" << JsonEsc(t.item)
              << "\",\"cash\":" << t.deltaCash << ",\"rp\":" << t.deltaRp
              << ",\"ok\":" << (t.status == "APPROVED" ? "true" : "false") << "}";
        }
        o << "]}";
        return o.str();
    }

    std::string HandleHttpRequest(const std::string& req) {
        auto sp1 = req.find(' ');
        if (sp1 == std::string::npos) return "";
        std::string method = req.substr(0, sp1);
        auto sp2 = req.find(' ', sp1 + 1);
        std::string path = (sp2 != std::string::npos) ? req.substr(sp1 + 1, sp2 - sp1 - 1) : "/";
        auto hdrEnd = req.find("\r\n\r\n");
        std::string body = (hdrEnd != std::string::npos) ? req.substr(hdrEnd + 4) : "";

        std::string ctype = "application/json";
        std::string payload = "{\"ok\":false,\"error\":\"Not found\"}";

        if (method == "GET" && path == "/") {
            ctype = "text/html; charset=utf-8";
            payload = lso_admin::kAdminUiHtml;
        } else if (method == "GET" && path == "/api/state") {
            payload = BuildStateJson();
        } else if (method == "POST" && path == "/api/reload") {
            ReloadAllConfigs();
            payload = "{\"ok\":true}";
        } else if (method == "POST" && path == "/api/tunables") {
            std::string k = JsonStrField(body, "key");
            std::string v = JsonStrField(body, "value");
            payload = SetTunableAndSave(k, v) ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Invalid key\"}";
        } else if (method == "POST" && path == "/api/activity") {
            std::string id = JsonStrField(body, "id");
            int en = static_cast<int>(JsonIntField(body, "enabled", 1));
            auto it = spActivities.find(id);
            if (it != spActivities.end()) {
                it->second.enabled = (en != 0);
                SaveActivitiesConfig();
                payload = "{\"ok\":true}";
            } else {
                payload = "{\"ok\":false,\"error\":\"Unknown activity\"}";
            }
        } else if (method == "POST" && path == "/api/heist") {
            std::string id = JsonStrField(body, "id");
            int en = static_cast<int>(JsonIntField(body, "enabled", 1));
            auto it = heists.find(id);
            if (it != heists.end()) {
                it->second.enabled = (en != 0);
                SaveHeistsConfig();
                payload = "{\"ok\":true}";
            } else {
                payload = "{\"ok\":false,\"error\":\"Unknown heist\"}";
            }
        } else if (method == "POST" && path == "/api/player/grant") {
            std::string uuid = JsonStrField(body, "uuid");
            int64_t cash = JsonIntField(body, "addCash", 0);
            int64_t bank = JsonIntField(body, "addBank", 0);
            int rank     = static_cast<int>(JsonIntField(body, "setRank", 0));
            int64_t rp   = JsonIntField(body, "addRp", 0);
            payload = GrantPlayerLevelAndMoney(uuid, cash, bank, rank, rp) ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Player not found\"}";
        } else if (method == "POST" && path == "/api/player/property") {
            std::string uuid = JsonStrField(body, "uuid");
            std::string prop = JsonStrField(body, "propId");
            bool grant = (JsonIntField(body, "grant", 1) != 0);
            payload = GrantOrRevokeProperty(uuid, prop, grant) ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Invalid request\"}";
        } else if (method == "POST" && path == "/api/player/ban") {
            std::string uuid = JsonStrField(body, "uuid");
            bool ban = (JsonIntField(body, "ban", 1) != 0);
            std::string reason = JsonStrField(body, "reason");
            payload = SetPlayerBanned(uuid, ban, reason) ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Player not found\"}";
        } else if (method == "POST" && path == "/api/player/delete") {
            std::string uuid = JsonStrField(body, "uuid");
            payload = DeletePlayer(uuid) ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Player not found\"}";
        } else if (method == "POST" && path == "/api/server/reset") {
            ResetAllServerCharacters();
            payload = "{\"ok\":true}";
        }

        std::ostringstream hdr;
        hdr << "HTTP/1.1 200 OK\r\n"
            << "Content-Type: " << ctype << "\r\n"
            << "Content-Length: " << payload.size() << "\r\n"
            << "Cache-Control: no-store\r\n"
            << "Connection: close\r\n\r\n";
        return hdr.str() + payload;
    }

    sock_t BindLoopbackUdp(uint16_t port) {
        sock_t s = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (s == INVALID_SOCKET) return INVALID_SOCKET;
        int reuse = 1;
        ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);
        if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            CLOSE_SOCK(s);
            return INVALID_SOCKET;
        }
        return s;
    }

    sock_t BindLoopbackTcp(uint16_t port) {
        sock_t s = ::socket(AF_INET, SOCK_STREAM, 0);
        if (s == INVALID_SOCKET) return INVALID_SOCKET;
        int reuse = 1;
        ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);
        if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 || ::listen(s, 16) < 0) {
            CLOSE_SOCK(s);
            return INVALID_SOCKET;
        }
        return s;
    }

    int Run(const std::string& cliDataDir) {
        resolvedDataDir = ResolveDataDir(cliDataDir);
        playersDir = resolvedDataDir + "/players";
        txLogPath = resolvedDataDir + "/transactions.log";
        LoadManifest(resolvedDataDir + "/gtao_modules.tsv");
        ReloadAllConfigs();
        LoadAllPlayersFromDisk();

        sock_t sock = BindLoopbackUdp(telemetryPort);
        if (sock == INVALID_SOCKET) { std::perror("bind telemetry UDP port"); return 1; }
        sock_t rpcSock = BindLoopbackUdp(rpcPort);
        if (rpcSock == INVALID_SOCKET) { std::perror("bind RPC UDP port"); CLOSE_SOCK(sock); return 1; }
        uint16_t guiPort = 47512;
        sock_t httpSock = BindLoopbackTcp(guiPort);

        PrintBanner();
        if (httpSock != INVALID_SOCKET) {
            std::cout << C_GREEN << "  SecuroServ Web GUI: " << C_BOLD << "http://127.0.0.1:" << guiPort << C_RESET << "\n\n" << std::flush;
        }

        bool stdinIsTty = IS_TTY_STDIN();
        (void)stdinIsTty;
        char buf[8192];
        while (g_running) {
#ifdef _WIN32
            WSAPOLLFD fds[3]{};
            int nfds = 0;
            fds[nfds].fd = sock; fds[nfds].events = POLLRDNORM; nfds++;
            fds[nfds].fd = rpcSock; fds[nfds].events = POLLRDNORM; nfds++;
            if (httpSock != INVALID_SOCKET) { fds[nfds].fd = httpSock; fds[nfds].events = POLLRDNORM; nfds++; }
            int rc = ::WSAPoll(fds, nfds, 100);
            if (rc > 0) {
                if (fds[0].revents & POLLRDNORM) {
                    int n = ::recvfrom(sock, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
                    if (n > 0) { buf[n] = '\0'; HandlePacket(std::string(buf, static_cast<size_t>(n))); }
                }
                if (fds[1].revents & POLLRDNORM) {
                    sockaddr_in peer{};
                    int peerLen = sizeof(peer);
                    int n = ::recvfrom(rpcSock, buf, sizeof(buf) - 1, 0, reinterpret_cast<sockaddr*>(&peer), &peerLen);
                    if (n > 0) {
                        buf[n] = '\0';
                        std::string reply = HandleRpc(std::string(buf, static_cast<size_t>(n)));
                        ::sendto(rpcSock, reply.c_str(), static_cast<int>(reply.size()), 0, reinterpret_cast<const sockaddr*>(&peer), peerLen);
                    }
                }
                if (httpSock != INVALID_SOCKET && (fds[2].revents & POLLRDNORM)) {
                    sock_t cli = ::accept(httpSock, nullptr, nullptr);
                    if (cli != INVALID_SOCKET) {
                        DWORD tvMs = 200;
                        ::setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tvMs), sizeof(tvMs));
                        int n = ::recv(cli, buf, sizeof(buf) - 1, 0);
                        if (n > 0) {
                            buf[n] = '\0';
                            std::string resp = HandleHttpRequest(std::string(buf, static_cast<size_t>(n)));
                            ::send(cli, resp.c_str(), static_cast<int>(resp.size()), 0);
                        }
                        CLOSE_SOCK(cli);
                    }
                }
            }
#else
            pollfd fds[4]{};
            int nfds = 0;
            int idxTel = nfds; fds[nfds].fd = sock; fds[nfds].events = POLLIN; nfds++;
            int idxRpc = nfds; fds[nfds].fd = rpcSock; fds[nfds].events = POLLIN; nfds++;
            int idxHttp = -1;
            if (httpSock != INVALID_SOCKET) { idxHttp = nfds; fds[nfds].fd = httpSock; fds[nfds].events = POLLIN; nfds++; }
            int idxStdin = -1;
            if (stdinIsTty) { idxStdin = nfds; fds[nfds].fd = STDIN_FILENO; fds[nfds].events = POLLIN; nfds++; }

            int rc = ::poll(fds, nfds, 200);
            if (rc <= 0) continue;

            if (fds[idxTel].revents & POLLIN) {
                ssize_t n = ::recvfrom(sock, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
                if (n > 0) { buf[n] = '\0'; HandlePacket(std::string(buf, static_cast<size_t>(n))); }
            }
            if (fds[idxRpc].revents & POLLIN) {
                sockaddr_in peer{};
                socklen_t peerLen = sizeof(peer);
                ssize_t n = ::recvfrom(rpcSock, buf, sizeof(buf) - 1, 0, reinterpret_cast<sockaddr*>(&peer), &peerLen);
                if (n > 0) {
                    buf[n] = '\0';
                    std::string reply = HandleRpc(std::string(buf, static_cast<size_t>(n)));
                    ::sendto(rpcSock, reply.c_str(), reply.size(), 0, reinterpret_cast<const sockaddr*>(&peer), peerLen);
                }
            }
            if (idxHttp >= 0 && (fds[idxHttp].revents & POLLIN)) {
                sock_t cli = ::accept(httpSock, nullptr, nullptr);
                if (cli != INVALID_SOCKET) {
                    timeval tv{};
                    tv.tv_sec = 0;
                    tv.tv_usec = 200000; // 200ms cap so speculative browser preconnects never hang shutdown
                    ::setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
                    ssize_t n = ::recv(cli, buf, sizeof(buf) - 1, 0);
                    if (n > 0) {
                        buf[n] = '\0';
                        std::string resp = HandleHttpRequest(std::string(buf, static_cast<size_t>(n)));
                        ::send(cli, resp.c_str(), resp.size(), 0);
                    }
                    CLOSE_SOCK(cli);
                }
            }
            if (idxStdin >= 0) {
                if (fds[idxStdin].revents & (POLLHUP | POLLERR | POLLNVAL)) {
                    stdinIsTty = false;
                } else if (fds[idxStdin].revents & POLLIN) {
                    std::string line;
                    if (!std::getline(std::cin, line)) stdinIsTty = false;
                    else HandleCommand(line);
                }
            }
#endif
        }

        if (httpSock != INVALID_SOCKET) CLOSE_SOCK(httpSock);
        CLOSE_SOCK(rpcSock);
        CLOSE_SOCK(sock);
        std::cout << C_YELLOW << "\n[lso_backend] Shutting down cleanly.\n" << C_RESET;
        return 0;
    }
};

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SetConsoleCtrlHandler(OnConsoleCtrl, TRUE);
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
#else
    struct sigaction sa{};
    sa.sa_handler = OnSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // No SA_RESTART so Ctrl+C / SIGTERM / SIGHUP wakes poll() immediately
    ::sigaction(SIGINT, &sa, nullptr);
    ::sigaction(SIGTERM, &sa, nullptr);
    ::sigaction(SIGHUP, &sa, nullptr);
#endif
    std::string cliDir = (argc >= 2 && argv[1][0] != '\0') ? argv[1] : "";
    BackendServer server;
    int rc = server.Run(cliDir);
#ifdef _WIN32
    WSACleanup();
#endif
    return rc;
}
