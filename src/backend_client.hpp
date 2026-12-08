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

        char buf[4096];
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
            } else if (parts[0] == "TX_OK") {
                if (parts.size() >= 6) r.finalAmount = std::strtoll(parts[5].c_str(), nullptr, 10);
                if (parts.size() >= 7) r.finalRp     = std::strtoll(parts[6].c_str(), nullptr, 10);
                if (parts.size() >= 8) r.curRankRp   = std::strtoll(parts[7].c_str(), nullptr, 10);
                if (parts.size() >= 9) r.nextRankRp  = std::strtoll(parts[8].c_str(), nullptr, 10);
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
