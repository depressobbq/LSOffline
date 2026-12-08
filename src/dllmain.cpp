#include "shv_bridge.hpp"
#include "menu.hpp"
#include <string>

void LsoScriptMain();

BOOL APIENTRY DllMain(HMODULE hInstance, DWORD reason, LPVOID /*lpReserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hInstance);

        char modulePath[MAX_PATH] = {};
        if (GetModuleFileNameA(hInstance, modulePath, MAX_PATH) > 0) {
            std::string full(modulePath);
            auto slash = full.find_last_of("\\/");
            lso::GameDir() = (slash != std::string::npos) ? full.substr(0, slash) : ".";
        } else {
            lso::GameDir() = ".";
        }

        lso::Log("=== Los Santos Offline (LSO.asi) attaching ===");
        lso::Log("GameDir: %s", lso::GameDir().c_str());

        if (!lso::ShvBridge::Instance().Init()) {
            lso::Log("FATAL: Could not initialize ScriptHookV bridge.");
            return TRUE;
        }

        lso::ShvBridge::Instance().scriptRegister(hInstance, LsoScriptMain);
        lso::ShvBridge::Instance().keyboardHandlerRegister(lso::InputState::OnKeyboard);
        if (lso::ShvBridge::Instance().presentCallbackRegister) {
            lso::ShvBridge::Instance().presentCallbackRegister(lso::PauseRuntime::OnPresent);
        }
        lso::Log("Registered LsoScriptMain, keyboard handler, and DX11 present callback.");
    } else if (reason == DLL_PROCESS_DETACH) {
        auto& shv = lso::ShvBridge::Instance();
        if (shv.presentCallbackUnregister) {
            shv.presentCallbackUnregister(lso::PauseRuntime::OnPresent);
        }
        if (shv.keyboardHandlerUnregister) {
            shv.keyboardHandlerUnregister(lso::InputState::OnKeyboard);
        }
        if (shv.scriptUnregister) {
            shv.scriptUnregister(hInstance);
        }
        lso::Log("=== Los Santos Offline detached ===");
    }
    return TRUE;
}
