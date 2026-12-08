// Los Santos Offline — Standalone Local Authoritative Backend & Live GTAO Script Inspector
// Runs natively on Linux alongside GTA V (Story Mode -nobattleye):
//   - 127.0.0.1:47510 (UDP Telemetry): receives live GTAO script calls, ROS->Local swaps,
//     audio/cutscene/interior/web events, and unhandled misses from LSO.asi.
//   - 127.0.0.1:47511 (UDP Local RPC): two-way authoritative local host serving tunables
//     (`GET_TUNABLE`), verifying Eyefind Web Browser purchases (`BUY_CHECK`), and health checks (`PING`).
//
// Strictly offline Story Mode architecture: zero Shark Cards, zero ROS auth, zero Social Club,
// zero anti-cheat interaction.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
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
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

volatile sig_atomic_t g_running = 1;
void OnSignal(int) { g_running = 0; }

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

    // Live runtime counters from LSO.asi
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

struct WebPurchaseRecord {
    std::string time;
    std::string kind;   // VEHICLE or PROPERTY
    std::string itemId;
    int64_t price = 0;
    std::string decision; // APPROVED / DENIED
};

std::string NowTimeStr() {
    auto now = std::time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

std::vector<std::string> Split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, delim)) out.push_back(item);
    return out;
}

class BackendServer {
public:
    static constexpr uint16_t kPort = 47510;
    static constexpr uint16_t kRpcPort = 47511;

    std::string tunablesPath;
    std::vector<GtaoModuleInfo> modules;
    std::unordered_map<std::string, size_t> moduleByName;
    std::map<std::string, std::string> tunables;
    std::map<std::string, RosCallRecord> rosCalls;
    std::vector<WebPurchaseRecord> webLedger;

    bool clientConnected = false;
    bool verboseStream = true;
    std::string activeMode = "Story Mode (waiting for LSO.asi)";
    std::string activeInterior = "Exterior";
    std::string activeMission = "None";
    int64_t cash = 0;
    int64_t bank = 0;
    int rank = 0;

    uint64_t totalEvents = 0;
    uint64_t totalRosSwapped = 0;
    uint64_t totalRpcServed = 0;
    uint64_t totalMisses = 0;
    std::string lastPacketTime = "never";

    bool LoadManifest(const std::string& path) {
        std::ifstream f(path);
        if (!f) return false;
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

    bool LoadTunables(const std::string& path) {
        tunablesPath = path;
        std::ifstream f(path);
        if (!f) return false;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#') continue;
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            tunables[line.substr(0, eq)] = line.substr(eq + 1);
        }
        return true;
    }

    bool SaveTunables() const {
        if (tunablesPath.empty()) return false;
        std::ofstream f(tunablesPath, std::ios::trunc);
        if (!f) return false;
        f << "# Los Santos Offline - Local Replacement for GTA Online Cloud Tunables (Global_262145)\n"
          << "# Served locally via 127.0.0.1:47511 without Rockstar Online Services (ROS)\n";
        for (const auto& kv : tunables) {
            f << kv.first << "=" << kv.second << "\n";
        }
        return true;
    }

    double GetTunableDouble(const std::string& key, double fallback) const {
        auto it = tunables.find(key);
        if (it == tunables.end()) return fallback;
        char* endp = nullptr;
        double v = std::strtod(it->second.c_str(), &endp);
        if (endp == it->second.c_str()) return fallback;
        return v;
    }

    void PrintBanner() const {
        int cNative = 0, cDriver = 0, cStub = 0, cUnhooked = 0;
        for (const auto& m : modules) {
            if (m.status == "NATIVE_LOADED") cNative++;
            else if (m.status == "OFFLINE_DRIVER") cDriver++;
            else if (m.status == "STUBBED_ROS") cStub++;
            else cUnhooked++;
        }

        std::cout << C_BOLD << C_CYAN
                  << "======================================================================\n"
                  << "  LOS SANTOS OFFLINE — TWO-WAY LOCAL BACKEND & SCRIPT INSPECTOR\n"
                  << "======================================================================\n"
                  << C_RESET;
        std::cout << "  Telemetry Stream:           " << C_GREEN << "udp://127.0.0.1:" << kPort << C_RESET << "\n";
        std::cout << "  Authoritative Local RPC:    " << C_GREEN << "udp://127.0.0.1:" << kRpcPort << C_RESET
                  << "  (Tunables, Eyefind Web Ledger, Multi-Ownership)\n";
        std::cout << "  Decompiled GTAO Catalog:    " << C_BOLD << modules.size() << C_RESET << " scripts loaded\n"
                  << "    " << C_GREEN  << "NATIVE_LOADED:  " << cNative   << C_RESET << "  (Rockstar SP-safe scripts)\n"
                  << "    " << C_CYAN   << "OFFLINE_DRIVER: " << cDriver   << C_RESET << "  (ROS stripped, driven by LSO local backend)\n"
                  << "    " << C_YELLOW << "STUBBED_ROS:    " << cStub     << C_RESET << "  (Shark Cards / Store / Cloud cleanly stubbed)\n"
                  << "    " << C_DIM    << "NOT_HOOKED_YET: " << cUnhooked << C_RESET << "  (Available in v-decompiled-scripts catalog)\n";
        std::cout << "  Local Tunables Loaded:      " << C_BOLD << tunables.size() << C_RESET
                  << " (Unlimited Multi-Ownership=" << (tunables.count("ALLOW_MULTI_OWNERSHIP") ? tunables.at("ALLOW_MULTI_OWNERSHIP") : "1")
                  << ", Shark Cards=DISABLED)\n";
        std::cout << "  Commands: " << C_BOLD << "status | called | notcalled | unhooked [filter] | ros | web | tunables | set <K> <V> | quiet | verbose | quit\n"
                  << C_CYAN << "----------------------------------------------------------------------\n" << C_RESET;
    }

    // Handle two-way local RPC on 127.0.0.1:47511
    std::string HandleRpc(const std::string& raw) {
        std::string msg = raw;
        while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r')) msg.pop_back();
        if (msg.empty()) return "ERR|EMPTY";

        std::string ts = NowTimeStr();
        clientConnected = true;
        lastPacketTime = ts;
        totalRpcServed++;

        auto parts = Split(msg, '|');
        std::string op = parts.empty() ? "" : parts[0];

        if (op == "PING") {
            return "PONG|LSO_BACKEND|OK";
        }

        if (op == "GET_TUNABLE" && parts.size() >= 2) {
            const std::string& key = parts[1];
            auto it = tunables.find(key);
            std::string val = (it != tunables.end()) ? it->second : "NOT_FOUND";
            totalRosSwapped++;
            auto& rec = rosCalls["TUNABLES::" + key];
            rec.category = "TUNABLES";
            rec.name = key;
            rec.count++;
            rec.lastPayload = "RPC -> " + val;
            return "TUNABLE|" + key + "|" + val;
        }

        if (op == "BUY_CHECK" && parts.size() >= 5) {
            std::string kind = parts[1];
            std::string id = parts[2];
            int64_t basePrice = std::strtoll(parts[3].c_str(), nullptr, 10);
            int64_t funds = std::strtoll(parts[4].c_str(), nullptr, 10);

            // Hard-block any Shark Card / Store / cash-pack request
            std::string lowId = id;
            std::transform(lowId.begin(), lowId.end(), lowId.begin(), ::tolower);
            if (lowId.find("shark") != std::string::npos || lowId.find("store") != std::string::npos) {
                webLedger.push_back({ts, kind, id, basePrice, "BLOCKED_STORE"});
                std::cout << C_DIM << "[" << ts << "] " << C_RESET
                          << C_YELLOW << "[RPC_BLOCK] " << C_RESET
                          << "Blocked Rockstar Store/Shark Card item: " << id << "\n" << std::flush;
                return "BUY_DENY|Rockstar Store and Shark Cards are disabled offline";
            }

            double mult = std::max(0.0, GetTunableDouble("WEB_PRICE_MULTIPLIER", 1.0));
            int64_t finalPrice = static_cast<int64_t>(std::llround(basePrice * mult));
            if (finalPrice < 0) finalPrice = 0;

            totalRosSwapped++;
            auto& rec = rosCalls["NETSHOPPING::BUY_" + kind];
            rec.category = "NETSHOPPING";
            rec.name = "BUY_" + kind;
            rec.count++;

            if (funds < finalPrice) {
                rec.lastPayload = "DENY " + id + " (need $" + std::to_string(finalPrice) + ")";
                webLedger.push_back({ts, kind, id, finalPrice, "DENIED_FUNDS"});
                if (verboseStream) {
                    std::cout << C_DIM << "[" << ts << "] " << C_RESET
                              << C_RED << "[RPC_BUY  ] " << C_RESET
                              << kind << " " << C_BOLD << id << C_RESET
                              << " => " << C_RED << "DENIED (need $" << finalPrice << ", have $" << funds << ")" << C_RESET << "\n" << std::flush;
                }
                return "BUY_DENY|Insufficient funds (need $" + std::to_string(finalPrice) + ")";
            }

            rec.lastPayload = "OK " + id + " ($" + std::to_string(finalPrice) + ")";
            webLedger.push_back({ts, kind, id, finalPrice, "APPROVED"});
            if (verboseStream) {
                std::cout << C_DIM << "[" << ts << "] " << C_RESET
                          << C_GREEN << "[RPC_BUY  ] " << C_RESET
                          << kind << " " << C_BOLD << id << C_RESET
                          << " => " << C_GREEN << "APPROVED ($" << finalPrice << ")" << C_RESET << "\n" << std::flush;
            }
            return "BUY_OK|" + std::to_string(finalPrice);
        }

        return "ERR|UNKNOWN_OP";
    }

    void HandlePacket(const std::string& raw) {
        std::string msg = raw;
        while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r')) msg.pop_back();
        if (msg.empty()) return;

        auto parts = Split(msg, '|');
        std::string kind   = parts.size() > 0 ? parts[0] : "EVENT";
        std::string mod    = parts.size() > 1 ? parts[1] : "core";
        std::string action = parts.size() > 2 ? parts[2] : "";
        std::string result = parts.size() > 3 ? parts[3] : "OK";
        std::string detail = parts.size() > 4 ? parts[4] : "";

        std::string ts = NowTimeStr();
        clientConnected = true;
        lastPacketTime = ts;
        totalEvents++;

        if (kind == "STATE") {
            if (action == "MODE") activeMode = detail;
            else if (action == "INTERIOR") activeInterior = detail;
            else if (action == "MISSION") activeMission = detail;
            else if (action == "PROFILE") {
                std::sscanf(detail.c_str(), "rank=%d cash=%ld bank=%ld", &rank, &cash, &bank);
            }
        }

        auto it = moduleByName.find(mod);
        if (it != moduleByName.end()) {
            auto& m = modules[it->second];
            m.callCount++;
            m.lastDetail = action + (detail.empty() ? "" : (" (" + detail + ")"));
            m.lastResult = result;
            m.lastTime = ts;
        }

        if (kind == "ROS_LOCAL" || kind == "ROS_STUB") {
            totalRosSwapped++;
            std::string key = mod + "::" + action;
            auto& rec = rosCalls[key];
            rec.category = mod;
            rec.name = action;
            rec.count++;
            rec.lastPayload = result + (detail.empty() ? "" : (" -> " + detail));
        }

        bool isMiss = (kind == "MISS" || result == "FAIL" || result == "UNHANDLED" || result == "LOADED=0");
        if (isMiss) totalMisses++;

        if (!verboseStream && !isMiss && kind != "STATE") return;

        const char* color = C_GREEN;
        if (kind == "ROS_LOCAL") color = C_CYAN;
        else if (kind == "ROS_STUB") color = C_YELLOW;
        else if (kind == "AUDIO" || kind == "PHONE") color = C_MAG;
        else if (kind == "CUTSCENE" || kind == "INTERIOR") color = C_BLUE;
        else if (kind == "WEB") color = C_CYAN;
        else if (isMiss) color = C_RED;
        else if (kind == "STATE") color = C_BOLD;

        std::cout << C_DIM << "[" << ts << "] " << C_RESET
                  << color << "[" << std::setw(9) << std::left << kind << "]" << C_RESET << " "
                  << C_BOLD << mod << C_RESET;
        if (!action.empty()) std::cout << " :: " << action;
        if (!result.empty()) {
            const char* rc = isMiss ? C_RED : C_GREEN;
            std::cout << " => " << rc << result << C_RESET;
        }
        if (!detail.empty()) std::cout << C_DIM << "  (" << detail << ")" << C_RESET;
        std::cout << "\n" << std::flush;
    }

    void HandleCommand(const std::string& cmdLine) {
        std::stringstream ss(cmdLine);
        std::string cmd, arg1, arg2;
        ss >> cmd >> arg1 >> arg2;
        if (cmd.empty()) return;

        if (cmd == "quit" || cmd == "exit" || cmd == "q") {
            g_running = 0;
            return;
        }
        if (cmd == "help" || cmd == "?") {
            std::cout << "Commands:\n"
                      << "  status             Show live connection, player economy, RPC & module stats\n"
                      << "  called             List EVERY GTAO script/module actually called this session\n"
                      << "  notcalled          List hooked/native modules NOT yet called this session\n"
                      << "  unhooked [filter]  List unhooked GTAO scripts from v-decompiled-scripts\n"
                      << "  ros                Show all ROS/Online calls swapped out for local code\n"
                      << "  web                Show Eyefind Web Browser purchase ledger\n"
                      << "  tunables           Show local Global_262145 tunables\n"
                      << "  set <KEY> <VAL>    Hot-update a local tunable and save to tunables.ini\n"
                      << "  quiet / verbose    Toggle live event printing\n"
                      << "  quit               Stop backend\n";
            return;
        }
        if (cmd == "quiet") {
            verboseStream = false;
            std::cout << C_YELLOW << "Live stream muted (errors/misses & state changes still shown)." << C_RESET << "\n";
            return;
        }
        if (cmd == "verbose") {
            verboseStream = true;
            std::cout << C_GREEN << "Live stream enabled." << C_RESET << "\n";
            return;
        }
        if (cmd == "status") {
            int calledMods = 0, hookedMods = 0;
            for (const auto& m : modules) {
                if (m.status == "NATIVE_LOADED" || m.status == "OFFLINE_DRIVER") hookedMods++;
                if (m.callCount > 0) calledMods++;
            }
            std::cout << C_CYAN << "--- LSO BACKEND STATUS ---" << C_RESET << "\n"
                      << "  Game Link:     " << (clientConnected ? (std::string(C_GREEN) + "CONNECTED") : (std::string(C_YELLOW) + "WAITING FOR LSO.asi")) << C_RESET
                      << " (last packet: " << lastPacketTime << ")\n"
                      << "  Mode:          " << activeMode << "\n"
                      << "  Interior:      " << activeInterior << "\n"
                      << "  Active Job:    " << activeMission << "\n"
                      << "  Profile:       Rank " << rank << " | Cash $" << cash << " | Bank $" << bank << "\n"
                      << "  Modules:       " << calledMods << " called this session / " << hookedMods << " hooked / " << modules.size() << " total GTAO scripts\n"
                      << "  Events Seen:   " << totalEvents << " telemetry | " << C_GREEN << totalRpcServed << " RPC served" << C_RESET
                      << " | " << C_CYAN << totalRosSwapped << " ROS->LOCAL swapped" << C_RESET
                      << " | " << (totalMisses ? C_RED : C_GREEN) << totalMisses << " misses" << C_RESET << "\n";
            return;
        }
        if (cmd == "called") {
            std::cout << C_GREEN << "--- GTAO SCRIPTS / MODULES CALLED THIS SESSION ---" << C_RESET << "\n";
            int shown = 0;
            for (const auto& m : modules) {
                if (m.callCount == 0) continue;
                std::cout << "  " << std::setw(34) << std::left << m.script
                          << " [" << std::setw(14) << m.status << "]"
                          << " calls=" << std::setw(5) << m.callCount
                          << " last=" << m.lastTime << " " << m.lastResult << " " << m.lastDetail << "\n";
                shown++;
            }
            if (shown == 0) std::cout << "  (None yet — launch GTA V and enter Los Santos Offline!)\n";
            return;
        }
        if (cmd == "notcalled") {
            std::cout << C_YELLOW << "--- HOOKED / NATIVE MODULES NOT YET CALLED THIS SESSION ---" << C_RESET << "\n";
            for (const auto& m : modules) {
                if ((m.status == "NATIVE_LOADED" || m.status == "OFFLINE_DRIVER") && m.callCount == 0) {
                    std::cout << "  " << std::setw(34) << std::left << m.script
                              << " [" << std::setw(14) << m.status << "] " << m.subsystem << "\n";
                }
            }
            return;
        }
        if (cmd == "unhooked") {
            std::string filt = arg1;
            std::transform(filt.begin(), filt.end(), filt.begin(), ::tolower);
            std::cout << C_DIM << "--- UNHOOKED GTAO SCRIPTS IN v-decompiled-scripts"
                      << (filt.empty() ? "" : (" (filter: " + filt + ")")) << " ---" << C_RESET << "\n";
            int shown = 0, total = 0;
            for (const auto& m : modules) {
                if (m.status != "NOT_HOOKED_YET") continue;
                std::string low = m.script + " " + m.subsystem + " " + m.assets;
                std::transform(low.begin(), low.end(), low.begin(), ::tolower);
                if (!filt.empty() && low.find(filt) == std::string::npos) continue;
                total++;
                if (shown < 40) {
                    std::cout << "  " << std::setw(36) << std::left << m.script
                              << " (" << std::setw(7) << std::right << m.lines << " ln)  "
                              << m.subsystem << "\n";
                    shown++;
                }
            }
            std::cout << "  Showing " << shown << " of " << total << " matching unhooked scripts.\n";
            return;
        }
        if (cmd == "ros") {
            std::cout << C_CYAN << "--- ROS / ONLINE CALLS SWAPPED FOR LOCAL BACKEND CODE ---" << C_RESET << "\n";
            if (rosCalls.empty()) {
                std::cout << "  (None received yet.)\n";
                return;
            }
            for (const auto& kv : rosCalls) {
                const auto& r = kv.second;
                std::cout << "  " << std::setw(44) << std::left << (r.category + "::" + r.name)
                          << " count=" << std::setw(5) << r.count
                          << " last: " << r.lastPayload << "\n";
            }
            return;
        }
        if (cmd == "web") {
            std::cout << C_CYAN << "--- EYEFIND WEB BROWSER LOCAL PURCHASE LEDGER ---" << C_RESET << "\n";
            if (webLedger.empty()) {
                std::cout << "  (No web purchases yet — open Internet on your 3D iFruit Phone!)\n";
                return;
            }
            for (const auto& w : webLedger) {
                std::cout << "  [" << w.time << "] " << std::setw(9) << std::left << w.kind
                          << " " << std::setw(28) << std::left << w.itemId
                          << " $" << std::setw(10) << std::right << w.price
                          << "  " << (w.decision == "APPROVED" ? C_GREEN : C_RED) << w.decision << C_RESET << "\n";
            }
            return;
        }
        if (cmd == "tunables") {
            std::cout << C_CYAN << "--- LOCAL OFFLINE TUNABLES (Global_262145 REPLACEMENTS) ---" << C_RESET << "\n";
            for (const auto& kv : tunables) {
                std::cout << "  " << std::setw(38) << std::left << kv.first << " = " << kv.second << "\n";
            }
            return;
        }
        if (cmd == "set") {
            if (arg1.empty() || arg2.empty()) {
                std::cout << C_YELLOW << "Usage: set <TUNABLE_KEY> <VALUE>  (e.g. set WEB_PRICE_MULTIPLIER 0.5)" << C_RESET << "\n";
                return;
            }
            tunables[arg1] = arg2;
            SaveTunables();
            std::cout << C_GREEN << "Updated tunable: " << arg1 << " = " << arg2 << " (saved to tunables.ini)" << C_RESET << "\n";
            return;
        }
        std::cout << C_RED << "Unknown command: " << cmd << C_RESET << " (type 'help')\n";
    }

    int BindLoopbackUdp(uint16_t port) {
        int s = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (s < 0) return -1;
        int reuse = 1;
        ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 127.0.0.1 ONLY!
        addr.sin_port = htons(port);
        if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            ::close(s);
            return -1;
        }
        return s;
    }

    int Run(const std::string& dataDir) {
        LoadManifest(dataDir + "/gtao_modules.tsv");
        LoadTunables(dataDir + "/tunables.ini");

        int sock = BindLoopbackUdp(kPort);
        if (sock < 0) {
            std::perror("bind 127.0.0.1:47510");
            return 1;
        }
        int rpcSock = BindLoopbackUdp(kRpcPort);
        if (rpcSock < 0) {
            std::perror("bind 127.0.0.1:47511");
            ::close(sock);
            return 1;
        }

        PrintBanner();

        bool stdinIsTty = (::isatty(STDIN_FILENO) != 0);
        pollfd fds[3]{};
        fds[0].fd = sock;
        fds[0].events = POLLIN;
        fds[1].fd = rpcSock;
        fds[1].events = POLLIN;
        fds[2].fd = STDIN_FILENO;
        fds[2].events = POLLIN;

        char buf[4096];
        while (g_running) {
            int nfds = stdinIsTty ? 3 : 2;
            int rc = ::poll(fds, nfds, 250);
            if (rc <= 0) continue;

            if (fds[0].revents & POLLIN) {
                ssize_t n = ::recvfrom(sock, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
                if (n > 0) {
                    buf[n] = '\0';
                    HandlePacket(std::string(buf, static_cast<size_t>(n)));
                }
            }
            if (fds[1].revents & POLLIN) {
                sockaddr_in peer{};
                socklen_t peerLen = sizeof(peer);
                ssize_t n = ::recvfrom(rpcSock, buf, sizeof(buf) - 1, 0,
                                       reinterpret_cast<sockaddr*>(&peer), &peerLen);
                if (n > 0) {
                    buf[n] = '\0';
                    std::string reply = HandleRpc(std::string(buf, static_cast<size_t>(n)));
                    ::sendto(rpcSock, reply.c_str(), reply.size(), 0,
                             reinterpret_cast<const sockaddr*>(&peer), peerLen);
                }
            }
            if (stdinIsTty && (fds[2].revents & POLLIN)) {
                std::string line;
                if (!std::getline(std::cin, line)) {
                    stdinIsTty = false;
                } else {
                    HandleCommand(line);
                }
            }
        }

        ::close(rpcSock);
        ::close(sock);
        std::cout << C_YELLOW << "\n[lso_backend] Shutting down cleanly.\n" << C_RESET;
        return 0;
    }
};

} // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);

    std::string dataDir = "./data";
    if (argc >= 2 && argv[1][0] != '\0') {
        dataDir = argv[1];
    }

    BackendServer server;
    return server.Run(dataDir);
}
