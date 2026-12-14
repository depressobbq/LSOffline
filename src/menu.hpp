#pragma once

#include "contracts.hpp"
#include "freemode_events.hpp"
#include "heists.hpp"
#include "natives.hpp"
#include "pause_hook.hpp"
#include "session_host.hpp"
#include "settings.hpp"
#include "sp_activities.hpp"
#include "world_state.hpp"
#include <atomic>
#include <cstdio>
#include <functional>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace lso {

class InputState {
public:
    static InputState& Instance() {
        static InputState inst;
        return inst;
    }

    std::atomic<bool> menuOpen{false};
    std::atomic<bool> browserOpen{false};
    std::atomic<bool> keyMenuToggle{false};    // F6 (conflict-free; leaves 'M' and 'F9' untouched!)
    std::atomic<bool> keyQuickOffline{false};  // F7 (instant Enter/Exit Los Santos Offline)
    std::atomic<bool> keyTabPrev{false};       // Q / PageUp in Eyefind browser
    std::atomic<bool> keyTabNext{false};       // E / PageDown / Tab in Eyefind browser
    std::atomic<bool> keyUp{false};
    std::atomic<bool> keyDown{false};
    std::atomic<bool> keyLeft{false};
    std::atomic<bool> keyRight{false};
    std::atomic<bool> keyEnter{false};
    std::atomic<bool> keyBack{false};

    void ClearNavKeys() {
        keyUp.store(false);
        keyDown.store(false);
        keyLeft.store(false);
        keyRight.store(false);
        keyEnter.store(false);
        keyBack.store(false);
        keyTabPrev.store(false);
        keyTabNext.store(false);
    }

    static void OnKeyboard(DWORD key, WORD /*repeats*/, BYTE /*scanCode*/, BOOL /*isExtended*/,
                           BOOL /*isWithAlt*/, BOOL wasDownBefore, BOOL isUpNow) {
        if (isUpNow || wasDownBefore) return;
        auto& s = Instance();

        // Inside Start/Pause Menu (script fiber paused): F7 or F6 closes Pause & launches/exits Los Santos Offline!
        if ((key == VK_F7 || key == VK_F6) && PauseRuntime::Instance().IsScriptPaused()) {
            PauseRuntime::Instance().RequestToggleFromPause(key == VK_F7 ? "Keyboard F7" : "Keyboard F6");
            return;
        }

        // Conflict-free keys (leaves Story Mode 'M' menu and user's 'F9' Push-To-Talk completely untouched!):
        //   F6 = Toggle Los Santos Offline Menu
        //   F7 = Instant Enter / Exit Los Santos Offline
        if (key == VK_F6) { s.keyMenuToggle.store(true); return; }
        if (key == VK_F7) { s.keyQuickOffline.store(true); return; }

        if (!s.menuOpen.load() && !s.browserOpen.load()) return;

        if (s.browserOpen.load()) {
            if (key == 'Q' || key == VK_PRIOR) { s.keyTabPrev.store(true); return; }
            if (key == 'E' || key == VK_NEXT || key == VK_TAB) { s.keyTabNext.store(true); return; }
        }

        switch (key) {
            case VK_UP:
            case 'W':
            case VK_NUMPAD8: s.keyUp.store(true); break;
            case VK_DOWN:
            case 'S':
            case VK_NUMPAD2: s.keyDown.store(true); break;
            case VK_LEFT:
            case 'A':
            case VK_NUMPAD4: s.keyLeft.store(true); break;
            case VK_RIGHT:
            case 'D':
            case VK_NUMPAD6: s.keyRight.store(true); break;
            case VK_RETURN:
            case VK_NUMPAD5: s.keyEnter.store(true); break;
            case VK_BACK:
            case VK_ESCAPE:
            case VK_NUMPAD0: s.keyBack.store(true); break;
            default: break;
        }
    }

    bool Consume(std::atomic<bool>& flag) {
        return flag.exchange(false);
    }
};

struct MenuItem {
    std::string label;
    std::string rightText;
    std::function<void()> onActivate;
    std::function<void(int)> onStep;
};

enum class MenuPage {
    Main,
    BossRegister,
    CeoMenu,
    McMenu,
    Character,
    Properties,
    Businesses,
    Garage,
    Dealership,
    Contracts,
    StoryActivities,
    Heists,
    HeistDetail,
    Preferences,
    DirectorTools,
    DirectorVehicles
};

class InteractionMenu {
public:
    bool open = false;
    bool showHud = true;
    bool openWebBrowserRequested = false;
    bool openCharCreatorRequested = false;
    std::string selectedHeistId;
    MenuPage page = MenuPage::Main;
    int selected = 0;

    // Native Gamepad hold-to-open & D-Pad repeat timers
    DWORD viewHoldStartMs = 0;
    bool viewHoldConsumed = false;
    DWORD lastPadRepeatMs = 0;

    static std::string FormatMoney(int64_t val) {
        bool neg = val < 0;
        if (neg) val = -val;
        std::string s = std::to_string(val);
        int insertPos = static_cast<int>(s.length()) - 3;
        while (insertPos > 0) {
            s.insert(insertPos, ",");
            insertPos -= 3;
        }
        return (neg ? "-$" : "$") + s;
    }

    static void DrawText2D(const std::string& text, float x, float y, float scale,
                           int r, int g, int b, int a, int font = 0,
                           bool center = false, bool rightJustify = false,
                           float wrapEnd = 0.99f, bool shadow = true) {
        natives::SET_TEXT_FONT(font);
        natives::SET_TEXT_SCALE(scale, scale);
        natives::SET_TEXT_COLOUR(r, g, b, a);
        natives::SET_TEXT_CENTRE(center ? TRUE : FALSE);
        natives::SET_TEXT_RIGHT_JUSTIFY(rightJustify ? TRUE : FALSE);
        natives::SET_TEXT_WRAP(0.0f, rightJustify ? wrapEnd : 1.0f);
        if (shadow) {
            natives::SET_TEXT_DROP_SHADOW();
            natives::SET_TEXT_OUTLINE();
        }
        natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text.c_str());
        natives::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
    }

    void SetOpen(bool state) {
        open = state;
        auto& inp = InputState::Instance();
        inp.menuOpen.store(state);
        inp.ClearNavKeys();
    }

    void OpenPage(MenuPage targetPage) {
        page = targetPage;
        selected = 0;
        SetOpen(true);
        natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
    }

    void DrawOnlineHud(const SessionHost& host, const WorldState& world,
                       const ContractManager& contracts, const FreemodeEvents& events,
                       const SpActivityManager& spActivities, const HeistManager& heists) {
        if (!world.active || !showHud || natives::IS_PAUSE_MENU_ACTIVE()) return;

        natives::DRAW_RECT(0.905f, 0.068f, 0.175f, 0.095f, 10, 12, 18, 175);
        natives::DRAW_RECT(0.905f, 0.022f, 0.175f, 0.004f, 45, 165, 255, 235);

        std::string rankLine = "RANK " + std::to_string(host.profile.rank) +
                               "  (" + std::to_string(host.profile.rp) + " RP)";
        DrawText2D(rankLine, 0.985f, 0.028f, 0.30f, 95, 195, 255, 255, 4, false, true, 0.985f);
        DrawText2D("BANK  " + FormatMoney(host.profile.bank), 0.985f, 0.055f, 0.33f, 110, 235, 130, 255, 7, false, true, 0.985f);
        DrawText2D("CASH  " + FormatMoney(host.profile.cash), 0.985f, 0.082f, 0.31f, 235, 235, 235, 240, 7, false, true, 0.985f);

        if (host.profile.IsBoss()) {
            bool isCeo = host.profile.IsCeo();
            natives::DRAW_RECT(0.905f, 0.130f, 0.175f, 0.025f, isCeo ? 18 : 55, isCeo ? 48 : 22, isCeo ? 82 : 78, 200);
            std::string badge = isCeo ? ("CEO · " + host.profile.ceoName) : ("MC · " + host.profile.mcName);
            DrawText2D(badge, 0.985f, 0.119f, 0.25f, isCeo ? 110 : 215, isCeo ? 215 : 145, 255, 255, 4, false, true, 0.985f);
        }

        if (heists.IsActive()) {
            natives::DRAW_RECT(0.50f, 0.945f, 0.42f, 0.042f, 14, 18, 26, 205);
            DrawText2D(heists.activeTitle, 0.50f, 0.932f, 0.33f, 110, 245, 145, 255, 4, true, false);
        } else if (contracts.IsActive()) {
            natives::DRAW_RECT(0.50f, 0.945f, 0.38f, 0.042f, 12, 14, 20, 195);
            DrawText2D(contracts.activeTitle, 0.50f, 0.932f, 0.33f, 255, 215, 80, 255, 4, true, false);
        } else if (spActivities.IsActive()) {
            natives::DRAW_RECT(0.50f, 0.945f, 0.40f, 0.042f, 14, 16, 22, 200);
            DrawText2D(spActivities.activeName, 0.50f, 0.932f, 0.33f, 255, 190, 70, 255, 4, true, false);
        } else if (events.activeEvent != AmbientEventType::None) {
            natives::DRAW_RECT(0.50f, 0.945f, 0.38f, 0.040f, 12, 14, 20, 175);
            DrawText2D(events.eventTitle, 0.50f, 0.933f, 0.31f, 120, 225, 255, 255, 4, true, false);
        }
    }

    std::vector<MenuItem> BuildItems(SessionHost& host, WorldState& world,
                                     ContractManager& contracts, FreemodeEvents& events,
                                     SpActivityManager& spActivities, HeistManager& heists) {
        std::vector<MenuItem> items;

        if (page == MenuPage::Main) {
            if (!world.active) {
                items.push_back({"Play Los Santos Offline", "", [&]() {
                    SetOpen(false);
                    world.EnterPseudoOnline(host);
                }, nullptr});
            } else if (!world.currentInteriorPropId.empty()) {
                items.push_back({"Exit to Street", "", [&]() {
                    SetOpen(false);
                    world.ExitPropertyInterior();
                }, nullptr});
            }

            if (world.active) {
                if (host.profile.IsCeo()) {
                    items.push_back({"SecuroServ CEO", host.profile.ceoName + " >", [&]() { page = MenuPage::CeoMenu; selected = 0; }, nullptr});
                } else if (host.profile.IsMcPresident()) {
                    items.push_back({"Motorcycle Club President", host.profile.mcName + " >", [&]() { page = MenuPage::McMenu; selected = 0; }, nullptr});
                } else {
                    items.push_back({"Register as a Boss", "CEO / MC >", [&]() { page = MenuPage::BossRegister; selected = 0; }, nullptr});
                }
            }
            items.push_back({"Style & Appearance", ">", [&]() { page = MenuPage::Character; selected = 0; }, nullptr});
            if (world.active) {
                items.push_back({"Eyefind Web Browser", "Buy Cars & Properties", [&]() {
                    SetOpen(false);
                    openWebBrowserRequested = true;
                }, nullptr});
            }
            items.push_back({"Properties", ">", [&]() { page = MenuPage::Properties; selected = 0; }, nullptr});
            items.push_back({"Businesses", ">", [&]() { page = MenuPage::Businesses; selected = 0; }, nullptr});
            items.push_back({"Vehicles", ">", [&]() { page = MenuPage::Garage; selected = 0; }, nullptr});
            items.push_back({"Auto Dealership", ">", [&]() { page = MenuPage::Dealership; selected = 0; }, nullptr});
            items.push_back({"Jobs & Freemode", ">", [&]() { page = MenuPage::Contracts; selected = 0; }, nullptr});
            items.push_back({"Story Activities", ">", [&]() {
                spActivities.SyncFromBackend(true, host.profile.playerId);
                page = MenuPage::StoryActivities;
                selected = 0;
            }, nullptr});
            items.push_back({"Heists", ">", [&]() {
                heists.SyncFromBackend(host.profile.playerId, true);
                page = MenuPage::Heists;
                selected = 0;
            }, nullptr});
            items.push_back({"Maze Bank Deposit", FormatMoney(host.profile.cash), [&]() {
                host.DepositAllCash();
            }, nullptr});
            items.push_back({"Preferences", ">", [&]() { page = MenuPage::Preferences; selected = 0; }, nullptr});

            if (host.CheatsAllowed()) {
                items.push_back({"Director Tools", ">", [&]() { page = MenuPage::DirectorTools; selected = 0; }, nullptr});
            }

            if (world.active) {
                items.push_back({"Leave Los Santos Offline", "", [&]() {
                    SetOpen(false);
                    contracts.Cleanup();
                    events.Cleanup();
                    world.ExitPseudoOnline();
                }, nullptr});
            }
        } else if (page == MenuPage::BossRegister) {
            items.push_back({"SecuroServ: Register as CEO", "REGISTER", [&]() {
                host.profile.orgRole = "CEO";
                host.dirty = true;
                host.SaveNow();
                BackendClient::Instance().Emit("SCRIPT", "gb_boss_work", "REGISTER_CEO", "OK", host.profile.ceoName);
                natives::PLAY_SOUND_FRONTEND(-1, "RANK_UP", "HUD_AWARDS", TRUE);
                natives::Notify("~b~SecuroServ:~s~ You are now ~b~CEO~s~ of ~y~" + host.profile.ceoName + "~s~.");
                page = MenuPage::CeoMenu;
                selected = 0;
            }, nullptr});
            items.push_back({"Motorcycle Club: Start an MC", "START MC", [&]() {
                host.profile.orgRole = "MC";
                host.dirty = true;
                host.SaveNow();
                BackendClient::Instance().Emit("SCRIPT", "gb_biker_contraband_sell", "START_MC", "OK", host.profile.mcName);
                natives::PLAY_SOUND_FRONTEND(-1, "RANK_UP", "HUD_AWARDS", TRUE);
                natives::Notify("~p~Motorcycle Club:~s~ You are now ~p~MC President~s~ of ~y~" + host.profile.mcName + "~s~.");
                page = MenuPage::McMenu;
                selected = 0;
            }, nullptr});
        } else if (page == MenuPage::CeoMenu) {
            static const char* kCeoNames[] = {
                "SecuroServ Org", "An Organization", "Maze Syndicate", "Vinewood Cartel", "Los Santos Holdings"
            };
            items.push_back({"Organization Name", "< " + host.profile.ceoName + " >", nullptr, [&](int d) {
                int cur = 0;
                for (int i = 0; i < 5; ++i) if (host.profile.ceoName == kCeoNames[i]) cur = i;
                host.profile.ceoName = kCeoNames[(cur + d + 5) % 5];
                host.dirty = true;
                host.SaveNow();
            }});
            items.push_back({"VIP Work: Syndicate Stash", "$65k-$110k", [&]() {
                SetOpen(false);
                contracts.StartVipContract();
            }, nullptr});
            items.push_back({"CEO Work: Madrazo Hit", "START", [&]() {
                SetOpen(false);
                contracts.StartMadrazoHit();
            }, nullptr});
            items.push_back({"CEO Vehicle: Buzzard Attack Chopper", "$25,000", [&]() {
                if (host.SpendFunds(25000)) {
                    GarageVehicle tmp;
                    tmp.label = "Buzzard Attack Chopper";
                    tmp.modelHash = Joaat("buzzard");
                    tmp.plate = "CEOBOSS1";
                    tmp.primaryColor = 0; tmp.secondaryColor = 0;
                    SetOpen(false);
                    world.DeliverGarageVehicle(tmp, false);
                } else {
                    natives::Notify("~r~Need $25,000 to call CEO Buzzard.");
                }
            }, nullptr});
            items.push_back({"CEO Vehicle: Armored Kuruma", "$5,000", [&]() {
                if (host.SpendFunds(5000)) {
                    GarageVehicle tmp;
                    tmp.label = "Kuruma (Armored)";
                    tmp.modelHash = Joaat("kuruma2");
                    tmp.plate = "CEOBOSS2";
                    tmp.primaryColor = 0; tmp.secondaryColor = 0;
                    SetOpen(false);
                    world.DeliverGarageVehicle(tmp, false);
                } else {
                    natives::Notify("~r~Need $5,000 to call Armored Kuruma.");
                }
            }, nullptr});
            items.push_back({"CEO Ability: Bull Shark Testosterone", "$1,000", [&]() {
                if (host.SpendFunds(1000)) {
                    Ped p = natives::PLAYER_PED_ID();
                    natives::SET_ENTITY_HEALTH(p, natives::GET_PED_MAX_HEALTH(p));
                    natives::SET_PED_ARMOUR(p, 100);
                    natives::Notify("~b~SecuroServ:~s~ Bull Shark Testosterone active — full health & armor!");
                } else {
                    natives::Notify("~r~Need $1,000.");
                }
            }, nullptr});
            items.push_back({"CEO Ability: Ghost Organization", "$12,000", [&]() {
                if (host.SpendFunds(12000)) {
                    natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
                    natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
                    natives::Notify("~b~SecuroServ:~s~ Ghost Organization activated — heat cleared.");
                } else {
                    natives::Notify("~r~Need $12,000.");
                }
            }, nullptr});
            items.push_back({"Manage Businesses", ">", [&]() { page = MenuPage::Businesses; selected = 0; }, nullptr});
            items.push_back({"Retire as CEO", "RETIRE", [&]() {
                host.profile.orgRole = "NONE";
                host.dirty = true;
                host.SaveNow();
                natives::Notify("~y~SecuroServ:~s~ You have retired as CEO.");
                page = MenuPage::Main;
                selected = 0;
            }, nullptr});
        } else if (page == MenuPage::McMenu) {
            static const char* kMcNames[] = {
                "Lost Angels MC", "Paleto Reapers MC", "Sandy Outlaws MC", "Vinewood Skulls MC", "Blaine Syndicate MC"
            };
            items.push_back({"Club Name", "< " + host.profile.mcName + " >", nullptr, [&](int d) {
                int cur = 0;
                for (int i = 0; i < 5; ++i) if (host.profile.mcName == kMcNames[i]) cur = i;
                host.profile.mcName = kMcNames[(cur + d + 5) % 5];
                host.dirty = true;
                host.SaveNow();
            }});
            items.push_back({"Request Motorcycle (Instant)", "FREE", [&]() {
                GarageVehicle bike;
                bool foundOwnedBike = false;
                for (const auto& gv : host.profile.garage) {
                    if (natives::GET_VEHICLE_CLASS_FROM_NAME(gv.modelHash) == 8) {
                        bike = gv;
                        foundOwnedBike = true;
                        break;
                    }
                }
                if (!foundOwnedBike) {
                    bike.label = "Pegassi Bati 801";
                    bike.modelHash = Joaat("bati");
                    bike.plate = "MCPRES01";
                    bike.primaryColor = 0; bike.secondaryColor = 28;
                }
                SetOpen(false);
                world.DeliverGarageVehicle(bike, false);
            }, nullptr});
            items.push_back({"MC Contract: Arms Run", "START", [&]() {
                SetOpen(false);
                contracts.StartAgent14Arms();
            }, nullptr});
            items.push_back({"MC Contract: Drug Hit", "START", [&]() {
                SetOpen(false);
                contracts.StartGeraldMission();
            }, nullptr});
            items.push_back({"Manage MC Drug Houses", ">", [&]() { page = MenuPage::Businesses; selected = 0; }, nullptr});
            items.push_back({"Disband Motorcycle Club", "DISBAND", [&]() {
                host.profile.orgRole = "NONE";
                host.dirty = true;
                host.SaveNow();
                natives::Notify("~y~Motorcycle Club:~s~ You have disbanded your MC.");
                page = MenuPage::Main;
                selected = 0;
            }, nullptr});
        } else if (page == MenuPage::Character) {
            auto& app = host.profile.appearance;
            items.push_back({"Gender", app.female ? "< Female >" : "< Male >", nullptr, [&](int) {
                app.female = !app.female;
                if (world.active) world.SwitchToFreemodePed(app);
                host.SaveNow();
            }});
            items.push_back({"Mother Heritage", "< " + std::to_string(app.shapeFirst) + " >", nullptr, [&](int d) {
                app.shapeFirst = (app.shapeFirst + d + 46) % 46;
                app.skinFirst = app.shapeFirst;
                if (world.active) world.ApplyAppearance(natives::PLAYER_PED_ID(), app);
                host.dirty = true;
            }});
            items.push_back({"Father Heritage", "< " + std::to_string(app.shapeSecond) + " >", nullptr, [&](int d) {
                app.shapeSecond = (app.shapeSecond + d + 46) % 46;
                app.skinSecond = app.shapeSecond;
                if (world.active) world.ApplyAppearance(natives::PLAYER_PED_ID(), app);
                host.dirty = true;
            }});
            items.push_back({"Hair Style", "< " + std::to_string(app.hairDrawable) + " >", nullptr, [&](int d) {
                Ped p = natives::PLAYER_PED_ID();
                int maxH = natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(p, 2);
                if (maxH <= 0) maxH = 30;
                app.hairDrawable = (app.hairDrawable + d + maxH) % maxH;
                app.compDrawable[2] = app.hairDrawable;
                if (world.active) world.ApplyAppearance(p, app);
                host.dirty = true;
            }});
            items.push_back({"Hair Color", "< " + std::to_string(app.hairColor) + " >", nullptr, [&](int d) {
                app.hairColor = (app.hairColor + d + 64) % 64;
                app.hairHighlight = app.hairColor;
                if (world.active) world.ApplyAppearance(natives::PLAYER_PED_ID(), app);
                host.dirty = true;
            }});
            items.push_back({"Tops", "< " + std::to_string(app.compDrawable[11]) + " >", nullptr, [&](int d) {
                Ped p = natives::PLAYER_PED_ID();
                int maxC = natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(p, 11);
                if (maxC <= 0) maxC = 50;
                app.compDrawable[11] = (app.compDrawable[11] + d + maxC) % maxC;
                if (world.active) world.ApplyAppearance(p, app);
                host.dirty = true;
            }});
            items.push_back({"Pants", "< " + std::to_string(app.compDrawable[4]) + " >", nullptr, [&](int d) {
                Ped p = natives::PLAYER_PED_ID();
                int maxC = natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(p, 4);
                if (maxC <= 0) maxC = 50;
                app.compDrawable[4] = (app.compDrawable[4] + d + maxC) % maxC;
                if (world.active) world.ApplyAppearance(p, app);
                host.dirty = true;
            }});
            items.push_back({"Shoes", "< " + std::to_string(app.compDrawable[6]) + " >", nullptr, [&](int d) {
                Ped p = natives::PLAYER_PED_ID();
                int maxC = natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(p, 6);
                if (maxC <= 0) maxC = 50;
                app.compDrawable[6] = (app.compDrawable[6] + d + maxC) % maxC;
                if (world.active) world.ApplyAppearance(p, app);
                host.dirty = true;
            }});
            items.push_back({"Save Current Appearance", "SAVE", [&]() {
                world.SnapshotCurrentPedToProfile(host.profile);
            }, nullptr});
            if (world.active) {
                items.push_back({"Open LSPD Mugshot Creator", "LINEUP >", [&]() {
                    SetOpen(false);
                    openCharCreatorRequested = true;
                }, nullptr});
            }
        } else if (page == MenuPage::Properties) {
            if (!world.currentInteriorPropId.empty()) {
                items.push_back({"Exit Current Interior to Street", "EXIT", [&]() {
                    SetOpen(false);
                    world.ExitPropertyInterior();
                }, nullptr});
            }
            for (const auto& def : PropertyCatalog()) {
                bool accessible = def.isPublicHub || host.profile.OwnsProperty(def.id);
                std::string right = accessible
                    ? (def.hasInterior ? "< ENTER | GPS >" : "GPS")
                    : FormatMoney(def.price);
                items.push_back({def.name, right,
                    [&, def]() {
                        if (!def.isPublicHub && !host.profile.OwnsProperty(def.id)) {
                            if (host.BuyProperty(def.id)) {
                                world.RefreshPropertyBlips(host.profile);
                            }
                        } else {
                            if (!def.isPublicHub) {
                                host.profile.spawnPropertyId = def.id;
                                host.SaveNow();
                            }
                            world.SetGpsRouteToProperty(def);
                        }
                    },
                    [&, def](int) {
                        if (!def.hasInterior) return;
                        if (def.isPublicHub || host.profile.OwnsProperty(def.id)) {
                            auto* biz = host.profile.FindBusiness(def.id);
                            bool setupDone = (!def.isBusiness || (biz && biz->setupComplete));
                            SetOpen(false);
                            world.EnterPropertyInterior(def, setupDone, &host.profile);
                        }
                    }
                });
            }
        } else if (page == MenuPage::Businesses) {
            bool anyOwned = false;
            for (const auto& def : PropertyCatalog()) {
                if (!def.isBusiness) continue;
                auto* b = host.profile.FindBusiness(def.id);
                if (!b || !b->owned) continue;
                anyOwned = true;

                if (!b->setupComplete) {
                    items.push_back({def.name, "SETUP REQ", [&, def]() {
                        world.SetGpsRouteToProperty(def);
                    }, nullptr});
                    items.push_back({"  Launch Setup Mission", "START", [&, id = def.id, btype = def.businessType]() {
                        std::string reqRole;
                        if (OfflineSettings::Instance().enableBossRoleChecks &&
                            !host.profile.CanOperateBusinessType(btype, reqRole)) {
                            natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                            natives::Notify("~y~Boss Required:~s~ Register as ~b~" + reqRole + "~s~ in the Interaction Menu first.");
                            return;
                        }
                        SetOpen(false);
                        if (!world.currentInteriorPropId.empty()) {
                            world.ExitPropertyInterior();
                        }
                        contracts.StartBusinessSetup(host, id);
                    }, nullptr});
                    continue;
                }

                std::ostringstream status;
                status << "Sup:" << static_cast<int>(b->supplies) << "% Stk:" << static_cast<int>(b->stock) << "%";
                items.push_back({def.name, status.str(), [&, def]() {
                    world.SetGpsRouteToProperty(def);
                }, nullptr});
                items.push_back({"  Buy Supplies", "$75,000", [&, id = def.id, btype = def.businessType]() {
                    std::string reqRole;
                    if (OfflineSettings::Instance().enableBossRoleChecks &&
                        !host.profile.CanOperateBusinessType(btype, reqRole)) {
                        natives::Notify("~y~Boss Required:~s~ Register as ~b~" + reqRole + "~s~ in the Interaction Menu first.");
                        return;
                    }
                    host.BuySupplies(id, 75000);
                }, nullptr});
                items.push_back({"  Steal Supplies", "+50%", [&, id = def.id, btype = def.businessType]() {
                    std::string reqRole;
                    if (OfflineSettings::Instance().enableBossRoleChecks &&
                        !host.profile.CanOperateBusinessType(btype, reqRole)) {
                        natives::Notify("~y~Boss Required:~s~ Register as ~b~" + reqRole + "~s~ in the Interaction Menu first.");
                        return;
                    }
                    SetOpen(false);
                    contracts.StartBusinessResupply(host, id);
                }, nullptr});
                int64_t stockVal = static_cast<int64_t>((b->stock / 100.0f) * def.maxStockValue);
                items.push_back({"  Sell Stock", FormatMoney(stockVal), [&, id = def.id, btype = def.businessType]() {
                    std::string reqRole;
                    if (OfflineSettings::Instance().enableBossRoleChecks &&
                        !host.profile.CanOperateBusinessType(btype, reqRole)) {
                        natives::Notify("~y~Boss Required:~s~ Register as ~b~" + reqRole + "~s~ in the Interaction Menu first.");
                        return;
                    }
                    SetOpen(false);
                    if (!world.currentInteriorPropId.empty()) {
                        world.ExitPropertyInterior();
                    }
                    contracts.StartBusinessSell(host, id);
                }, nullptr});
                items.push_back({"  Defend Business (Raid)", "DEFEND", [&, id = def.id]() {
                    SetOpen(false);
                    if (!world.currentInteriorPropId.empty()) {
                        world.ExitPropertyInterior();
                    }
                    contracts.StartBusinessDefend(host, id, false);
                }, nullptr});
                if (def.passiveSafePerMin > 0) {
                    items.push_back({"  Collect Safe Cash", FormatMoney(b->safeCash), [&, id = def.id]() {
                        host.CollectSafeCash(id);
                    }, nullptr});
                }
            }
            if (!anyOwned) {
                items.push_back({"No businesses owned", "Properties >", [&]() {
                    page = MenuPage::Properties;
                    selected = 0;
                }, nullptr});
            }
        } else if (page == MenuPage::Garage) {
            items.push_back({"Store Current Vehicle", "STORE", [&]() {
                world.SaveCurrentVehicleToGarage(host, false);
            }, nullptr});
            for (size_t i = 0; i < host.profile.garage.size(); ++i) {
                const auto& gv = host.profile.garage[i];
                std::string tag = "[" + gv.plate + (gv.insured ? " · INSURED" : " · UNINSURED") + "]";
                items.push_back({"Request: " + gv.label, tag, [&, i]() {
                    if (i < host.profile.garage.size()) {
                        world.DeliverGarageVehicle(host.profile.garage[i], false, static_cast<int>(i));
                    }
                }, nullptr});
                if (!gv.insured) {
                    items.push_back({"  Insure: " + gv.label, "$2,500", [&, i]() {
                        if (i < host.profile.garage.size() && !host.profile.garage[i].insured) {
                            if (host.SpendFunds(2500, "Full Coverage Insurance: " + host.profile.garage[i].label)) {
                                host.profile.garage[i].insured = true;
                                host.dirty = true;
                                host.SaveNow();
                                natives::Notify("~b~Mors Mutual Insurance:~s~ " + host.profile.garage[i].label + " is now ~g~INSURED~s~!");
                            } else {
                                natives::Notify("~r~Not enough funds~s~ ($2,500 needed for insurance).");
                            }
                        }
                    }, nullptr});
                }
            }
        } else if (page == MenuPage::Dealership) {
            for (const auto& dv : DealershipCatalog()) {
                items.push_back({dv.name, dv.price == 0 ? "FREE" : FormatMoney(dv.price), [&, dv]() {
                    host.BuyDealershipVehicle(dv);
                }, nullptr});
            }
        } else if (page == MenuPage::Contracts) {
            items.push_back({"VIP Work: Syndicate Stash", "$65k-$110k", [&]() {
                SetOpen(false);
                contracts.StartVipContract();
            }, nullptr});
            items.push_back({"Find Freemode Event", "", [&]() {
                SetOpen(false);
                events.SpawnRandomEvent();
            }, nullptr});
            if (contracts.IsActive()) {
                items.push_back({"Cancel Active Job", "ABORT", [&]() {
                    contracts.Cleanup();
                    natives::Notify("~y~Active job cancelled.");
                }, nullptr});
            }
            items.push_back({"Jobs Completed", std::to_string(host.profile.contractsCompleted), nullptr, nullptr});
            items.push_back({"Career Earnings", FormatMoney(host.profile.totalEarned), nullptr, nullptr});
        } else if (page == MenuPage::Preferences) {
            auto& cfg = OfflineSettings::Instance();
            auto fmtMult = [](float m) {
                char b[16];
                std::snprintf(b, sizeof(b), "< %.1fx >", m);
                return std::string(b);
            };
            items.push_back({"Display HUD", showHud ? "ON" : "OFF", [&]() { showHud = !showHud; }, nullptr});
            items.push_back({"Require Backend Server", cfg.requireBackend ? "ON" : "OFF",
                [&]() { cfg.requireBackend = !cfg.requireBackend; cfg.Save(); },
                [&](int) { cfg.requireBackend = !cfg.requireBackend; cfg.Save(); }});
            items.push_back({"Police / Wanted Level", cfg.enableCops ? "ON" : "OFF",
                [&]() { cfg.enableCops = !cfg.enableCops; cfg.Save(); },
                [&](int) { cfg.enableCops = !cfg.enableCops; cfg.Save(); }});
            items.push_back({"Business Raids & Busts", cfg.enableBusinessRaids ? "ON" : "OFF",
                [&]() { cfg.enableBusinessRaids = !cfg.enableBusinessRaids; cfg.Save(); },
                [&](int) { cfg.enableBusinessRaids = !cfg.enableBusinessRaids; cfg.Save(); }});
            items.push_back({"Gang Wars & Ambushes", cfg.enableGangWars ? "ON" : "OFF",
                [&]() { cfg.enableGangWars = !cfg.enableGangWars; cfg.Save(); },
                [&](int) { cfg.enableGangWars = !cfg.enableGangWars; cfg.Save(); }});
            items.push_back({"Ambient Freemode Events", cfg.enableFreemodeEvents ? "ON" : "OFF",
                [&]() { cfg.enableFreemodeEvents = !cfg.enableFreemodeEvents; cfg.Save(); },
                [&](int) { cfg.enableFreemodeEvents = !cfg.enableFreemodeEvents; cfg.Save(); }});
            items.push_back({"DLC Street Traffic", cfg.enableDlcTraffic ? "ON" : "OFF",
                [&]() { cfg.enableDlcTraffic = !cfg.enableDlcTraffic; cfg.Save(); },
                [&](int) { cfg.enableDlcTraffic = !cfg.enableDlcTraffic; cfg.Save(); }});
            items.push_back({"Business Intro Cutscenes", cfg.enableCutscenes ? "ON" : "OFF",
                [&]() { cfg.enableCutscenes = !cfg.enableCutscenes; cfg.Save(); },
                [&](int) { cfg.enableCutscenes = !cfg.enableCutscenes; cfg.Save(); }});
            items.push_back({"Phone Voice Dialogue", cfg.enablePhoneVoice ? "ON" : "OFF",
                [&]() { cfg.enablePhoneVoice = !cfg.enablePhoneVoice; cfg.Save(); },
                [&](int) { cfg.enablePhoneVoice = !cfg.enablePhoneVoice; cfg.Save(); }});
            items.push_back({"Require CEO / MC Boss Role", cfg.enableBossRoleChecks ? "ON" : "OFF",
                [&]() { cfg.enableBossRoleChecks = !cfg.enableBossRoleChecks; cfg.Save(); },
                [&](int) { cfg.enableBossRoleChecks = !cfg.enableBossRoleChecks; cfg.Save(); }});
            items.push_back({"Unlimited Multi-Ownership", cfg.enableMultiOwnership ? "ON" : "OFF",
                [&]() { cfg.enableMultiOwnership = !cfg.enableMultiOwnership; cfg.Save(); },
                [&](int) { cfg.enableMultiOwnership = !cfg.enableMultiOwnership; cfg.Save(); }});
            items.push_back({"Hospital Respawn Fee ($500)", cfg.enableHospitalFee ? "ON" : "OFF",
                [&]() { cfg.enableHospitalFee = !cfg.enableHospitalFee; cfg.Save(); },
                [&](int) { cfg.enableHospitalFee = !cfg.enableHospitalFee; cfg.Save(); }});
            items.push_back({"Business Production Speed", fmtMult(cfg.businessProductionMult), nullptr, [&](int d) {
                cfg.businessProductionMult = OfflineSettings::ClampMult(cfg.businessProductionMult + d * 0.5f);
                cfg.Save();
            }});
            items.push_back({"Mission & Sell Payouts", fmtMult(cfg.payoutMultiplier), nullptr, [&](int d) {
                cfg.payoutMultiplier = OfflineSettings::ClampMult(cfg.payoutMultiplier + d * 0.5f);
                cfg.Save();
            }});
            items.push_back({"Reload Settings File", "RELOAD", [&]() {
                cfg.Load();
                natives::Notify("~g~Settings reloaded.");
            }, nullptr});
            items.push_back({"Save Progress", "SAVE", [&]() {
                host.SaveNow();
                cfg.Save();
                natives::Notify("~g~Progress & settings saved.");
            }, nullptr});
        } else if (page == MenuPage::DirectorTools && host.CheatsAllowed()) {
            items.push_back({"Vehicle Catalog", ">", [&]() { page = MenuPage::DirectorVehicles; selected = 0; }, nullptr});
            for (const auto& def : PropertyCatalog()) {
                items.push_back({"Warp Inside: " + def.name, "", [&, def]() {
                    SetOpen(false);
                    world.EnterPropertyInterior(def);
                }, nullptr});
            }
            items.push_back({"Repair & Wash Vehicle", "", [&]() {
                Ped ped = natives::PLAYER_PED_ID();
                if (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE)) {
                    Vehicle v = natives::GET_VEHICLE_PED_IS_IN(ped, FALSE);
                    natives::SET_VEHICLE_FIXED(v);
                    natives::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
                }
            }, nullptr});
            items.push_back({"Clear Wanted Level", "", [&]() {
                natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
                natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
            }, nullptr});
            items.push_back({"Refill Health, Armor & Ammo", "", [&]() {
                Ped p = natives::PLAYER_PED_ID();
                natives::SET_ENTITY_HEALTH(p, natives::GET_PED_MAX_HEALTH(p));
                world.GiveStarterLoadout(p);
            }, nullptr});
            items.push_back({"Set Time: Noon / Clear", "", [&]() {
                natives::SET_CLOCK_TIME(12, 0, 0);
                natives::SET_WEATHER_TYPE_NOW_PERSIST("CLEAR");
            }, nullptr});
            items.push_back({"Add $1,000,000 & 2500 RP", "", [&]() {
                host.GrantReward(1000000, 2500, "Bonus", true);
            }, nullptr});
        } else if (page == MenuPage::StoryActivities) {
            if (spActivities.IsActive()) {
                items.push_back({"Cancel Active Story Activity", spActivities.activeName, [&]() {
                    spActivities.Cleanup();
                    natives::Notify("~y~Story Activity cancelled.");
                }, nullptr});
            }
            for (const auto& spot : SpActivityManager::Spots()) {
                bool on = spActivities.IsEnabledOnServer(spot.id);
                int64_t pay = spActivities.GetServerPayout(spot.id);
                int done = spActivities.GetCompletions(spot.id);
                std::string right = on
                    ? (FormatMoney(pay) + (done > 0 ? ("  (x" + std::to_string(done) + ")") : "  < GO | GPS >"))
                    : "DISABLED";
                items.push_back({
                    spot.defaultName,
                    right,
                    [&, spot]() {
                        if (!world.active) {
                            natives::Notify("~y~Enter Los Santos Offline first.");
                            return;
                        }
                        if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
                        SetOpen(false);
                        spActivities.StartActivity(host, spot.id);
                    },
                    [&, spot](int dir) {
                        if (dir > 0) {
                            world.SetGpsToCoord(spot.startPos, spot.defaultName);
                        } else if (world.active) {
                            if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
                            SetOpen(false);
                            spActivities.StartActivity(host, spot.id);
                        }
                    }
                });
            }
        } else if (page == MenuPage::Heists) {
            if (heists.IsActive()) {
                items.push_back({"Cancel Active Heist", heists.activeTitle, [&]() {
                    heists.Cleanup();
                    natives::Notify("~y~Active Heist cancelled.");
                }, nullptr});
            }
            for (const auto& h : heists.catalog) {
                int done = 0;
                for (int i = 0; i < h.prepCount; ++i) if (h.prepMask & (1u << i)) done++;
                std::string right = h.enabled
                    ? ("Preps " + std::to_string(done) + "/" + std::to_string(h.prepCount) + "  ·  " + FormatMoney(h.finalePayout))
                    : "DISABLED";
                items.push_back({h.name, right, [&, h]() {
                    selectedHeistId = h.id;
                    page = MenuPage::HeistDetail;
                    selected = 0;
                }, nullptr});
            }
            if (heists.catalog.empty()) {
                items.push_back({"Sync Heists from Backend", "Refresh", [&]() {
                    heists.SyncFromBackend(host.profile.playerId, true);
                }, nullptr});
            }
        } else if (page == MenuPage::HeistDetail) {
            for (const auto& h : heists.catalog) {
                if (h.id != selectedHeistId) continue;
                int done = 0;
                for (int i = 0; i < h.prepCount; ++i) {
                    bool isDone = ((h.prepMask & (1u << i)) != 0);
                    if (isDone) done++;
                    std::string pTitle = (i < static_cast<int>(h.prepNames.size())) ? h.prepNames[i] : ("Prep " + std::to_string(i + 1));
                    std::string right = isDone
                        ? ("DONE  (Replay " + FormatMoney(h.prepPayout) + ")")
                        : (FormatMoney(h.prepPayout) + "  +" + std::to_string(h.prepRp) + " RP");
                    items.push_back({std::string(isDone ? "[x] " : "[ ] ") + pTitle, right, [&, h, i]() {
                        if (!world.active) { natives::Notify("~y~Enter Los Santos Offline first."); return; }
                        if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
                        SetOpen(false);
                        heists.StartPrep(host, h.id, i);
                    }, nullptr});
                }
                bool unlocked = (!heists.requirePreps || done >= h.prepCount);
                std::string finRight = unlocked
                    ? (FormatMoney(h.finalePayout) + "  +" + std::to_string(h.finaleRp) + " RP")
                    : ("LOCKED (" + std::to_string(done) + "/" + std::to_string(h.prepCount) + " Preps)");
                items.push_back({"LAUNCH FINALE: " + h.name, finRight, [&, h]() {
                    if (!world.active) { natives::Notify("~y~Enter Los Santos Offline first."); return; }
                    if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
                    SetOpen(false);
                    heists.StartFinale(host, h.id);
                }, nullptr});
                break;
            }
        } else if (page == MenuPage::DirectorVehicles && host.CheatsAllowed()) {
            for (const auto& dv : DealershipCatalog()) {
                items.push_back({dv.name, "", [&, dv]() {
                    GarageVehicle tmp;
                    tmp.label = dv.name;
                    tmp.modelHash = Joaat(dv.modelName.c_str());
                    tmp.plate = "82KLM109";
                    tmp.primaryColor = dv.defaultPrimary;
                    tmp.secondaryColor = dv.defaultSecondary;
                    world.DeliverGarageVehicle(tmp, true);
                }, nullptr});
            }
        }

        return items;
    }

    const char* PageTitle() const {
        switch (page) {
            case MenuPage::Main:             return "INTERACTION MENU";
            case MenuPage::BossRegister:     return "REGISTER AS A BOSS";
            case MenuPage::CeoMenu:          return "SECUROSERV CEO";
            case MenuPage::McMenu:           return "MOTORCYCLE CLUB";
            case MenuPage::Character:        return "STYLE & APPEARANCE";
            case MenuPage::Properties:       return "PROPERTIES";
            case MenuPage::Businesses:       return "BUSINESSES";
            case MenuPage::Garage:           return "VEHICLES";
            case MenuPage::Dealership:       return "AUTO DEALERSHIP";
            case MenuPage::Contracts:        return "JOBS & FREEMODE";
            case MenuPage::StoryActivities:  return "STORY ACTIVITIES";
            case MenuPage::Heists:           return "HEISTS";
            case MenuPage::HeistDetail:      return "HEIST PLANNING";
            case MenuPage::Preferences:      return "PREFERENCES";
            case MenuPage::DirectorTools:    return "DIRECTOR TOOLS";
            case MenuPage::DirectorVehicles: return "VEHICLE CATALOG";
        }
        return "INTERACTION MENU";
    }

    void Tick(SessionHost& host, WorldState& world, ContractManager& contracts,
              FreemodeEvents& events, SpActivityManager& spActivities, HeistManager& heists) {
        auto& inp = InputState::Instance();
        bool paused = (natives::IS_PAUSE_MENU_ACTIVE() != FALSE);
        bool usingGamepad = (natives::IS_USING_KEYBOARD_AND_MOUSE(2) == FALSE);
        DWORD now = natives::GET_GAME_TIMER();

        // Handle Business Terminal trigger from inside an owned business interior
        if (world.openBusinessDeskRequested) {
            world.openBusinessDeskRequested = false;
            OpenPage(MenuPage::Businesses);
        }

        bool toggleMenu = false;
        bool quickToggleOffline = false;

        if (!paused) {
            if (inp.Consume(inp.keyMenuToggle)) toggleMenu = true;
            if (inp.Consume(inp.keyQuickOffline)) quickToggleOffline = true;

            if (usingGamepad) {
                // Controller instant Enter/Exit Offline combo: LB + RB + View/Select
                bool lb = (natives::IS_CONTROL_PRESSED(2, 37) || natives::IS_DISABLED_CONTROL_PRESSED(2, 37) ||
                           natives::IS_CONTROL_PRESSED(2, 205) || natives::IS_DISABLED_CONTROL_PRESSED(2, 205));
                bool rb = (natives::IS_CONTROL_PRESSED(2, 44) || natives::IS_DISABLED_CONTROL_PRESSED(2, 44) ||
                           natives::IS_CONTROL_PRESSED(2, 206) || natives::IS_DISABLED_CONTROL_PRESSED(2, 206));
                if (lb && rb && (natives::IS_CONTROL_JUST_PRESSED(2, 0) || natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 0))) {
                    quickToggleOffline = true;
                } else if (natives::IS_CONTROL_PRESSED(2, 0) || natives::IS_DISABLED_CONTROL_PRESSED(2, 0)) {
                    // Authentic GTA Online controller bind: HOLD Select/View (control 0) for 450ms
                    if (viewHoldStartMs == 0) {
                        viewHoldStartMs = now;
                        viewHoldConsumed = false;
                    } else if (!viewHoldConsumed && (now - viewHoldStartMs) >= 450) {
                        viewHoldConsumed = true;
                        toggleMenu = true;
                    }
                } else {
                    viewHoldStartMs = 0;
                    viewHoldConsumed = false;
                }
            }
        }

        if (quickToggleOffline) {
            SetOpen(false);
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            if (world.active) {
                contracts.Cleanup();
                spActivities.Cleanup();
                heists.Cleanup();
                events.Cleanup();
                world.ExitPseudoOnline();
            } else {
                world.EnterPseudoOnline(host);
            }
            return;
        }

        if (toggleMenu) {
            if (!open) {
                OpenPage(MenuPage::Main);
            } else {
                SetOpen(false);
                natives::PLAY_SOUND_FRONTEND(-1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            }
        }

        DrawOnlineHud(host, world, contracts, events, spActivities, heists);
        if (!open || paused) return;

        // Suppress conflicting game controls on BOTH keyboard and controller while menu is open
        natives::DISABLE_CONTROL_ACTION(0, 27, TRUE);  // Phone up (D-Pad Up)
        natives::DISABLE_CONTROL_ACTION(0, 172, TRUE); // Frontend Up
        natives::DISABLE_CONTROL_ACTION(0, 173, TRUE); // Frontend Down
        natives::DISABLE_CONTROL_ACTION(0, 174, TRUE); // Frontend Left
        natives::DISABLE_CONTROL_ACTION(0, 175, TRUE); // Frontend Right
        natives::DISABLE_CONTROL_ACTION(0, 176, TRUE); // Frontend Accept (A)
        natives::DISABLE_CONTROL_ACTION(0, 177, TRUE); // Frontend Cancel (B)
        natives::DISABLE_CONTROL_ACTION(0, 201, TRUE); // Frontend Accept alt
        natives::DISABLE_CONTROL_ACTION(0, 202, TRUE); // Frontend Cancel alt
        if (usingGamepad) {
            natives::DISABLE_CONTROL_ACTION(0, 21, TRUE);  // Sprint (A)
            natives::DISABLE_CONTROL_ACTION(0, 22, TRUE);  // Jump (X)
            natives::DISABLE_CONTROL_ACTION(0, 45, TRUE);  // Reload (B)
            natives::DISABLE_CONTROL_ACTION(0, 74, TRUE);  // Headlights (D-Pad Right)
            natives::DISABLE_CONTROL_ACTION(0, 80, TRUE);  // Cinematic cam (B in car)
            natives::DISABLE_CONTROL_ACTION(0, 85, TRUE);  // Radio wheel (D-Pad Left)
        }

        if (!host.CheatsAllowed() && (page == MenuPage::DirectorTools || page == MenuPage::DirectorVehicles)) {
            page = MenuPage::Main;
            selected = 0;
        }

        auto items = BuildItems(host, world, contracts, events, spActivities, heists);
        if (items.empty()) return;
        if (selected >= static_cast<int>(items.size())) selected = static_cast<int>(items.size()) - 1;
        if (selected < 0) selected = 0;

        bool navUp    = inp.Consume(inp.keyUp);
        bool navDown  = inp.Consume(inp.keyDown);
        bool navLeft  = inp.Consume(inp.keyLeft);
        bool navRight = inp.Consume(inp.keyRight);
        bool navEnter = inp.Consume(inp.keyEnter);
        bool navBack  = inp.Consume(inp.keyBack);

        if (usingGamepad) {
            bool padUpNow    = natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 172) != FALSE;
            bool padDownNow  = natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 173) != FALSE;
            bool padLeftNow  = natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 174) != FALSE;
            bool padRightNow = natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 175) != FALSE;

            if ((now - lastPadRepeatMs) >= 160) {
                if (natives::IS_DISABLED_CONTROL_PRESSED(2, 172)) { padUpNow = true; lastPadRepeatMs = now; }
                else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 173)) { padDownNow = true; lastPadRepeatMs = now; }
                else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 174)) { padLeftNow = true; lastPadRepeatMs = now; }
                else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 175)) { padRightNow = true; lastPadRepeatMs = now; }
            }
            if (padUpNow || padDownNow || padLeftNow || padRightNow) lastPadRepeatMs = now;

            navUp    |= padUpNow;
            navDown  |= padDownNow;
            navLeft  |= padLeftNow;
            navRight |= padRightNow;
            navEnter |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE) ||
                        (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 201) != FALSE);
            navBack  |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 177) != FALSE) ||
                        (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 202) != FALSE);
        }

        bool stateChanged = false;
        if (navUp) {
            selected = (selected - 1 + static_cast<int>(items.size())) % static_cast<int>(items.size());
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }
        if (navDown) {
            selected = (selected + 1) % static_cast<int>(items.size());
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }
        if (navLeft && items[selected].onStep) {
            items[selected].onStep(-1);
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            stateChanged = true;
        }
        if (navRight && items[selected].onStep) {
            items[selected].onStep(+1);
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            stateChanged = true;
        }
        if (navEnter && items[selected].onActivate) {
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            items[selected].onActivate();
            stateChanged = true;
        }
        if (navBack) {
            natives::PLAY_SOUND_FRONTEND(-1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            if (page == MenuPage::DirectorVehicles) {
                page = MenuPage::DirectorTools;
                selected = 0;
            } else if (page == MenuPage::HeistDetail) {
                heists.SyncFromBackend(host.profile.playerId, true);
                page = MenuPage::Heists;
                selected = 0;
            } else if (page != MenuPage::Main) {
                page = MenuPage::Main;
                selected = 0;
            } else {
                SetOpen(false);
            }
            stateChanged = true;
        }

        if (!open) return;

        if (stateChanged) {
            items = BuildItems(host, world, contracts, events, spActivities, heists);
            if (items.empty()) return;
            if (selected >= static_cast<int>(items.size())) selected = static_cast<int>(items.size()) - 1;
            if (selected < 0) selected = 0;
        }

        const float x = 0.145f;
        const float w = 0.255f;
        const float headerY = 0.095f;
        const float headerH = 0.068f;
        const float rowH = 0.034f;

        natives::DRAW_RECT(x, headerY, w, headerH, 22, 85, 165, 240);
        DrawText2D(PageTitle(), x, headerY - 0.016f, 0.45f, 255, 255, 255, 255, 1, true, false);

        float subY = headerY + headerH * 0.5f + 0.014f;
        natives::DRAW_RECT(x, subY, w, 0.026f, 12, 12, 16, 235);
        std::string subLeft = world.active ? "LOS SANTOS OFFLINE" : "STORY MODE";
        DrawText2D(subLeft, x - w * 0.47f, subY - 0.010f, 0.24f, 110, 195, 255, 255, 0, false, false, 1.0f, false);
        std::string counter = std::to_string(selected + 1) + " / " + std::to_string(items.size());
        DrawText2D(counter, x + w * 0.47f, subY - 0.010f, 0.24f, 210, 210, 210, 255, 0, false, true, x + w * 0.47f, false);

        const int maxVisible = 12;
        int startIdx = 0;
        if (selected >= maxVisible) startIdx = selected - maxVisible + 1;
        int endIdx = std::min(static_cast<int>(items.size()), startIdx + maxVisible);

        float curY = subY + 0.013f + rowH * 0.5f;
        for (int i = startIdx; i < endIdx; ++i) {
            bool isSel = (i == selected);
            if (isSel) {
                natives::DRAW_RECT(x, curY, w, rowH, 238, 242, 250, 240);
            } else {
                natives::DRAW_RECT(x, curY, w, rowH, 14, 16, 22, 210);
            }

            int tr = isSel ? 15 : 235;
            int tg = isSel ? 18 : 235;
            int tb = isSel ? 24 : 240;
            DrawText2D(items[i].label, x - w * 0.47f, curY - 0.011f, 0.28f, tr, tg, tb, 255, 0, false, false, 1.0f, !isSel);
            if (!items[i].rightText.empty()) {
                DrawText2D(items[i].rightText, x + w * 0.47f, curY - 0.011f, 0.26f,
                           isSel ? 20 : 125, isSel ? 95 : 225, isSel ? 175 : 155, 255,
                           0, false, true, x + w * 0.47f, !isSel);
            }
            curY += rowH;
        }

        natives::DRAW_RECT(x, curY - rowH * 0.5f + 0.014f, w, 0.026f, 10, 10, 14, 235);
        std::string footer = usingGamepad
            ? "D-Pad: Navigate   A: Select   B: Back"
            : "Arrows: Navigate   Enter: Select   Backspace: Back";
        DrawText2D(footer, x, curY - rowH * 0.5f + 0.004f, 0.21f, 185, 190, 200, 235, 0, true, false, 1.0f, false);
    }
};

} // namespace lso
