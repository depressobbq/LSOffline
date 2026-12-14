#pragma once

#include "contracts.hpp"
#include "freemode_events.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <atomic>
#include <cstring>
#include <string>
#include <vector>

namespace lso {

// Minimal XInput ABI (loaded dynamically from xinput1_4.dll / xinput1_3.dll - zero link deps)
struct LsoXInputGamepad {
    WORD wButtons;
    BYTE bLeftTrigger;
    BYTE bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};
struct LsoXInputState {
    DWORD dwPacketNumber;
    LsoXInputGamepad Gamepad;
};
using FnXInputGetState = DWORD(WINAPI*)(DWORD dwUserIndex, LsoXInputState* pState);

// Runs even while GTA V's Story Mode Pause Menu freezes ScriptHookV script fibers!
// Uses DX11 presentCallbackRegister + XInput + keyboardHandlerRegister so pressing
// F7 / F6 (keyboard) or Y (controller) inside the Start / Pause Menu ALWAYS closes
// Pause (from any sub-tab) and launches / exits Los Santos Offline immediately.
class PauseRuntime {
public:
    std::atomic<bool> scriptStarted{false};
    std::atomic<uint64_t> lastScriptTickMs{0};
    std::atomic<bool> toggleOfflineRequested{false};
    std::atomic<uint64_t> lastTriggerMs{0};
    std::atomic<uint64_t> lastCloseAttemptMs{0};
    std::atomic<int> closeAttempts{0};
    std::atomic<bool> wasPausedLogged{false};

    FnXInputGetState xinputGetState = nullptr;
    bool xinputLoaded = false;
    bool prevPadY = false;

    static PauseRuntime& Instance() {
        static PauseRuntime inst;
        return inst;
    }

    void Heartbeat() {
        scriptStarted.store(true, std::memory_order_relaxed);
        lastScriptTickMs.store(GetTickCount64(), std::memory_order_relaxed);
        closeAttempts.store(0, std::memory_order_relaxed);
        if (wasPausedLogged.exchange(false, std::memory_order_relaxed)) {
            Log("Script fiber resumed after Pause Menu.");
        }
    }

    bool IsScriptPaused() const {
        if (!scriptStarted.load(std::memory_order_relaxed)) return false;
        if (BlockingWorkDepth().load(std::memory_order_acquire) > 0) return false;
        uint64_t now = GetTickCount64();
        uint64_t last = lastScriptTickMs.load(std::memory_order_relaxed);
        return (now > last) && ((now - last) > 650);
    }

    static void SendClosePauseKey(bool usePKey) {
        if (usePKey) {
            // 'P' directly exits the GTA V Pause Menu from ANY sub-tab (Online, Map, Settings, etc.)
            keybd_event('P', 0x19, 0, 0);
            keybd_event('P', 0x19, KEYEVENTF_KEYUP, 0);
        } else {
            keybd_event(VK_ESCAPE, 0x01, 0, 0);
            keybd_event(VK_ESCAPE, 0x01, KEYEVENTF_KEYUP, 0);
        }
    }

    void RequestToggleFromPause(const char* source) {
        uint64_t now = GetTickCount64();
        uint64_t prev = lastTriggerMs.load(std::memory_order_relaxed);
        if (now - prev < 1200) return;
        lastTriggerMs.store(now, std::memory_order_relaxed);
        lastCloseAttemptMs.store(now, std::memory_order_relaxed);
        closeAttempts.store(1, std::memory_order_relaxed);

        toggleOfflineRequested.store(true, std::memory_order_release);
        Log("PauseRuntime: Los Santos Offline toggle triggered via %s while paused!", source);

        // Close Pause Menu immediately from any tab so LsoScriptMain wakes up right away
        SendClosePauseKey(true);
    }

    void EnsureXInput() {
        if (xinputLoaded) return;
        xinputLoaded = true;
        static const char* kDlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
        for (const char* name : kDlls) {
            HMODULE mod = LoadLibraryA(name);
            if (mod) {
                void* sym = reinterpret_cast<void*>(GetProcAddress(mod, "XInputGetState"));
                xinputGetState = reinterpret_cast<FnXInputGetState>(sym);
                if (xinputGetState) {
                    Log("PauseRuntime: loaded XInput from %s", name);
                    return;
                }
            }
        }
    }

    static void OnPresent(void* /*swapChain*/) {
        auto& rt = Instance();
        if (!rt.IsScriptPaused()) {
            rt.prevPadY = false;
            return;
        }

        if (!rt.wasPausedLogged.exchange(true, std::memory_order_relaxed)) {
            Log("PauseRuntime: Start/Pause Menu active (F7 / F6 / Gamepad Y live for Los Santos Offline).");
        }

        // If user triggered toggle from a deep sub-tab and Pause is still open, send ESC retries cleanly
        if (rt.toggleOfflineRequested.load(std::memory_order_acquire)) {
            uint64_t now = GetTickCount64();
            int tries = rt.closeAttempts.load(std::memory_order_relaxed);
            if (tries > 0 && tries < 5 && (now - rt.lastCloseAttemptMs.load(std::memory_order_relaxed)) >= 220) {
                rt.lastCloseAttemptMs.store(now, std::memory_order_relaxed);
                rt.closeAttempts.store(tries + 1, std::memory_order_relaxed);
                SendClosePauseKey(false);
            }
            return;
        }

        rt.EnsureXInput();
        if (rt.xinputGetState) {
            bool yDown = false;
            for (DWORD i = 0; i < 4; ++i) {
                LsoXInputState st{};
                if (rt.xinputGetState(i, &st) == 0) {
                    if ((st.Gamepad.wButtons & 0x8000) != 0) { // XINPUT_GAMEPAD_Y
                        yDown = true;
                        break;
                    }
                }
            }
            if (yDown && !rt.prevPadY) {
                rt.RequestToggleFromPause("Gamepad Y");
            }
            rt.prevPadY = yDown;
        }
    }
};

// In-memory GXT patcher — safely rewrites live GXT labels strictly within their original byte length
// so Rockstar's Start/Pause Menu natively displays "LS OFF" / "Los Santos Offline" even while paused!
class GxtPatcher {
public:
    static bool PatchLabelInPlace(const char* labelKey, const char* newText) {
        if (!natives::DOES_TEXT_LABEL_EXIST(labelKey)) return false;
        char* ptr = natives::GET_LABEL_TEXT(labelKey);
        if (!ptr || ptr[0] == '\0') return false;

        size_t origLen = std::strlen(ptr);
        size_t newLen = std::strlen(newText);
        if (newLen > origLen) {
            Log("GXT skip %s: '%s' (%zu) < '%s' (%zu)", labelKey, ptr, origLen, newText, newLen);
            return false;
        }

        std::string before(ptr, origLen);
        DWORD oldProt = 0;
        bool protChanged = (VirtualProtect(ptr, origLen + 1, PAGE_READWRITE, &oldProt) != FALSE);
        std::memcpy(ptr, newText, newLen);
        ptr[newLen] = '\0';
        if (protChanged) {
            DWORD dummy = 0;
            VirtualProtect(ptr, origLen + 1, oldProt, &dummy);
        }
        Log("GXT patched %s: '%s' -> '%s'", labelKey, before.c_str(), newText);
        return true;
    }

    static void ApplyStartupPatches() {
        PatchLabelInPlace("PM_PANE_ONL", "LS OFF");
        PatchLabelInPlace("PM_TIT_ONL", "LS OFF");
        PatchLabelInPlace("FE_THDR_GTAO", "Los Santos Offline");
        PatchLabelInPlace("PM_ONLINE_TAB", "LS OFF");
    }
};

// Native Start / Pause Menu Hook (handles both PauseRuntime wakeups AND unpaused-fiber Pause ticks)
class NativePauseMenuHook {
public:
    bool gxtPatched = false;

    void Tick(SessionHost& host, WorldState& world, ContractManager& contracts, FreemodeEvents& events) {
        if (!gxtPatched) {
            gxtPatched = true;
            GxtPatcher::ApplyStartupPatches();
        }

        // Consume Start/Pause Menu F7 / F6 / Gamepad Y trigger captured by PauseRuntime
        if (PauseRuntime::Instance().toggleOfflineRequested.exchange(false, std::memory_order_acq_rel)) {
            if (natives::IS_PAUSE_MENU_ACTIVE()) {
                natives::SET_FRONTEND_ACTIVE(FALSE);
                Wait(120);
            }
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            if (world.active) {
                contracts.Cleanup();
                events.Cleanup();
                world.ExitPseudoOnline();
            } else {
                world.EnterPseudoOnline(host);
            }
            return;
        }

        // Also handle the case where ScriptHookV DOES tick while Pause Menu is open
        if (!natives::IS_PAUSE_MENU_ACTIVE()) return;

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION_ON_FRONTEND_HEADER("SET_MENU_HEADER_TEXT_BY_INDEX")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(5);
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING("LS OFFLINE");
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(1);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        if (world.active) {
            std::string rankStr = "RANK " + std::to_string(host.profile.rank) + " · LOS SANTOS OFFLINE";
            std::string cashStr = "BANK $" + std::to_string(host.profile.bank) + "  |  CASH $" + std::to_string(host.profile.cash);
            if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION_ON_FRONTEND_HEADER("SET_HEADING_DETAILS")) {
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(host.profile.displayName.c_str());
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(rankStr.c_str());
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(cashStr.c_str());
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(0);
                natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
            }
        }

        bool trigger = (natives::IS_CONTROL_JUST_PRESSED(2, 204) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 204) != FALSE);
        if (trigger) {
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::SET_FRONTEND_ACTIVE(FALSE);
            Wait(150);
            if (world.active) {
                contracts.Cleanup();
                events.Cleanup();
                world.ExitPseudoOnline();
            } else {
                world.EnterPseudoOnline(host);
            }
        }
    }
};

} // namespace lso
