#include "contacts.hpp"
#include "contracts.hpp"
#include "freemode_events.hpp"
#include "ifruit_phone.hpp"
#include "menu.hpp"
#include "mp_traffic.hpp"
#include "natives.hpp"
#include "pause_hook.hpp"
#include "profile.hpp"
#include "session_host.hpp"
#include "shv_bridge.hpp"
#include "web_browser.hpp"
#include "world_state.hpp"

void LsoScriptMain() {
    lso::Log("LsoScriptMain fiber started.");

    lso::Wait(2500);

    lso::SessionHost host;
    lso::WorldState world;
    lso::ContractManager contracts;
    lso::FreemodeEvents events;
    lso::MpWorldVehicles mpTraffic;
    lso::NativeIFruitPhone ifruitPhone;
    lso::NativePauseMenuHook pauseHook;
    lso::InteractionMenu menu;
    lso::InGameWebBrowser webBrowser;

    host.Initialize();
    lso::ScriptLoader::OnPluginAttach();
    lso::natives::Notify("~b~Los Santos Offline~s~ Ready\n~y~F6~s~ / Hold View: Menu  |  ~y~F7~s~ (or Start -> ~y~Y~s~): Enter/Exit");

    while (true) {
        lso::PauseRuntime::Instance().Heartbeat();
        pauseHook.Tick(host, world, contracts, events);
        host.Tick(world.active);
        world.Tick(host, menu.open || webBrowser.open);

        if (!world.startBusinessSetupPropId.empty()) {
            std::string bizId = world.startBusinessSetupPropId;
            world.startBusinessSetupPropId.clear();
            if (!world.currentInteriorPropId.empty()) {
                world.ExitPropertyInterior();
            }
            if (contracts.StartBusinessSetup(host, bizId)) {
                ifruitPhone.QueueSetupBriefingCall(bizId);
            }
        }

        if (menu.openWebBrowserRequested) {
            menu.openWebBrowserRequested = false;
            webBrowser.Open(0);
        }

        bool inInterior = !world.currentInteriorPropId.empty();
        webBrowser.Tick(host, world, menu.open);
        ifruitPhone.Tick(host, world, contracts, menu.open || webBrowser.open);
        contracts.Tick(host, world.active, inInterior);

        if (!contracts.justTriggeredRaidBizId.empty()) {
            std::string raidBiz = contracts.justTriggeredRaidBizId;
            contracts.justTriggeredRaidBizId.clear();
            ifruitPhone.QueueSetupBriefingCall(raidBiz);
        }

        if (!contracts.justCompletedSetupBizId.empty()) {
            std::string doneBiz = contracts.justCompletedSetupBizId;
            contracts.justCompletedSetupBizId.clear();
            world.RefreshPropertyBlips(host.profile);
            if (lso::OfflineSettings::Instance().enableCutscenes) {
                if (const char* openCut = lso::CutsceneRunner::SetupCompleteCutsceneForBusiness(doneBiz)) {
                    // Load & stage the interior MLO FIRST so CLUB_OPEN has the full lit club floor + dancers ready!
                    if (const auto* def = lso::FindPropertyDef(doneBiz)) {
                        world.EnterPropertyInterior(*def, true, nullptr);
                    }
                    lso::CutsceneRunner::Play(openCut, host.profile, true);
                    if (const auto* def = lso::FindPropertyDef(doneBiz)) {
                        lso::natives::SET_ENTITY_COORDS(lso::natives::PLAYER_PED_ID(),
                                                        def->interiorSpawnPos.x, def->interiorSpawnPos.y, def->interiorSpawnPos.z,
                                                        FALSE, FALSE, FALSE, TRUE);
                        lso::natives::SET_ENTITY_HEADING(lso::natives::PLAYER_PED_ID(), def->interiorHeading);
                    }
                }
            }
            ifruitPhone.QueueSetupCompleteCall(doneBiz);
        }

        // Pause ambient DLC traffic while a mission is active so 100% of streaming pool serves mission vehicles & guards!
        mpTraffic.Tick(world.active && lso::OfflineSettings::Instance().enableDlcTraffic && !contracts.IsActive(), inInterior);
        events.Tick(host, world.active, inInterior);
        if (!webBrowser.open) {
            menu.Tick(host, world, contracts, events);
        }
        lso::Wait(0);
    }
}
