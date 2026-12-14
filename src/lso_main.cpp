#include "character_creator.hpp"
#include "contacts.hpp"
#include "contracts.hpp"
#include "freemode_events.hpp"
#include "heists.hpp"
#include "ifruit_phone.hpp"
#include "menu.hpp"
#include "mission_passed.hpp"
#include "mp_traffic.hpp"
#include "natives.hpp"
#include "pause_hook.hpp"
#include "profile.hpp"
#include "session_host.hpp"
#include "shv_bridge.hpp"
#include "sp_activities.hpp"
#include "web_browser.hpp"
#include "world_shops.hpp"
#include "world_state.hpp"

void LsoScriptMain() {
    lso::Log("LsoScriptMain fiber started.");

    lso::Wait(2500);

    lso::SessionHost host;
    lso::WorldState world;
    lso::ContractManager contracts;
    lso::SpActivityManager spActivities;
    lso::HeistManager heists;
    lso::FreemodeEvents events;
    lso::MpWorldVehicles mpTraffic;
    lso::NativeIFruitPhone ifruitPhone;
    lso::NativePauseMenuHook pauseHook;
    lso::InteractionMenu menu;
    lso::InGameWebBrowser webBrowser;
    lso::WorldShops worldShops;
    lso::PoliceLineupCreator charCreator;

    host.Initialize();
    lso::ScriptLoader::OnPluginAttach();
    lso::natives::Notify("~b~Los Santos Offline~s~ Ready\n~y~F6~s~ / Hold View: Menu  |  ~y~F7~s~ (or Start -> ~y~Y~s~): Enter/Exit");

    while (true) {
        lso::PauseRuntime::Instance().Heartbeat();
        world.AutoSkipPrologueIfRunning();
        if (charCreator.active) {
            charCreator.Tick(host, world);
            lso::Wait(0);
            continue;
        }
        if (world.active && !host.profile.characterCreated) {
            charCreator.EnterCreator(host, world);
            lso::Wait(0);
            continue;
        }
        if (menu.openCharCreatorRequested) {
            menu.openCharCreatorRequested = false;
            if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
            charCreator.EnterCreator(host, world);
            lso::Wait(0);
            continue;
        }

        pauseHook.Tick(host, world, contracts, events);
        host.Tick(world.active);
        world.Tick(host, menu.open || webBrowser.open);

        int wheelAction = world.TickCharacterWheel(host, menu.open || webBrowser.open);
        if (wheelAction == 1 && !world.active) {
            world.EnterPseudoOnline(host);
        } else if (wheelAction == -1 && world.active) {
            contracts.Cleanup();
            events.Cleanup();
            world.ExitPseudoOnline();
        }

        if (world.runners.openCharCreatorRequested) {
            world.runners.openCharCreatorRequested = false;
            if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
            charCreator.EnterCreator(host, world);
            lso::Wait(0);
            continue;
        }
        if (world.runners.openHeistMenuRequested) {
            world.runners.openHeistMenuRequested = false;
            menu.open = true;
            menu.page = lso::MenuPage::Heists;
            menu.selected = 0;
        }
        if (world.runners.enterGarageRequested) {
            world.runners.enterGarageRequested = false;
            if (const auto* gDef = lso::FindPropertyDef("garage_eclipse")) {
                world.EnterPropertyInterior(*gDef, true, &host.profile);
            }
        }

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
        worldShops.Tick(host, world, menu.open || webBrowser.open);
        ifruitPhone.Tick(host, world, contracts, menu.open || webBrowser.open || worldShops.open);
        contracts.Tick(host, world.active, inInterior);
        spActivities.Tick(host, world.active, inInterior, menu.open || webBrowser.open);
        heists.Tick(host, world.active);
        lso::MissionPassedOverlay::Instance().Tick();

        if (!contracts.justTriggeredRaidBizId.empty()) {
            contracts.justTriggeredRaidBizId.clear();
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

        // Pause ambient DLC traffic while a mission, story activity, or heist is active so 100% of streaming pool serves mission assets!
        mpTraffic.Tick(world.active && lso::OfflineSettings::Instance().enableDlcTraffic && !contracts.IsActive() && !spActivities.IsActive() && !heists.IsActive(), inInterior);
        events.Tick(host, world.active, inInterior);
        if (!webBrowser.open) {
            menu.Tick(host, world, contracts, events, spActivities, heists);
        }
        lso::Wait(0);
    }
}
