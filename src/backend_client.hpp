#pragma once

#include "shv_bridge.hpp"
#include <cstdlib>
#include <mutex>
#include <string>

namespace lso {

// Non-blocking localhost UDP client (127.0.0.1:47510 telemetry + 127.0.0.1:47511 local RPC)
// connecting LSO.asi to the standalone native Linux `lso_backend` authoritative local host.
// Guaranteed NEVER to stall GTA V's script fiber even when lso_backend is not running.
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
        dest.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // Strictly 127.0.0.1 localhost
        dest.sin_port = htons(kPort);

        rpcDest.sin_family = AF_INET;
        rpcDest.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // Strictly 127.0.0.1 localhost
        rpcDest.sin_port = htons(kRpcPort);
    }

    static std::string Sanitize(const std::string& in) {
        std::string out = in;
        for (char& c : out) {
            if (c == '|' || c == '\n' || c == '\r') c = ' ';
        }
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

    // Fast loopback RPC to lso_backend (127.0.0.1:47511). Max wait defaults to 15ms
    // so the game fiber never hiccups if lso_backend isn't running.
    bool QueryRpc(const std::string& req, std::string& respOut, int timeoutMs = 15) {
        std::lock_guard<std::mutex> lock(mtx);
        EnsureInit();
        if (rpcSock == INVALID_SOCKET) return false;

        // Drain any stale queued replies before issuing the new request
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

        char buf[1024];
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

    std::string QueryTunable(const std::string& key, const std::string& fallback) {
        std::string resp;
        if (QueryRpc("GET_TUNABLE|" + Sanitize(key), resp, 15)) {
            const std::string prefix = "TUNABLE|" + key + "|";
            if (resp.rfind(prefix, 0) == 0) {
                std::string val = resp.substr(prefix.size());
                if (val != "NOT_FOUND" && !val.empty()) return val;
            }
        }
        return fallback;
    }

    // Authoritative local purchase check via lso_backend (falls back cleanly if backend is closed)
    bool AuthorizePurchase(const std::string& kind, const std::string& id,
                           int64_t price, int64_t totalFunds,
                           int64_t& finalPriceOut, std::string& denyReasonOut) {
        finalPriceOut = price;
        denyReasonOut.clear();

        std::string req = "BUY_CHECK|" + Sanitize(kind) + "|" + Sanitize(id) + "|" +
                          std::to_string(price) + "|" + std::to_string(totalFunds);
        std::string resp;
        if (QueryRpc(req, resp, 20)) {
            if (resp.rfind("BUY_OK|", 0) == 0) {
                int64_t p = std::strtoll(resp.c_str() + 7, nullptr, 10);
                if (p >= 0) finalPriceOut = p;
                return true;
            }
            if (resp.rfind("BUY_DENY|", 0) == 0) {
                denyReasonOut = resp.substr(9);
                return false;
            }
        }

        // Graceful standalone offline fallback when lso_backend terminal is closed
        if (totalFunds < price) {
            denyReasonOut = "Insufficient funds";
            return false;
        }
        return true;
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
