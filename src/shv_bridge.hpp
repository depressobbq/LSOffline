#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <fstream>
#include <mutex>
#include <string>

namespace lso {

// Matches ScriptHookV SDK's padded 24-byte Vector3 ABI
#pragma pack(push, 1)
struct Vector3 {
    float x;
    DWORD _padX;
    float y;
    DWORD _padY;
    float z;
    DWORD _padZ;

    Vector3() : x(0), _padX(0), y(0), _padY(0), z(0), _padZ(0) {}
    Vector3(float x_, float y_, float z_) : x(x_), _padX(0), y(y_), _padY(0), z(z_), _padZ(0) {}
};
#pragma pack(pop)

static_assert(sizeof(Vector3) == 24, "RAGE Vector3 must be 24 bytes");

using Void = DWORD;
using Any = DWORD;
using Hash = DWORD;
using Entity = int;
using Player = int;
using Ped = int;
using Vehicle = int;
using Cam = int;
using Interior = int;
using Blip = int;
using KeyboardHandler = void (*)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);
using PresentCallback = void (*)(void* swapChain);

// Simple persistent logger writing to <GameDir>/LSO_Data/lso.log
inline std::string& GameDir() {
    static std::string dir;
    return dir;
}

inline std::string DataDir() {
    return GameDir() + "\\LSO_Data";
}

inline void EnsureDataDir() {
    CreateDirectoryA(DataDir().c_str(), nullptr);
}

inline void Log(const char* fmt, ...) {
    static std::mutex mtx;
    std::lock_guard<std::mutex> lock(mtx);
    EnsureDataDir();
    std::string path = DataDir() + "\\lso.log";
    FILE* f = std::fopen(path.c_str(), "a");
    if (!f) return;

    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] ",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(f, fmt, args);
    va_end(args);
    std::fprintf(f, "\n");
    std::fclose(f);
}

// Dynamic bridge to ScriptHookV.dll using verified MSVC-mangled exports
class ShvBridge {
public:
    using FnScriptRegister = void (*)(HMODULE, void (*)());
    using FnScriptUnregister = void (*)(HMODULE);
    using FnScriptWait = void (*)(DWORD);
    using FnNativeInit = void (*)(UINT64);
    using FnNativePush64 = void (*)(UINT64);
    using FnNativeCall = PUINT64 (*)();
    using FnKeyboardReg = void (*)(KeyboardHandler);
    using FnKeyboardUnreg = void (*)(KeyboardHandler);
    using FnPresentReg = void (*)(PresentCallback);
    using FnPresentUnreg = void (*)(PresentCallback);
    using FnGetGlobalPtr = PUINT64 (*)(int);
    using FnGetGameVersion = int (*)();
    using FnWorldGetAll = int (*)(int*, int);

    FnScriptRegister scriptRegister = nullptr;
    FnScriptUnregister scriptUnregister = nullptr;
    FnScriptWait scriptWait = nullptr;
    FnNativeInit nativeInit = nullptr;
    FnNativePush64 nativePush64 = nullptr;
    FnNativeCall nativeCall = nullptr;
    FnKeyboardReg keyboardHandlerRegister = nullptr;
    FnKeyboardUnreg keyboardHandlerUnregister = nullptr;
    FnPresentReg presentCallbackRegister = nullptr;
    FnPresentUnreg presentCallbackUnregister = nullptr;
    FnGetGlobalPtr getGlobalPtr = nullptr;
    FnGetGameVersion getGameVersion = nullptr;
    FnWorldGetAll worldGetAllPeds = nullptr;
    FnWorldGetAll worldGetAllVehicles = nullptr;

    static ShvBridge& Instance() {
        static ShvBridge inst;
        return inst;
    }

    bool Init() {
        HMODULE shv = GetModuleHandleA("ScriptHookV.dll");
        if (!shv) {
            shv = LoadLibraryA("ScriptHookV.dll");
        }
        if (!shv) {
            Log("ERROR: Failed to locate ScriptHookV.dll");
            return false;
        }

        auto load = [shv](const char* name) -> void* {
            FARPROC p = GetProcAddress(shv, name);
            if (!p) Log("ERROR: Missing ScriptHookV export: %s", name);
            return reinterpret_cast<void*>(p);
        };

        scriptRegister = reinterpret_cast<FnScriptRegister>(load("?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z"));
        scriptUnregister = reinterpret_cast<FnScriptUnregister>(load("?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z"));
        scriptWait = reinterpret_cast<FnScriptWait>(load("?scriptWait@@YAXK@Z"));
        nativeInit = reinterpret_cast<FnNativeInit>(load("?nativeInit@@YAX_K@Z"));
        nativePush64 = reinterpret_cast<FnNativePush64>(load("?nativePush64@@YAX_K@Z"));
        nativeCall = reinterpret_cast<FnNativeCall>(load("?nativeCall@@YAPEA_KXZ"));
        keyboardHandlerRegister = reinterpret_cast<FnKeyboardReg>(load("?keyboardHandlerRegister@@YAXP6AXKGEHHHH@Z@Z"));
        keyboardHandlerUnregister = reinterpret_cast<FnKeyboardUnreg>(load("?keyboardHandlerUnregister@@YAXP6AXKGEHHHH@Z@Z"));
        presentCallbackRegister = reinterpret_cast<FnPresentReg>(load("?presentCallbackRegister@@YAXP6AXPEAX@Z@Z"));
        presentCallbackUnregister = reinterpret_cast<FnPresentUnreg>(load("?presentCallbackUnregister@@YAXP6AXPEAX@Z@Z"));
        getGlobalPtr = reinterpret_cast<FnGetGlobalPtr>(load("?getGlobalPtr@@YAPEA_KH@Z"));
        getGameVersion = reinterpret_cast<FnGetGameVersion>(load("?getGameVersion@@YA?AW4eGameVersion@@XZ"));
        worldGetAllPeds = reinterpret_cast<FnWorldGetAll>(load("?worldGetAllPeds@@YAHPEAHH@Z"));
        worldGetAllVehicles = reinterpret_cast<FnWorldGetAll>(load("?worldGetAllVehicles@@YAHPEAHH@Z"));

        bool ok = scriptRegister && scriptUnregister && scriptWait &&
                  nativeInit && nativePush64 && nativeCall &&
                  keyboardHandlerRegister && keyboardHandlerUnregister;
        if (ok) {
            Log("ScriptHookV bridge initialized (gameVersion=%d)", getGameVersion ? getGameVersion() : -1);
        }
        return ok;
    }
};

inline void Wait(DWORD ms) {
    ShvBridge::Instance().scriptWait(ms);
}

// Tracks intentional blocking transitions (interior loads, cutscenes, respawn, phone GXT load)
// so PauseRuntime::OnPresent never mistakes a loading wait for the Pause Menu!
inline std::atomic<int>& BlockingWorkDepth() {
    static std::atomic<int> depth{0};
    return depth;
}

struct ScopedBlockingWork {
    ScopedBlockingWork() { BlockingWorkDepth().fetch_add(1, std::memory_order_acq_rel); }
    ~ScopedBlockingWork() {
        int prev = BlockingWorkDepth().fetch_sub(1, std::memory_order_acq_rel);
        if (prev <= 0) BlockingWorkDepth().store(0, std::memory_order_release);
    }
    ScopedBlockingWork(const ScopedBlockingWork&) = delete;
    ScopedBlockingWork& operator=(const ScopedBlockingWork&) = delete;
};

template <typename T>
inline void NativePush(T val) {
    UINT64 slot = 0;
    static_assert(sizeof(T) <= sizeof(UINT64), "Native arg > 8 bytes");
    std::memcpy(&slot, &val, sizeof(T));
    ShvBridge::Instance().nativePush64(slot);
}

inline void PushArgs() {}

template <typename First, typename... Rest>
inline void PushArgs(First&& first, Rest&&... rest) {
    NativePush(first);
    PushArgs(std::forward<Rest>(rest)...);
}

template <typename R, typename... Args>
inline R Invoke(UINT64 hash, Args... args) {
    auto& shv = ShvBridge::Instance();
    shv.nativeInit(hash);
    PushArgs(args...);
    PUINT64 res = shv.nativeCall();
    if constexpr (std::is_void_v<R>) {
        return;
    } else {
        R out{};
        if (res) {
            std::memcpy(static_cast<void*>(&out), res, sizeof(R));
        }
        return out;
    }
}

// Jenkins one-at-a-time hash (exact GTA V JOAAT)
inline Hash Joaat(const char* str) {
    uint32_t hash = 0;
    if (!str) return 0;
    for (size_t i = 0; str[i] != '\0'; ++i) {
        char c = str[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        hash += static_cast<uint8_t>(c);
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }
    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);
    return hash;
}

} // namespace lso
