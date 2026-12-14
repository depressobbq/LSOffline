#pragma once

#include "shv_bridge.hpp"
#include <cstdlib>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace lso {

struct BackendTxResult {
    bool approved = false;
    bool backendReachable = false;
    int64_t bank = 0;
    int64_t cash = 0;
    int64_t rp = 0;
    int rank = 1;
    int64_t finalAmount = 0;
    int64_t finalRp = 0;
    int64_t curRankRp = 0;
    int64_t nextRankRp = 800;
    std::string playerUuid;
    std::string error;
    bool hasSyncedProps = false;
    std::vector<std::string> syncedProps;
    bool wasReset = false;
};

struct BackendHeistInfo {
    std::string id;
    std::string name;
    bool enabled = true;
    int64_t setupCost = 25000;
    uint32_t prepMask = 0;
    int prepCount = 2;
    int64_t prepPayout = 25000;
    int64_t prepRp = 2500;
    int64_t finalePayout = 250000;
    int64_t finaleRp = 6000;
    int completions = 0;
    std::vector<std::string> prepNames;
};

struct BackendPropertyRow {
    std::string id;
    float extX = 0, extY = 0, extZ = 0, extH = 0;
    float intX = 0, intY = 0, intZ = 0, intH = 0;
    float exitX = 0, exitY = 0, exitZ = 0;
    float termX = 0, termY = 0, termZ = 0;
    float dropX = 0, dropY = 0, dropZ = 0;
    std::string primaryIpl;
    std::vector<std::string> unsetupSets;
    std::vector<std::string> entitySets;
};

struct BackendCutsceneRow {
    std::string key;
    std::string cutsceneName;
    int64_t pbMale = 0;
    int64_t pbFemale = 0;
    bool useOrigin = false;
    float originX = 0, originY = 0, originZ = 0, originH = 0;
    std::string extraIpl;
    float extraIntX = 0, extraIntY = 0, extraIntZ = 0;
    std::vector<std::string> extraSets;
    std::vector<std::string> secondaryEntities;
};

struct BackendExoticData {
    bool loaded = false;
    float dropX = 1170.1599f, dropY = -2973.4897f, dropZ = 4.902108f;
    float radius = 7.0f;
    int blipSprite = 780;
    int blipColor = 5;
    std::vector<std::string> models;
    struct Spot { float x, y, z; };
    std::vector<Spot> spawns;
};

struct BackendSpawnRow {
    std::string category;
    std::string id;
    float x = 0, y = 0, z = 0;
    std::string model;
    int guards = 0;
    std::string enemyModel;
    std::string weapon;
    std::string label;
};

struct BackendRankInfo {
    bool valid = false;
    int rank = 1;
    int64_t curFloor = 0;
    int64_t nextCeil = 800;
    int maxHealth = 238;
    std::string unlockNote;
};

struct BackendInteractionRow {
    std::string scope;
    std::string action;
    float x = 0, y = 0, z = 0, radius = 1.8f;
    std::string label;
    std::string helpText;
    int64_t cashDelta = 0;
    int64_t rpReward = 0;
};

struct BackendShopRow {
    std::string kind;     // "shop" or "item"
    std::string shopType; // customs, clothing, convenience, ammunation
    std::string id;
    float x = 0, y = 0, z = 0, radius = 2.4f;
    int sprite = 0;
    int color = 0;
    int64_t price = 0;
    std::string extra;
    std::string label;
};

struct BackendEconomyRates {
    bool synced = false;
    double vehPriceMult = 1.0;
    double propPriceMult = 1.0;
    double payoutMult = 1.0;
    double rpMult = 1.0;
    double spActivityMult = 1.0;
    double bizProdMult = 1.0;
};

struct BackendActivityInfo {
    std::string id;
    std::string name;
    bool enabled = true;
    int64_t payout = 15000;
    int64_t rp = 650;
    int completions = 0;
    int64_t bestScore = 0;
};

// Localhost UDP client (127.0.0.1:47510 telemetry + 127.0.0.1:47511 authoritative transaction RPC)
// Connects LSO.asi to the standalone native `lso_backend` server so every session handshake,
// cash/bank spend, reward grant, property purchase, and vehicle purchase is server-authoritative.
class BackendClient {
public:
    static constexpr uint16_t kPort = 47510;
    static constexpr uint16_t kRpcPort = 47511;

    SOCKET sock = INVALID_SOCKET;
    SOCKET rpcSock = INVALID_SOCKET;
    sockaddr_in dest{};
    sockaddr_in rpcDest{};
    bool initialized = false;
    bool rpcOnline = false;
    std::mutex mtx;

    static BackendClient& Instance() {
        static BackendClient inst;
        return inst;
    }

    void EnsureInit() {
        if (initialized) return;
        initialized = true;

        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;

        sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock != INVALID_SOCKET) {
            u_long nonBlocking = 1;
            ioctlsocket(sock, FIONBIO, &nonBlocking);
        }

        rpcSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (rpcSock != INVALID_SOCKET) {
            u_long nonBlocking = 1;
            ioctlsocket(rpcSock, FIONBIO, &nonBlocking);
        }

        dest.sin_family = AF_INET;
        dest.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        dest.sin_port = htons(kPort);

        rpcDest.sin_family = AF_INET;
        rpcDest.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        rpcDest.sin_port = htons(kRpcPort);
    }

    static std::string Sanitize(const std::string& in) {
        std::string out = in;
        for (char& c : out) {
            if (c == '|' || c == '\n' || c == '\r') c = ' ';
        }
        return out;
    }

    static std::vector<std::string> Split(const std::string& s, char delim) {
        std::vector<std::string> out;
        std::stringstream ss(s);
        std::string item;
        while (std::getline(ss, item, delim)) out.push_back(item);
        return out;
    }

    void Emit(const std::string& kind, const std::string& moduleName,
              const std::string& action, const std::string& result,
              const std::string& detail = "") {
        std::lock_guard<std::mutex> lock(mtx);
        EnsureInit();

        std::string pkt = Sanitize(kind) + "|" + Sanitize(moduleName) + "|" +
                          Sanitize(action) + "|" + Sanitize(result) + "|" +
                          Sanitize(detail);

        if (sock != INVALID_SOCKET) {
            sendto(sock, pkt.c_str(), static_cast<int>(pkt.size()), 0,
                   reinterpret_cast<const sockaddr*>(&dest), sizeof(dest));
        }
    }

    bool QueryRpc(const std::string& req, std::string& respOut, int timeoutMs = 60) {
        std::lock_guard<std::mutex> lock(mtx);
        EnsureInit();
        if (rpcSock == INVALID_SOCKET) return false;

        char drainBuf[512];
        while (recvfrom(rpcSock, drainBuf, sizeof(drainBuf), 0, nullptr, nullptr) > 0) {}

        int sent = sendto(rpcSock, req.c_str(), static_cast<int>(req.size()), 0,
                          reinterpret_cast<const sockaddr*>(&rpcDest), sizeof(rpcDest));
        if (sent <= 0) return false;

        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(rpcSock, &readSet);
        timeval tv{};
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;

        int ready = select(0, &readSet, nullptr, nullptr, &tv);
        if (ready <= 0) {
            rpcOnline = false;
            return false;
        }

        char buf[16384];
        int n = recvfrom(rpcSock, buf, sizeof(buf) - 1, 0, nullptr, nullptr);
        if (n <= 0) {
            rpcOnline = false;
            return false;
        }
        buf[n] = '\0';
        respOut.assign(buf, static_cast<size_t>(n));
        while (!respOut.empty() && (respOut.back() == '\n' || respOut.back() == '\r')) {
            respOut.pop_back();
        }
        rpcOnline = true;
        return true;
    }

    static BackendTxResult ParseTxReply(bool gotReply, const std::string& resp) {
        BackendTxResult r{};
        r.backendReachable = gotReply;
        if (!gotReply) {
            r.error = "Backend server offline (start lso_backend)";
            return r;
        }
        auto parts = Split(resp, '|');
        if (parts.empty()) {
            r.error = "Invalid backend reply";
            return r;
        }
        if ((parts[0] == "TX_OK" || parts[0] == "WELCOME" || parts[0] == "SYNC") && parts.size() >= 5) {
            r.approved = true;
            r.bank = std::strtoll(parts[1].c_str(), nullptr, 10);
            r.cash = std::strtoll(parts[2].c_str(), nullptr, 10);
            r.rp   = std::strtoll(parts[3].c_str(), nullptr, 10);
            r.rank = std::atoi(parts[4].c_str());
            if (parts[0] == "WELCOME") {
                if (parts.size() >= 6) r.playerUuid = parts[5];
                if (parts.size() >= 7) r.curRankRp  = std::strtoll(parts[6].c_str(), nullptr, 10);
                if (parts.size() >= 8) r.nextRankRp = std::strtoll(parts[7].c_str(), nullptr, 10);
                if (parts.size() >= 9 && parts[8] == "RESET") r.wasReset = true;
            } else if (parts[0] == "TX_OK") {
                if (parts.size() >= 6) r.finalAmount = std::strtoll(parts[5].c_str(), nullptr, 10);
                if (parts.size() >= 7) r.finalRp     = std::strtoll(parts[6].c_str(), nullptr, 10);
                if (parts.size() >= 8) r.curRankRp   = std::strtoll(parts[7].c_str(), nullptr, 10);
                if (parts.size() >= 9) r.nextRankRp  = std::strtoll(parts[8].c_str(), nullptr, 10);
            } else if (parts[0] == "SYNC") {
                if (parts.size() >= 6) {
                    r.hasSyncedProps = true;
                    r.syncedProps = ParseCsvDash(parts[5]);
                }
            }
            return r;
        }
        if ((parts[0] == "TX_DENY" || parts[0] == "BUY_DENY" || parts[0] == "ERR") && parts.size() >= 2) {
            r.error = parts[1];
            return r;
        }
        r.error = "Transaction rejected by backend";
        return r;
    }

    BackendTxResult Handshake(const std::string& playerId, int64_t bank, int64_t cash,
                              int64_t rp, int rank, const std::vector<std::string>& ownedProps) {
        std::string propCsv;
        for (size_t i = 0; i < ownedProps.size(); ++i) {
            if (i) propCsv += ",";
            propCsv += Sanitize(ownedProps[i]);
        }
        std::string req = "HELLO|" + Sanitize(playerId) + "|" + std::to_string(bank) + "|" +
                          std::to_string(cash) + "|" + std::to_string(rp) + "|" +
                          std::to_string(rank) + "|" + propCsv;
        std::string resp;
        bool ok = QueryRpc(req, resp, 150);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult Heartbeat(const std::string& playerId) {
        std::string resp;
        bool ok = QueryRpc("HEARTBEAT|" + Sanitize(playerId), resp, 25);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult TxSpend(const std::string& playerId, const std::string& reason, int64_t amount) {
        std::string req = "TX_SPEND|" + Sanitize(playerId) + "|" + Sanitize(reason) + "|" + std::to_string(amount);
        std::string resp;
        bool ok = QueryRpc(req, resp, 80);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult TxEarn(const std::string& playerId, const std::string& reason,
                           int64_t cashAmount, int64_t rpAmount, bool toBank) {
        std::string req = "TX_EARN|" + Sanitize(playerId) + "|" + Sanitize(reason) + "|" +
                          std::to_string(cashAmount) + "|" + std::to_string(rpAmount) + "|" +
                          (toBank ? "1" : "0");
        std::string resp;
        bool ok = QueryRpc(req, resp, 80);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult TxBuyProperty(const std::string& playerId, const std::string& propId,
                                  const std::string& bizType, int64_t basePrice) {
        std::string req = "TX_BUY_PROP|" + Sanitize(playerId) + "|" + Sanitize(propId) + "|" +
                          Sanitize(bizType) + "|" + std::to_string(basePrice);
        std::string resp;
        bool ok = QueryRpc(req, resp, 80);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult TxBuyVehicle(const std::string& playerId, Hash modelHash,
                                 const std::string& displayName, int64_t basePrice) {
        std::string req = "TX_BUY_VEH|" + Sanitize(playerId) + "|" + std::to_string(modelHash) + "|" +
                          Sanitize(displayName) + "|" + std::to_string(basePrice);
        std::string resp;
        bool ok = QueryRpc(req, resp, 80);
        return ParseTxReply(ok, resp);
    }

    BackendTxResult TxDeposit(const std::string& playerId, int64_t amount) {
        std::string req = "TX_DEPOSIT|" + Sanitize(playerId) + "|" + std::to_string(amount);
        std::string resp;
        bool ok = QueryRpc(req, resp, 80);
        return ParseTxReply(ok, resp);
    }

    BackendEconomyRates QueryEconomy() {
        BackendEconomyRates e{};
        std::string resp;
        if (!QueryRpc("GET_ECONOMY", resp, 40)) return e;
        auto parts = Split(resp, '|');
        if (parts.size() >= 7 && parts[0] == "ECON") {
            e.synced = true;
            e.vehPriceMult   = std::max(0.0, std::strtod(parts[1].c_str(), nullptr));
            e.propPriceMult  = std::max(0.0, std::strtod(parts[2].c_str(), nullptr));
            e.payoutMult     = std::max(0.1, std::strtod(parts[3].c_str(), nullptr));
            e.rpMult         = std::max(0.1, std::strtod(parts[4].c_str(), nullptr));
            e.spActivityMult = std::max(0.1, std::strtod(parts[5].c_str(), nullptr));
            e.bizProdMult    = std::max(0.1, std::strtod(parts[6].c_str(), nullptr));
        }
        return e;
    }

    bool QueryActivities(std::vector<BackendActivityInfo>& out, const std::string& playerId = "") {
        out.clear();
        std::string resp;
        std::string req = playerId.empty() ? "GET_ACTIVITIES" : ("GET_ACTIVITIES|" + Sanitize(playerId));
        if (!QueryRpc(req, resp, 60)) return false;
        const std::string prefix = "ACTIVITIES|";
        if (resp.rfind(prefix, 0) != 0) return false;
        std::string payload = resp.substr(prefix.size());
        if (payload.empty()) return true;
        for (const auto& entry : Split(payload, ';')) {
            auto f = Split(entry, '~');
            if (f.size() < 7) continue;
            BackendActivityInfo a;
            a.id          = f[0];
            a.name        = f[1];
            a.enabled     = (std::atoi(f[2].c_str()) != 0);
            a.payout      = std::strtoll(f[3].c_str(), nullptr, 10);
            a.rp          = std::strtoll(f[4].c_str(), nullptr, 10);
            a.completions = std::atoi(f[5].c_str());
            a.bestScore   = std::strtoll(f[6].c_str(), nullptr, 10);
            out.push_back(a);
        }
        return true;
    }

    bool StartActivity(const std::string& playerId, const std::string& actId,
                       int64_t& payoutOut, int64_t& rpOut, std::string& nameOut, std::string& errOut) {
        std::string resp;
        if (!QueryRpc("ACT_START|" + Sanitize(playerId) + "|" + Sanitize(actId), resp, 80)) {
            errOut = "Backend server offline (start lso_backend)";
            return false;
        }
        auto p = Split(resp, '|');
        if (p.size() >= 4 && p[0] == "ACT_OK") {
            payoutOut = std::strtoll(p[1].c_str(), nullptr, 10);
            rpOut     = std::strtoll(p[2].c_str(), nullptr, 10);
            nameOut   = p[3];
            return true;
        }
        errOut = (p.size() >= 2) ? p[1] : "Activity rejected by backend";
        return false;
    }

    BackendTxResult CompleteActivity(const std::string& playerId, const std::string& actId,
                                     int64_t score, int elapsedSec) {
        std::string req = "ACT_COMPLETE|" + Sanitize(playerId) + "|" + Sanitize(actId) + "|" +
                          std::to_string(score) + "|" + std::to_string(elapsedSec);
        std::string resp;
        bool ok = QueryRpc(req, resp, 100);
        return ParseTxReply(ok, resp);
    }

    bool QueryHeists(const std::string& playerId, std::vector<BackendHeistInfo>& out, bool& requirePrepsOut) {
        out.clear();
        requirePrepsOut = true;
        std::string resp;
        if (!QueryRpc("HEIST_LIST|" + Sanitize(playerId), resp, 80)) return false;
        auto top = Split(resp, '|');
        if (top.size() < 3 || top[0] != "HEISTS") return false;
        requirePrepsOut = (std::atoi(top[1].c_str()) != 0);
        if (top[2].empty()) return true;
        for (const auto& entry : Split(top[2], ';')) {
            auto f = Split(entry, '~');
            if (f.size() < 12) continue;
            BackendHeistInfo h;
            h.id           = f[0];
            h.name         = f[1];
            h.enabled      = (std::atoi(f[2].c_str()) != 0);
            h.setupCost    = std::strtoll(f[3].c_str(), nullptr, 10);
            h.prepMask     = static_cast<uint32_t>(std::strtoul(f[4].c_str(), nullptr, 10));
            h.prepCount    = std::atoi(f[5].c_str());
            h.prepPayout   = std::strtoll(f[6].c_str(), nullptr, 10);
            h.prepRp       = std::strtoll(f[7].c_str(), nullptr, 10);
            h.finalePayout = std::strtoll(f[8].c_str(), nullptr, 10);
            h.finaleRp     = std::strtoll(f[9].c_str(), nullptr, 10);
            h.completions  = std::atoi(f[10].c_str());
            h.prepNames    = Split(f[11], ',');
            out.push_back(h);
        }
        return true;
    }

    bool StartHeistPrep(const std::string& playerId, const std::string& heistId, int prepIdx,
                        int64_t& payoutOut, int64_t& rpOut, std::string& titleOut,
                        int64_t& setupChargedOut, int64_t& bankAfterOut, int64_t& cashAfterOut,
                        std::string& errOut) {
        std::string req = "HEIST_START_PREP|" + Sanitize(playerId) + "|" + Sanitize(heistId) + "|" + std::to_string(prepIdx);
        std::string resp;
        if (!QueryRpc(req, resp, 80)) { errOut = "Backend server offline"; return false; }
        auto p = Split(resp, '|');
        if (p.size() >= 7 && p[0] == "HEIST_OK") {
            payoutOut       = std::strtoll(p[1].c_str(), nullptr, 10);
            rpOut           = std::strtoll(p[2].c_str(), nullptr, 10);
            titleOut        = p[3];
            setupChargedOut = std::strtoll(p[4].c_str(), nullptr, 10);
            bankAfterOut    = std::strtoll(p[5].c_str(), nullptr, 10);
            cashAfterOut    = std::strtoll(p[6].c_str(), nullptr, 10);
            return true;
        }
        errOut = (p.size() >= 2) ? p[1] : "Heist prep rejected by backend";
        return false;
    }

    BackendTxResult CompleteHeistPrep(const std::string& playerId, const std::string& heistId, int prepIdx, int elapsedSec) {
        std::string req = "HEIST_COMPLETE_PREP|" + Sanitize(playerId) + "|" + Sanitize(heistId) + "|" +
                          std::to_string(prepIdx) + "|" + std::to_string(elapsedSec);
        std::string resp;
        bool ok = QueryRpc(req, resp, 100);
        return ParseTxReply(ok, resp);
    }

    bool StartHeistFinale(const std::string& playerId, const std::string& heistId,
                          int64_t& payoutOut, int64_t& rpOut, std::string& titleOut, std::string& errOut) {
        std::string req = "HEIST_START_FINALE|" + Sanitize(playerId) + "|" + Sanitize(heistId);
        std::string resp;
        if (!QueryRpc(req, resp, 80)) { errOut = "Backend server offline"; return false; }
        auto p = Split(resp, '|');
        if (p.size() >= 4 && p[0] == "HEIST_OK") {
            payoutOut = std::strtoll(p[1].c_str(), nullptr, 10);
            rpOut     = std::strtoll(p[2].c_str(), nullptr, 10);
            titleOut  = p[3];
            return true;
        }
        errOut = (p.size() >= 2) ? p[1] : "Heist finale rejected by backend";
        return false;
    }

    BackendTxResult CompleteHeistFinale(const std::string& playerId, const std::string& heistId, int elapsedSec) {
        std::string req = "HEIST_COMPLETE_FINALE|" + Sanitize(playerId) + "|" + Sanitize(heistId) + "|" +
                          std::to_string(elapsedSec);
        std::string resp;
        bool ok = QueryRpc(req, resp, 100);
        return ParseTxReply(ok, resp);
    }

    std::string QueryTunable(const std::string& key, const std::string& fallback) {
        std::string resp;
        if (QueryRpc("GET_TUNABLE|" + Sanitize(key), resp, 30)) {
            const std::string prefix = "TUNABLE|" + key + "|";
            if (resp.rfind(prefix, 0) == 0) {
                std::string val = resp.substr(prefix.size());
                if (val != "NOT_FOUND" && !val.empty()) return val;
            }
        }
        return fallback;
    }

    static std::vector<std::string> ParseCsvDash(const std::string& s) {
        std::vector<std::string> out;
        if (s.empty() || s == "-") return out;
        for (const auto& tok : Split(s, ',')) {
            if (!tok.empty() && tok != "-") out.push_back(tok);
        }
        return out;
    }

    BackendRankInfo QueryRankInfo(int64_t rp) {
        BackendRankInfo info;
        std::string resp;
        if (QueryRpc("GET_RANK_INFO|" + std::to_string(rp), resp, 40)) {
            auto parts = Split(resp, '|');
            if (parts.size() >= 6 && parts[0] == "RANK_INFO") {
                info.valid = true;
                info.rank = std::atoi(parts[1].c_str());
                info.curFloor = std::strtoll(parts[2].c_str(), nullptr, 10);
                info.nextCeil = std::strtoll(parts[3].c_str(), nullptr, 10);
                info.maxHealth = std::atoi(parts[4].c_str());
                info.unlockNote = parts[5];
            }
        }
        return info;
    }

    bool QueryProperties(std::vector<BackendPropertyRow>& out) {
        out.clear();
        size_t offset = 0;
        const size_t page = 6;
        while (true) {
            std::string resp;
            if (!QueryRpc("GET_PROPERTIES|" + std::to_string(offset) + "|" + std::to_string(page), resp, 60)) {
                return !out.empty();
            }
            auto parts = Split(resp, '|');
            if (parts.size() < 4 || parts[0] != "PROPS") break;
            size_t total = static_cast<size_t>(std::atoi(parts[1].c_str()));
            size_t count = static_cast<size_t>(std::atoi(parts[2].c_str()));
            if (count == 0) break;
            for (const auto& rec : Split(parts[3], ';')) {
                auto f = Split(rec, '~');
                if (f.size() < 9) continue;
                BackendPropertyRow r;
                r.id = f[0];
                auto ext = Split(f[1], ',');
                if (ext.size() >= 4) { r.extX = std::strtof(ext[0].c_str(), nullptr); r.extY = std::strtof(ext[1].c_str(), nullptr); r.extZ = std::strtof(ext[2].c_str(), nullptr); r.extH = std::strtof(ext[3].c_str(), nullptr); }
                auto in = Split(f[2], ',');
                if (in.size() >= 4) { r.intX = std::strtof(in[0].c_str(), nullptr); r.intY = std::strtof(in[1].c_str(), nullptr); r.intZ = std::strtof(in[2].c_str(), nullptr); r.intH = std::strtof(in[3].c_str(), nullptr); }
                auto ex = Split(f[3], ',');
                if (ex.size() >= 3) { r.exitX = std::strtof(ex[0].c_str(), nullptr); r.exitY = std::strtof(ex[1].c_str(), nullptr); r.exitZ = std::strtof(ex[2].c_str(), nullptr); }
                auto tm = Split(f[4], ',');
                if (tm.size() >= 3) { r.termX = std::strtof(tm[0].c_str(), nullptr); r.termY = std::strtof(tm[1].c_str(), nullptr); r.termZ = std::strtof(tm[2].c_str(), nullptr); }
                auto dr = Split(f[5], ',');
                if (dr.size() >= 3) { r.dropX = std::strtof(dr[0].c_str(), nullptr); r.dropY = std::strtof(dr[1].c_str(), nullptr); r.dropZ = std::strtof(dr[2].c_str(), nullptr); }
                r.primaryIpl = (f[6] == "-") ? "" : f[6];
                r.unsetupSets = ParseCsvDash(f[7]);
                r.entitySets = ParseCsvDash(f[8]);
                out.push_back(std::move(r));
            }
            offset += count;
            if (offset >= total) break;
        }
        return !out.empty();
    }

    bool QueryCutscenes(std::vector<BackendCutsceneRow>& out) {
        out.clear();
        size_t offset = 0;
        const size_t page = 6;
        while (true) {
            std::string resp;
            if (!QueryRpc("GET_CUTSCENES|" + std::to_string(offset) + "|" + std::to_string(page), resp, 60)) {
                return !out.empty();
            }
            auto parts = Split(resp, '|');
            if (parts.size() < 4 || parts[0] != "CUTSCENES") break;
            size_t total = static_cast<size_t>(std::atoi(parts[1].c_str()));
            size_t count = static_cast<size_t>(std::atoi(parts[2].c_str()));
            if (count == 0) break;
            for (const auto& rec : Split(parts[3], ';')) {
                auto f = Split(rec, '~');
                if (f.size() < 10) continue;
                BackendCutsceneRow c;
                c.key = f[0];
                c.cutsceneName = f[1];
                c.pbMale = std::strtoll(f[2].c_str(), nullptr, 10);
                c.pbFemale = std::strtoll(f[3].c_str(), nullptr, 10);
                c.useOrigin = (std::atoi(f[4].c_str()) != 0);
                auto orig = Split(f[5], ',');
                if (orig.size() >= 4) { c.originX = std::strtof(orig[0].c_str(), nullptr); c.originY = std::strtof(orig[1].c_str(), nullptr); c.originZ = std::strtof(orig[2].c_str(), nullptr); c.originH = std::strtof(orig[3].c_str(), nullptr); }
                c.extraIpl = (f[6] == "-") ? "" : f[6];
                auto ei = Split(f[7], ',');
                if (ei.size() >= 3) { c.extraIntX = std::strtof(ei[0].c_str(), nullptr); c.extraIntY = std::strtof(ei[1].c_str(), nullptr); c.extraIntZ = std::strtof(ei[2].c_str(), nullptr); }
                c.extraSets = ParseCsvDash(f[8]);
                c.secondaryEntities = ParseCsvDash(f[9]);
                out.push_back(std::move(c));
            }
            offset += count;
            if (offset >= total) break;
        }
        return !out.empty();
    }

    bool QueryExoticExports(BackendExoticData& out) {
        std::string resp;
        if (!QueryRpc("GET_EXOTIC_EXPORTS", resp, 60)) return false;
        auto parts = Split(resp, '|');
        if (parts.size() < 4 || parts[0] != "EXOTICS") return false;
        auto d = Split(parts[1], ',');
        if (d.size() >= 6) {
            out.dropX = std::strtof(d[0].c_str(), nullptr);
            out.dropY = std::strtof(d[1].c_str(), nullptr);
            out.dropZ = std::strtof(d[2].c_str(), nullptr);
            out.radius = std::strtof(d[3].c_str(), nullptr);
            out.blipSprite = std::atoi(d[4].c_str());
            out.blipColor = std::atoi(d[5].c_str());
        }
        out.models = ParseCsvDash(parts[2]);
        out.spawns.clear();
        for (const auto& sp : Split(parts[3], ';')) {
            auto c = Split(sp, ',');
            if (c.size() >= 3) {
                out.spawns.push_back({std::strtof(c[0].c_str(), nullptr),
                                      std::strtof(c[1].c_str(), nullptr),
                                      std::strtof(c[2].c_str(), nullptr)});
            }
        }
        out.loaded = true;
        return true;
    }

    bool QuerySpawns(const std::string& category, std::vector<BackendSpawnRow>& out) {
        out.clear();
        size_t offset = 0;
        const size_t page = 20;
        while (true) {
            std::string resp;
            if (!QueryRpc("GET_SPAWNS|" + Sanitize(category) + "|" + std::to_string(offset) + "|" + std::to_string(page), resp, 60)) {
                return !out.empty();
            }
            auto parts = Split(resp, '|');
            if (parts.size() < 4 || parts[0] != "SPAWNS") break;
            size_t total = static_cast<size_t>(std::atoi(parts[1].c_str()));
            size_t count = static_cast<size_t>(std::atoi(parts[2].c_str()));
            if (count == 0) break;
            for (const auto& rec : Split(parts[3], ';')) {
                auto f = Split(rec, '~');
                if (f.size() < 8) continue;
                BackendSpawnRow s;
                s.category = f[0];
                s.id = f[1];
                auto xyz = Split(f[2], ',');
                if (xyz.size() >= 3) { s.x = std::strtof(xyz[0].c_str(), nullptr); s.y = std::strtof(xyz[1].c_str(), nullptr); s.z = std::strtof(xyz[2].c_str(), nullptr); }
                s.model = (f[3] == "-") ? "" : f[3];
                s.guards = std::atoi(f[4].c_str());
                s.enemyModel = (f[5] == "-") ? "" : f[5];
                s.weapon = (f[6] == "-") ? "" : f[6];
                s.label = f[7];
                out.push_back(std::move(s));
            }
            offset += count;
            if (offset >= total) break;
        }
        return !out.empty();
    }

    bool QueryInteractions(std::vector<BackendInteractionRow>& out) {
        out.clear();
        size_t offset = 0;
        const size_t page = 10;
        while (true) {
            std::string resp;
            if (!QueryRpc("GET_INTERACTIONS|" + std::to_string(offset) + "|" + std::to_string(page), resp, 60)) {
                return !out.empty();
            }
            auto parts = Split(resp, '|');
            if (parts.size() < 4 || parts[0] != "INTERACTIONS") break;
            size_t total = static_cast<size_t>(std::atoi(parts[1].c_str()));
            size_t count = static_cast<size_t>(std::atoi(parts[2].c_str()));
            if (count == 0) break;
            for (const auto& rec : Split(parts[3], ';')) {
                auto f = Split(rec, '~');
                if (f.size() < 7) continue;
                BackendInteractionRow r;
                r.scope = f[0];
                r.action = f[1];
                auto xyzr = Split(f[2], ',');
                if (xyzr.size() >= 4) {
                    r.x = std::strtof(xyzr[0].c_str(), nullptr);
                    r.y = std::strtof(xyzr[1].c_str(), nullptr);
                    r.z = std::strtof(xyzr[2].c_str(), nullptr);
                    r.radius = std::strtof(xyzr[3].c_str(), nullptr);
                }
                r.label = f[3];
                r.helpText = f[4];
                r.cashDelta = std::strtoll(f[5].c_str(), nullptr, 10);
                r.rpReward  = std::strtoll(f[6].c_str(), nullptr, 10);
                out.push_back(std::move(r));
            }
            offset += count;
            if (offset >= total) break;
        }
        return !out.empty();
    }

    bool QueryShops(std::vector<BackendShopRow>& out) {
        out.clear();
        size_t offset = 0;
        const size_t page = 15;
        while (true) {
            std::string resp;
            if (!QueryRpc("GET_SHOPS|" + std::to_string(offset) + "|" + std::to_string(page), resp, 60)) {
                return !out.empty();
            }
            auto parts = Split(resp, '|');
            if (parts.size() < 4 || parts[0] != "SHOPS") break;
            size_t total = static_cast<size_t>(std::atoi(parts[1].c_str()));
            size_t count = static_cast<size_t>(std::atoi(parts[2].c_str()));
            if (count == 0) break;
            for (const auto& rec : Split(parts[3], ';')) {
                auto f = Split(rec, '~');
                if (f.size() < 8) continue;
                BackendShopRow r;
                r.kind = f[0];
                r.shopType = f[1];
                r.id = f[2];
                if (r.kind == "shop") {
                    auto xyzr = Split(f[3], ',');
                    if (xyzr.size() >= 4) {
                        r.x = std::strtof(xyzr[0].c_str(), nullptr);
                        r.y = std::strtof(xyzr[1].c_str(), nullptr);
                        r.z = std::strtof(xyzr[2].c_str(), nullptr);
                        r.radius = std::strtof(xyzr[3].c_str(), nullptr);
                    }
                } else {
                    r.extra = f[3];
                }
                r.sprite = std::atoi(f[4].c_str());
                r.color  = std::atoi(f[5].c_str());
                r.price  = std::strtoll(f[6].c_str(), nullptr, 10);
                r.label  = f[7];
                out.push_back(std::move(r));
            }
            offset += count;
            if (offset >= total) break;
        }
        return !out.empty();
    }

    void RosLocal(const std::string& ns, const std::string& callName,
                  const std::string& result, const std::string& detail = "") {
        Emit("ROS_LOCAL", ns, callName, result, detail);
    }

    void RosStub(const std::string& scriptName, const std::string& reason) {
        Emit("ROS_STUB", scriptName, "STUBBED_OFFLINE", "OK", reason);
    }

    void Script(const std::string& scriptName, const std::string& action,
                const std::string& result, const std::string& detail = "") {
        Emit("SCRIPT", scriptName, action, result, detail);
    }

    void State(const std::string& key, const std::string& value) {
        Emit("STATE", "freemode", key, "OK", value);
    }

    void Miss(const std::string& moduleName, const std::string& action, const std::string& detail) {
        Emit("MISS", moduleName, action, "FAIL", detail);
    }
};

} // namespace lso
