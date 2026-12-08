#pragma once

#include "contacts.hpp"
#include "contracts.hpp"
#include "natives.hpp"
#include "phone_dialogue.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <functional>
#include <string>
#include <vector>

namespace lso {

struct IFruitContactEntry {
    std::string name;
    std::string charTxd; // Built-in Rockstar CHAR_* texture dictionary (uppercase)
    std::function<bool()> startVoice;
    std::function<void()> onAction;
    bool runActionAfterVoice = false;
};

struct PendingIncomingCall {
    bool active = false;
    std::string callerName;
    std::string charTxd;
    PhoneDialogueSpec primaryVoice;
    PhoneDialogueSpec fallbackVoice;
    DWORD triggerAtMs = 0;
};

// Native 3D iFruit Phone integration (cellphone_ifruit Scaleform + appcontacts + Rockstar Voice Audio)
// Populates contiguous View 2 contact slots (0..N-1) with Rockstar CHAR_* portraits,
// intercepts PhoneSelect cleanly, plays real Rockstar START_SCRIPT_PHONE_CONVERSATION voice
// dialogue + subtitles while holding the 3D phone to the player's ear, and supports incoming
// character briefing calls (Tony Prince, Agent 14, LJT, Ron) for business setups & missions.
class NativeIFruitPhone {
public:
    static constexpr DWORD kInjectDelayMs = 260;

    int scaleformHandle = 0;
    bool texturesRequested = false;
    bool phoneResetForOnline = false;
    bool contactsInjectedThisOpen = false;
    bool wasAppContactsOpen = false;
    DWORD appContactsOpenedAtMs = 0;
    DWORD lastSelectTriggerMs = 0;

    // Non-blocking GET_CURRENT_SELECTION state
    int pendingSelHandle = 0;
    int pendingSelFrame = -1;
    int lastInvalidFrame = -1;
    int lastKnownSelection = 0;
    bool selFresh = false;

    // Active call state rendered on the real 3D iFruit screen (View 4)
    bool inCustomCall = false;
    bool isIncomingCall = false;
    bool ownPhoneRender = false;
    int activeCallContactIdx = -1;
    std::string activeCallerName;
    std::string activeCallerTxd;
    PhoneDialogueSpec activeIncomingPrimary;
    PhoneDialogueSpec activeIncomingFallback;
    int callStage = 0; // 0=dialing/ringing, 1=connected/speaking, 2=post-voice beat
    DWORD callStageStartMs = 0;
    bool voiceStarted = false;
    bool actionExecuted = false;
    int ringSoundId = -1;

    // Interactive Mechanic garage vehicle picker while on the phone!
    bool mechanicPickerActive = false;
    int mechanicSelectedIdx = 0;
    DWORD mechanicOpenedAtMs = 0;
    DWORD mechanicRepeatMs = 0;
    bool hasPendingMechanicVehicle = false;
    GarageVehicle pendingMechanicVehicle{};

    PendingIncomingCall pendingIncoming;

    static void StartScriptSync(const char* name, int stackSize) {
        natives::REQUEST_SCRIPT(name);
        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::HAS_SCRIPT_LOADED(name) && (natives::GET_GAME_TIMER() - start) < 1500) {
            natives::REQUEST_SCRIPT(name);
            Wait(0);
        }
        if (natives::HAS_SCRIPT_LOADED(name)) {
            natives::START_NEW_SCRIPT(name, stackSize);
            natives::SET_SCRIPT_AS_NO_LONGER_NEEDED(name);
        }
    }

    void RestartPhoneScripts() {
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("appcontacts");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("cellphone_flashhand");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("cellphone_controller");
        Wait(0);
        StartScriptSync("cellphone_flashhand", 1424);
        StartScriptSync("cellphone_controller", 1424);
        scaleformHandle = 0;
    }

    void EnsureCellphoneControllerRunning() {
        if (inCustomCall && ownPhoneRender) return;
        if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("cellphone_controller")) == 0) {
            StartScriptSync("cellphone_controller", 1424);
            if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("cellphone_flashhand")) == 0) {
                StartScriptSync("cellphone_flashhand", 1424);
            }
            Log("Started native cellphone_controller script.");
        }
    }

    void RequestContactPortraits() {
        if (texturesRequested) return;
        static const char* kPortraits[] = {
            "CHAR_LESTER",
            "CHAR_MP_MECHANIC",
            "CHAR_MP_MORS_MUTUAL",
            "CHAR_MP_MERRYWEATHER",
            "CHAR_MP_GERALD",
            "CHAR_SIMEON",
            "CHAR_MARTIN",
            "CHAR_MP_AGENT_14",
            "CHAR_TONY_PRINCE",
            "CHAR_LJT",
            "CHAR_RON",
            "CHAR_DEFAULT",
            "CommonMenu"
        };
        for (const char* txd : kPortraits) {
            natives::REQUEST_STREAMED_TEXTURE_DICT(txd, TRUE);
        }
        texturesRequested = true;
    }

    void QueueIncomingCall(const std::string& callerName, const std::string& charTxd,
                           const PhoneDialogueSpec& primary, const PhoneDialogueSpec& fallback,
                           DWORD delayMs = 1200) {
        pendingIncoming.active = true;
        pendingIncoming.callerName = callerName;
        pendingIncoming.charTxd = charTxd;
        pendingIncoming.primaryVoice = primary;
        pendingIncoming.fallbackVoice = fallback;
        pendingIncoming.triggerAtMs = natives::GET_GAME_TIMER() + delayMs;
        Log("Queued incoming call from %s (delay=%ums, block=%s, root=%s).",
            callerName.c_str(), delayMs, primary.textBlock, primary.rootLabel);
    }

    void QueueSetupBriefingCall(const std::string& bizId) {
        if (bizId.rfind("nightclub_", 0) == 0) {
            QueueIncomingCall(
                "Tony Prince", "CHAR_TONY_PRINCE",
                {"BATFMAU", true, "BTL_TONY", 6, "BATFM_SEFBO"},
                {"SM2TOAU", true, "BTL_TONY", 2, "SM2TO_PC_2A"},
                1200
            );
        } else if (bizId.rfind("bunker_", 0) == 0) {
            QueueIncomingCall(
                "Agent 14", "CHAR_MP_AGENT_14",
                {"GNRCAUD", true, "AGENT14", 2, "GNRC_SUGEN"},
                {"SM2AGAU", true, "AGENT14", 2, "SM2AG_PC_2A"},
                1200
            );
        } else if (bizId.rfind("mc_", 0) == 0) {
            QueueIncomingCall(
                "LJT", "CHAR_LJT",
                {"BPLESAU", true, "LJT", 2, "BPLES_OPEN1"},
                {"BPLESAU", true, "LJT", 2, "BPLES_GEN1"},
                1200
            );
        } else if (bizId.rfind("hangar_", 0) == 0) {
            QueueIncomingCall(
                "Ron", "CHAR_RON",
                {"CT_AUD", false, "NervousRon", 2, "MPCT_RON"},
                {"CT_AUD", false, "NervousRon", 2, "MPCT_Rhang"},
                1200
            );
        } else if (bizId.rfind("office_", 0) == 0) {
            QueueIncomingCall(
                "Assistant", "CHAR_DEFAULT",
                {"EXCALAU", true, "EXECPA_FEMALE", 2, "EXCAL_GREETF"},
                {"CT_AUD", false, "LESTER", 3, "MPCT_Lconf"},
                1200
            );
        }
    }

    void QueueSetupCompleteCall(const std::string& bizId) {
        if (bizId.rfind("nightclub_", 0) == 0) {
            QueueIncomingCall(
                "Tony Prince", "CHAR_TONY_PRINCE",
                {"SM2TOAU", true, "BTL_TONY", 2, "SM2TO_PC_5A"},
                {"BATFMAU", true, "BTL_TONY", 6, "BATFM_SESDO"},
                1400
            );
        } else if (bizId.rfind("bunker_", 0) == 0) {
            QueueIncomingCall(
                "Agent 14", "CHAR_MP_AGENT_14",
                {"SM2AGAU", true, "AGENT14", 2, "SM2AG_PC_5A"},
                {"GNRCAUD", true, "AGENT14", 2, "GNRC_RSUAC"},
                1400
            );
        } else if (bizId.rfind("mc_", 0) == 0) {
            QueueIncomingCall(
                "LJT", "CHAR_LJT",
                {"BPLESAU", true, "LJT", 2, "BPLES_GEN2"},
                {"BPLESAU", true, "LJT", 2, "BPLES_GEN1"},
                1400
            );
        }
    }

    std::vector<IFruitContactEntry> BuildContacts(SessionHost& host, WorldState& world, ContractManager& contracts) {
        std::vector<IFruitContactEntry> list;

        list.push_back({
            "Lester", "CHAR_LESTER",
            [&]() {
                int stars = natives::GET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID());
                if (stars > 0) {
                    return PhoneDialogueEngine::PlayWithFallback(
                        {"CT_AUD", false, "LESTER", 3, "MPCT_WNTcon"},
                        {"CT_AUD", false, "LESTER", 3, "MPCT_Lconf"});
                }
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "LESTER", 3, "MPCT_Lconf"},
                    {"CT_AUD", false, "LESTER", 3, "MPCT_0"});
            },
            [&]() {
                int stars = natives::GET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID());
                if (stars > 0) {
                    ContactServices::CallLesterRemoveWanted(host);
                } else {
                    contracts.StartLesterHeist();
                }
            },
            true
        });

        list.push_back({
            "Mechanic", "CHAR_MP_MECHANIC",
            [&]() {
                if (host.profile.garage.empty()) {
                    return PhoneDialogueEngine::PlayWithFallback(
                        {"CT_AUD", false, "MECHANIC", 3, "MPCT_NoVeh"},
                        {"CT_AUD", false, "MECHANIC", 3, "MPCT_10"});
                }
                // Authentic am_contact_requests.c L94741 Mechanic greeting ("You need a ride? I can hook you up!")
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "MECHANIC", 3, "MPCT_10"},
                    {"CT_AUD", false, "MECHANIC", 3, "MPCT_MCcon"});
            },
            [&]() {
                if (host.profile.garage.empty()) {
                    natives::Notify("~y~Mechanic:~s~ You don't have any vehicles stored in your garage yet.");
                } else if (hasPendingMechanicVehicle) {
                    hasPendingMechanicVehicle = false;
                    world.DeliverGarageVehicle(pendingMechanicVehicle, false);
                }
            },
            true // Wait for Mechanic to confirm & speak MPCT_MCcon before delivering the chosen car!
        });

        list.push_back({
            "Mors Mutual Insurance", "CHAR_MP_MORS_MUTUAL",
            [&]() {
                if (world.personalVehicleDestroyed) {
                    return PhoneDialogueEngine::PlayWithFallback(
                        {"CT_AUD", false, "MorsMutual", 1, "MPCT_MoGen1"},
                        {"CT_AUD", false, "MorsMutual", 1, "MPCT_INS0"});
                }
                return PhoneDialogueEngine::PlayPhoneLine({"CT_AUD", false, "MorsMutual", 1, "MPCT_INS0"});
            },
            [&]() {
                ContactServices::CallMorsMutual(host, world);
            },
            true
        });

        list.push_back({
            "Merryweather", "CHAR_MP_MERRYWEATHER",
            [&]() {
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "FM_MERRYWEATHER", 3, "MPCT_MERtar"},
                    {"CT_AUD", false, "FM_MERRYWEATHER", 3, "MPCT_2"});
            },
            [&]() {
                ContactServices::CallMerryweatherAmmo(host, world);
                ContactServices::CallMerryweatherArmor(host);
            },
            true
        });

        list.push_back({
            "Gerald", "CHAR_MP_GERALD",
            [&]() {
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "GERALD", 3, "MPCT_GER"},
                    {"CT_AUD", false, "GERALD", 3, "MPCT_Ghang"});
            },
            [&]() {
                contracts.StartGeraldMission();
            },
            true
        });

        list.push_back({
            "Simeon", "CHAR_SIMEON",
            [&]() {
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "SIMEON", 3, "MPCT_SIME"},
                    {"CT_AUD", false, "SIMEON", 3, "MPCT_Shang"});
            },
            [&]() {
                contracts.StartSimeonRepo();
            },
            true
        });

        list.push_back({
            "Martin Madrazo", "CHAR_MARTIN",
            [&]() {
                return PhoneDialogueEngine::PlayWithFallback(
                    {"CT_AUD", false, "Martin", 3, "MPCT_MART"},
                    {"CT_AUD", false, "Martin", 3, "MPCT_Mhang"});
            },
            [&]() {
                contracts.StartMadrazoHit();
            },
            true
        });

        list.push_back({
            "Agent 14", "CHAR_MP_AGENT_14",
            [&]() {
                for (const auto& def : PropertyCatalog()) {
                    if (def.businessType != "bunker") continue;
                    auto* bk = host.profile.FindBusiness(def.id);
                    if (bk && bk->owned && !bk->setupComplete) {
                        return PhoneDialogueEngine::PlayWithFallback(
                            {"GNRCAUD", true, "AGENT14", 2, "GNRC_SUGEN"},
                            {"SM2AGAU", true, "AGENT14", 2, "SM2AG_PC_2A"});
                    }
                }
                return PhoneDialogueEngine::PlayWithFallback(
                    {"SM2AGAU", true, "AGENT14", 2, "SM2AG_PC_1A"},
                    {"GNRCAUD", true, "AGENT14", 2, "GNRC_RSUAC"});
            },
            [&]() {
                bool anyOwned = false;
                bool anyNeedsSetup = false;
                for (const auto& def : PropertyCatalog()) {
                    if (def.businessType != "bunker") continue;
                    auto* bk = host.profile.FindBusiness(def.id);
                    if (bk && bk->owned) {
                        anyOwned = true;
                        if (!bk->setupComplete) anyNeedsSetup = true;
                    }
                }
                if (anyNeedsSetup) {
                    ContactServices::CallAgent14Status(host, contracts, world, false);
                } else if (anyOwned && !contracts.IsActive()) {
                    ContactServices::CallAgent14Status(host, contracts, world, false);
                    contracts.StartAgent14Arms();
                } else {
                    ContactServices::CallAgent14Status(host, contracts, world, true);
                }
            },
            true
        });

        list.push_back({
            "Tony Prince", "CHAR_TONY_PRINCE",
            [&]() {
                for (const auto& def : PropertyCatalog()) {
                    if (def.businessType != "nightclub") continue;
                    auto* nc = host.profile.FindBusiness(def.id);
                    if (nc && nc->owned && !nc->setupComplete) {
                        return PhoneDialogueEngine::PlayWithFallback(
                            {"BATFMAU", true, "BTL_TONY", 6, "BATFM_SEFBO"},
                            {"SM2TOAU", true, "BTL_TONY", 2, "SM2TO_PC_2A"});
                    }
                }
                return PhoneDialogueEngine::PlayWithFallback(
                    {"SM2TOAU", true, "BTL_TONY", 2, "SM2TO_PC_1A"},
                    {"BATFMAU", true, "BTL_TONY", 6, "BATFM_SESDO"});
            },
            [&]() {
                ContactServices::CallTonyPrinceStatus(host, contracts, world);
            },
            true
        });

        list.push_back({
            "LJT", "CHAR_LJT",
            [&]() {
                for (const auto& def : PropertyCatalog()) {
                    if (def.businessType.rfind("mc_", 0) != 0) continue;
                    auto* b = host.profile.FindBusiness(def.id);
                    if (b && b->owned && !b->setupComplete) {
                        return PhoneDialogueEngine::PlayWithFallback(
                            {"BPLESAU", true, "LJT", 2, "BPLES_OPEN1"},
                            {"BPLESAU", true, "LJT", 2, "BPLES_GEN1"});
                    }
                }
                return PhoneDialogueEngine::PlayWithFallback(
                    {"BPLESAU", true, "LJT", 2, "BPLES_GEN1"},
                    {"BPLESAU", true, "LJT", 2, "BPLES_GEN2"});
            },
            [&]() {
                int ownedCount = 0;
                float totalSupplies = 0.0f;
                float totalStock = 0.0f;
                for (const auto& def : PropertyCatalog()) {
                    if (def.businessType.rfind("mc_", 0) != 0) continue;
                    auto* b = host.profile.FindBusiness(def.id);
                    if (!b || !b->owned) continue;
                    if (!b->setupComplete) {
                        if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
                        contracts.StartBusinessSetup(host, def.id);
                        return;
                    }
                    ownedCount++;
                    totalSupplies += b->supplies;
                    totalStock += b->stock;
                }
                if (ownedCount > 0) {
                    natives::Notify("~y~LJT:~s~ " + std::to_string(ownedCount) + " MC Drug House(s) active — Avg Supplies ~y~" +
                                    std::to_string(static_cast<int>(totalSupplies / ownedCount)) + "%~s~, Stock ~g~" +
                                    std::to_string(static_cast<int>(totalStock / ownedCount)) + "%~s~.");
                    return;
                }
                natives::Notify("~y~LJT:~s~ Buy Cocaine, Meth, Weed, Cash, or Forgery labs on Maze Bank Foreclosures!");
            },
            true
        });

        return list;
    }

    static void PushScaleformLabel(const char* gxt, const char* text = nullptr) {
        natives::BEGIN_TEXT_COMPONENT(gxt);
        if (text) {
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
        }
        natives::END_TEXT_COMPONENT();
    }

    static void SetSoftKey(int sf, int buttonId, bool visible, int iconId) {
        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "SET_SOFT_KEYS")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(buttonId);
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_BOOL(visible ? TRUE : FALSE);
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(iconId);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }
    }

    void PushContactSlot(int sf, int slotIndex, const IFruitContactEntry& entry) {
        const char* txd = natives::HAS_STREAMED_TEXTURE_DICT_LOADED(entry.charTxd.c_str())
                              ? entry.charTxd.c_str()
                              : "CHAR_DEFAULT";

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "SET_DATA_SLOT")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(2);         // View 2 = Contacts List
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(slotIndex); // Contiguous row 0..N-1
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(0);         // Missed call flag
            PushScaleformLabel("CELL_2000", entry.name.c_str());             // Contact name
            PushScaleformLabel("CELL_999");                                  // Blank subtitle
            PushScaleformLabel("CELL_2000", txd);                            // Portrait TXD
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }
    }

    void InjectAllContacts(int sf, const std::vector<IFruitContactEntry>& contacts) {
        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "SET_DATA_SLOT_EMPTY")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(2);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        for (int i = 0; i < static_cast<int>(contacts.size()); ++i) {
            PushContactSlot(sf, i, contacts[i]);
        }

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "DISPLAY_VIEW")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(2);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        lastKnownSelection = 0;
        selFresh = true;
        pendingSelHandle = 0;
        pendingSelFrame = -1;
        lastInvalidFrame = natives::GET_FRAME_COUNT();
    }

    void RenderCallScreenRaw(int sf, const std::string& name, const std::string& charTxd,
                             const char* statusGxt, bool showAnswerKey) {
        const char* txd = natives::HAS_STREAMED_TEXTURE_DICT_LOADED(charTxd.c_str())
                              ? charTxd.c_str()
                              : "CHAR_DEFAULT";

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "SET_DATA_SLOT_EMPTY")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(4);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "SET_DATA_SLOT")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(4); // View 4 = Call Screen
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(0);
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(3);
            PushScaleformLabel("CELL_2000", name.c_str());
            PushScaleformLabel("CELL_2000", txd);
            PushScaleformLabel(statusGxt); // CELL_211="DIALING...", CELL_217="INCOMING CALL", CELL_219="CONNECTED"
            PushScaleformLabel("CELL_2000", name.c_str());
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "DISPLAY_VIEW")) {
            natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(4);
            natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
        }

        if (showAnswerKey) {
            SetSoftKey(sf, 1, false, 1);
            SetSoftKey(sf, 2, true, 5); // Answer
            SetSoftKey(sf, 3, true, 6); // Decline / Hang Up
        } else {
            SetSoftKey(sf, 1, false, 1);
            SetSoftKey(sf, 2, false, 1);
            SetSoftKey(sf, 3, true, 6); // Hang Up
        }
    }

    void RenderCallScreen(int sf, const IFruitContactEntry& entry, const char* statusGxt) {
        RenderCallScreenRaw(sf, entry.name, entry.charTxd, statusGxt, false);
    }

    void DrawOwnedPhoneFrame() {
        if (!ownPhoneRender || scaleformHandle == 0 || !natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) return;
        int renderId = 0;
        natives::GET_MOBILE_PHONE_RENDER_ID(&renderId);
        natives::SET_TEXT_RENDER_ID(renderId);
        natives::DRAW_SCALEFORM_MOVIE(scaleformHandle, 0.0998f, 0.1775f, 0.1983f, 0.364f, 255, 255, 255, 255, 0);
        natives::SET_TEXT_RENDER_ID(natives::GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID());
    }

    void PollSelectionAsync(int sf) {
        int frame = natives::GET_FRAME_COUNT();
        if (natives::IS_CONTROL_JUST_PRESSED(2, 172) || natives::IS_CONTROL_JUST_PRESSED(2, 173)) {
            lastInvalidFrame = frame;
            selFresh = false;
        }

        if (pendingSelHandle != 0) {
            if (natives::IS_SCALEFORM_MOVIE_RETURN_READY(pendingSelHandle)) {
                int val = natives::GET_SCALEFORM_MOVIE_RETURN_INT(pendingSelHandle);
                if (pendingSelFrame > lastInvalidFrame && val >= 0) {
                    lastKnownSelection = val;
                    selFresh = true;
                }
                pendingSelHandle = 0;
                pendingSelFrame = -1;
            }
            return;
        }

        if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "GET_CURRENT_SELECTION")) {
            pendingSelHandle = natives::POP_SCALEFORM_MOVIE_FUNCTION();
            pendingSelFrame = frame;
        }
    }

    int QuerySelectionSync(int sf) {
        if (!natives::PUSH_SCALEFORM_MOVIE_FUNCTION(sf, "GET_CURRENT_SELECTION")) return lastKnownSelection;
        int retHandle = natives::POP_SCALEFORM_MOVIE_FUNCTION();
        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::IS_SCALEFORM_MOVIE_RETURN_READY(retHandle)) {
            if (natives::GET_GAME_TIMER() - start > 150) return lastKnownSelection;
            Wait(0);
        }
        return natives::GET_SCALEFORM_MOVIE_RETURN_INT(retHandle);
    }

    void StopRingSound() {
        if (ringSoundId != -1) {
            natives::STOP_SOUND(ringSoundId);
            natives::RELEASE_SOUND_ID(ringSoundId);
            ringSoundId = -1;
        }
    }

    void BeginIncomingCallNow(const PendingIncomingCall& call) {
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("appcontacts");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("cellphone_controller");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("cellphone_flashhand");

        scaleformHandle = natives::REQUEST_SCALEFORM_MOVIE("cellphone_ifruit");
        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle) && (natives::GET_GAME_TIMER() - start) < 1200) {
            Wait(0);
        }

        natives::CREATE_MOBILE_PHONE(0);
        natives::SET_MOBILE_PHONE_SCALE(500.0f);
        natives::SET_MOBILE_PHONE_POSITION(57.0f, -21.0f, -60.0f);
        natives::SET_MOBILE_PHONE_ROTATION(-90.0f, 0.0f, 0.0f, 0);

        inCustomCall = true;
        isIncomingCall = true;
        ownPhoneRender = true;
        activeCallContactIdx = -1;
        activeCallerName = call.callerName;
        activeCallerTxd = call.charTxd;
        activeIncomingPrimary = call.primaryVoice;
        activeIncomingFallback = call.fallbackVoice;
        callStage = 0;
        callStageStartMs = natives::GET_GAME_TIMER();
        voiceStarted = false;
        actionExecuted = false;

        StopRingSound();
        ringSoundId = natives::GET_SOUND_ID();
        natives::PLAY_SOUND_FRONTEND(ringSoundId, "Remote_Ring", "Phone_SoundSet_Default", TRUE);

        const char* statusGxt = natives::DOES_TEXT_LABEL_EXIST("CELL_217") ? "CELL_217" : "CELL_211";
        if (scaleformHandle != 0 && natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) {
            RenderCallScreenRaw(scaleformHandle, activeCallerName, activeCallerTxd, statusGxt, true);
        }
        Log("Incoming call ringing from %s", activeCallerName.c_str());
        BackendClient::Instance().Emit("PHONE", "am_contact_requests", "INCOMING_CALL", "RINGING", activeCallerName);
    }

    void HangUpAndClosePhone() {
        StopRingSound();
        PhoneDialogueEngine::Stop();
        natives::PLAY_SOUND_FRONTEND(-1, "Hang_Up", "Phone_SoundSet_Default", TRUE);
        natives::TASK_USE_MOBILE_PHONE(natives::PLAYER_PED_ID(), FALSE);

        if (scaleformHandle != 0 && natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) {
            if (natives::PUSH_SCALEFORM_MOVIE_FUNCTION(scaleformHandle, "SHUTDOWN_MOVIE")) {
                natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
            }
            Wait(0);
        }

        natives::DESTROY_MOBILE_PHONE();
        RestartPhoneScripts();

        inCustomCall = false;
        isIncomingCall = false;
        ownPhoneRender = false;
        activeCallContactIdx = -1;
        voiceStarted = false;
        actionExecuted = false;
        mechanicPickerActive = false;
        hasPendingMechanicVehicle = false;
        contactsInjectedThisOpen = false;
        pendingSelHandle = 0;
        pendingSelFrame = -1;
    }

    void Tick(SessionHost& host, WorldState& world, ContractManager& contracts, bool menuOpen) {
        if (!world.active) {
            if (inCustomCall) HangUpAndClosePhone();
            pendingIncoming.active = false;
            phoneResetForOnline = false;
            return;
        }

        if (!phoneResetForOnline) {
            phoneResetForOnline = true;
            RestartPhoneScripts();
        } else {
            EnsureCellphoneControllerRunning();
        }

        RequestContactPortraits();

        auto contacts = BuildContacts(host, world, contracts);
        DWORD now = natives::GET_GAME_TIMER();

        // Trigger queued incoming briefing call once player is out on street / faded in
        if (pendingIncoming.active && !inCustomCall && !menuOpen &&
            !natives::IS_SCREEN_FADED_OUT() && !natives::IS_CUTSCENE_ACTIVE() &&
            now >= pendingIncoming.triggerAtMs) {
            PendingIncomingCall call = pendingIncoming;
            pendingIncoming.active = false;
            BeginIncomingCallNow(call);
        }

        // Handle active call lifecycle (both outgoing contact calls & incoming mission calls)
        if (inCustomCall) {
            if (scaleformHandle == 0 || !natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) {
                HangUpAndClosePhone();
                return;
            }
            if (!isIncomingCall &&
                (activeCallContactIdx < 0 || activeCallContactIdx >= static_cast<int>(contacts.size()))) {
                HangUpAndClosePhone();
                return;
            }

            if (ownPhoneRender) {
                DrawOwnedPhoneFrame();
            }

            // Allow manual hang-up via B / Backspace / Right-Click
            natives::DISABLE_CONTROL_ACTION(2, 177, TRUE);
            bool hangUpPressed = (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 177) != FALSE);

            if (isIncomingCall) {
                natives::DISABLE_CONTROL_ACTION(2, 176, TRUE);
                bool answerPressed = (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE);

                if (callStage == 0) {
                    if (hangUpPressed) {
                        HangUpAndClosePhone();
                        return;
                    }
                    // Auto-answer after 1.5s or immediately on A / Enter
                    if (answerPressed || (now - callStageStartMs >= 1500)) {
                        StopRingSound();
                        callStage = 1;
                        callStageStartMs = now;
                        natives::PLAY_SOUND_FRONTEND(-1, "Remote_Answered", "Phone_SoundSet_Default", TRUE);
                        natives::TASK_USE_MOBILE_PHONE(natives::PLAYER_PED_ID(), TRUE);
                        RenderCallScreenRaw(scaleformHandle, activeCallerName, activeCallerTxd, "CELL_219", false);
                        voiceStarted = PhoneDialogueEngine::PlayWithFallback(activeIncomingPrimary, activeIncomingFallback);
                    }
                } else if (callStage == 1) {
                    DWORD elapsed = now - callStageStartMs;
                    bool stillSpeaking = voiceStarted && PhoneDialogueEngine::IsPlaying();
                    if (hangUpPressed || (!stillSpeaking && elapsed >= 1400) || elapsed >= 35000) {
                        HangUpAndClosePhone();
                    }
                }
                return;
            }

            // Outgoing call to a contact in the player's iFruit Contacts list
            const auto& c = contacts[activeCallContactIdx];
            if (callStage == 0) {
                if (hangUpPressed) {
                    HangUpAndClosePhone();
                    return;
                }
                if (now - callStageStartMs >= 1150) {
                    StopRingSound();
                    callStageStartMs = now;
                    natives::PLAY_SOUND_FRONTEND(-1, "Remote_Answered", "Phone_SoundSet_Default", TRUE);
                    RenderCallScreen(scaleformHandle, c, "CELL_219"); // CONNECTED
                    if (c.startVoice) {
                        voiceStarted = c.startVoice();
                    }
                    // Authentic GTA Online Mechanic flow: open the Personal Garage vehicle picker!
                    if (c.name == "Mechanic" && !host.profile.garage.empty()) {
                        mechanicPickerActive = true;
                        mechanicSelectedIdx = 0;
                        mechanicOpenedAtMs = now;
                        hasPendingMechanicVehicle = false;
                        callStage = 3; // Interactive Mechanic vehicle picker stage
                        return;
                    }
                    callStage = 1;
                    if (!c.runActionAfterVoice && c.onAction) {
                        c.onAction();
                        actionExecuted = true;
                    }
                }
            } else if (callStage == 3 && mechanicPickerActive) {
                // Interactive MECHANIC Vehicle Delivery Picker (authentic CommonMenu sprites!)
                static const int kPickerBlock[] = {
                    19, 21, 22, 24, 25, 27, 45, 74, 80, 85, 172, 173, 174, 175, 176, 177, 201, 202
                };
                for (int ctrl : kPickerBlock) {
                    natives::DISABLE_CONTROL_ACTION(0, ctrl, TRUE);
                    natives::DISABLE_CONTROL_ACTION(2, ctrl, TRUE);
                }

                const auto& garage = host.profile.garage;
                if (garage.empty()) {
                    mechanicPickerActive = false;
                    HangUpAndClosePhone();
                    return;
                }
                if (mechanicSelectedIdx >= static_cast<int>(garage.size())) {
                    mechanicSelectedIdx = static_cast<int>(garage.size()) - 1;
                }
                if (mechanicSelectedIdx < 0) mechanicSelectedIdx = 0;

                bool navUp   = (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 172) != FALSE);
                bool navDown = (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 173) != FALSE);
                if ((now - mechanicRepeatMs) >= 135) {
                    if (natives::IS_DISABLED_CONTROL_PRESSED(2, 172)) { navUp = true; mechanicRepeatMs = now; }
                    else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 173)) { navDown = true; mechanicRepeatMs = now; }
                }
                if (navUp || navDown) mechanicRepeatMs = now;

                if (navUp) {
                    mechanicSelectedIdx = (mechanicSelectedIdx - 1 + static_cast<int>(garage.size())) % static_cast<int>(garage.size());
                    natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                }
                if (navDown) {
                    mechanicSelectedIdx = (mechanicSelectedIdx + 1) % static_cast<int>(garage.size());
                    natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                }

                bool pickReady = (now - mechanicOpenedAtMs) > 280;
                bool confirmPick = pickReady && ((natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE) ||
                                                 (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 201) != FALSE));
                bool cancelPick  = pickReady && ((natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 177) != FALSE) ||
                                                 (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 202) != FALSE));

                if (cancelPick) {
                    mechanicPickerActive = false;
                    hasPendingMechanicVehicle = false;
                    // Authentic am_contact_requests.c L1624 Mechanic hang-up line
                    voiceStarted = PhoneDialogueEngine::PlayPhoneLine({"CT_AUD", false, "MECHANIC", 3, "MPCT_MChang"});
                    actionExecuted = true; // Do not deliver any vehicle
                    callStage = 1;
                    callStageStartMs = now;
                    return;
                }

                if (confirmPick) {
                    mechanicPickerActive = false;
                    pendingMechanicVehicle = garage[mechanicSelectedIdx];
                    hasPendingMechanicVehicle = true;
                    natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                    // Authentic am_contact_requests.c L92940 Mechanic confirmation ("I'm Johnny on the spot!")
                    voiceStarted = PhoneDialogueEngine::PlayWithFallback(
                        {"CT_AUD", false, "MECHANIC", 3, "MPCT_MCcon"},
                        {"CT_AUD", false, "MECHANIC", 3, "MPCT_10"});
                    callStage = 1;
                    callStageStartMs = now;
                    return;
                }

                // Draw authentic Rockstar MECHANIC delivery menu using CommonMenu sprites
                bool hasCommon = (natives::HAS_STREAMED_TEXTURE_DICT_LOADED("CommonMenu") != FALSE);
                const float mx = 0.145f;
                const float mw = 0.255f;
                const float hdrY = 0.095f;
                const float hdrH = 0.068f;
                const float rowH = 0.035f;

                if (hasCommon) {
                    natives::DRAW_SPRITE("CommonMenu", "interaction_bgd", mx, hdrY, mw, hdrH, 0.0f, 35, 115, 195, 245);
                } else {
                    natives::DRAW_RECT(mx, hdrY, mw, hdrH, 28, 95, 175, 240);
                }
                auto drawTxt = [](const std::string& txt, float x, float y, float sc, int r, int g, int b, int font, bool center, bool right, float wrap) {
                    natives::SET_TEXT_FONT(font);
                    natives::SET_TEXT_SCALE(sc, sc);
                    natives::SET_TEXT_COLOUR(r, g, b, 255);
                    natives::SET_TEXT_CENTRE(center ? TRUE : FALSE);
                    natives::SET_TEXT_RIGHT_JUSTIFY(right ? TRUE : FALSE);
                    if (right) natives::SET_TEXT_WRAP(0.0f, wrap);
                    natives::SET_TEXT_DROP_SHADOW();
                    natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
                    natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(txt.c_str());
                    natives::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
                };
                drawTxt("MECHANIC", mx, hdrY - 0.017f, 0.50f, 255, 255, 255, 1, true, false, 1.0f);

                float subY = hdrY + hdrH * 0.5f + 0.014f;
                natives::DRAW_RECT(mx, subY, mw, 0.026f, 10, 12, 16, 238);
                drawTxt("PERSONAL GARAGE DELIVERY", mx - mw * 0.47f, subY - 0.010f, 0.24f, 115, 200, 255, 0, false, false, 1.0f);
                drawTxt(std::to_string(mechanicSelectedIdx + 1) + " / " + std::to_string(garage.size()),
                        mx + mw * 0.47f, subY - 0.010f, 0.24f, 220, 220, 220, 0, false, true, mx + mw * 0.47f);

                const int maxVis = 10;
                int startIdx = (mechanicSelectedIdx >= maxVis) ? (mechanicSelectedIdx - maxVis + 1) : 0;
                int endIdx = std::min(static_cast<int>(garage.size()), startIdx + maxVis);
                float curY = subY + 0.013f + rowH * 0.5f;

                for (int i = startIdx; i < endIdx; ++i) {
                    bool sel = (i == mechanicSelectedIdx);
                    if (sel && hasCommon) {
                        natives::DRAW_SPRITE("CommonMenu", "Gradient_Nav", mx, curY, mw, rowH, 0.0f, 240, 244, 252, 245);
                    } else if (sel) {
                        natives::DRAW_RECT(mx, curY, mw, rowH, 238, 242, 250, 240);
                    } else if (hasCommon) {
                        natives::DRAW_SPRITE("CommonMenu", "Gradient_Bgd", mx, curY, mw, rowH, 0.0f, 15, 18, 25, 215);
                    } else {
                        natives::DRAW_RECT(mx, curY, mw, rowH, 14, 16, 22, 215);
                    }

                    const auto& gv = garage[i];
                    int tc = sel ? 18 : 238;
                    drawTxt(gv.label, mx - mw * 0.46f, curY - 0.011f, 0.29f, tc, tc, tc, 0, false, false, 1.0f);
                    std::string rightTag = world.personalVehicleDestroyed ? "DESTROYED" : gv.plate;
                    drawTxt(rightTag, mx + mw * 0.46f, curY - 0.010f, 0.24f,
                            world.personalVehicleDestroyed ? 235 : (sel ? 35 : 155),
                            world.personalVehicleDestroyed ? 75  : (sel ? 115 : 210),
                            world.personalVehicleDestroyed ? 75  : (sel ? 190 : 255),
                            0, false, true, mx + mw * 0.46f);
                    curY += rowH;
                }

                float footY = curY - rowH * 0.5f + 0.014f;
                natives::DRAW_RECT(mx, footY, mw, 0.026f, 10, 12, 16, 238);
                bool pad = (natives::IS_USING_KEYBOARD_AND_MOUSE(2) == FALSE);
                drawTxt(pad ? "D-Pad: Choose   A: Request Vehicle   B: Hang Up"
                            : "Arrows: Choose   Enter: Request Vehicle   Backspace: Hang Up",
                        mx, footY - 0.010f, 0.22f, 195, 200, 210, 0, true, false, 1.0f);
                return;
            } else if (callStage == 1) {
                DWORD elapsed = now - callStageStartMs;
                bool stillSpeaking = voiceStarted && PhoneDialogueEngine::IsPlaying();

                if (hangUpPressed) {
                    // If user hangs up early after contact answered, still honor requested service
                    if (c.runActionAfterVoice && !actionExecuted && c.onAction) {
                        c.onAction();
                        actionExecuted = true;
                    }
                    HangUpAndClosePhone();
                    return;
                }

                // Wait for the authentic Rockstar voice line to finish (or minimum 1.4s fallback if audio unavailable)
                if ((!stillSpeaking && elapsed >= 1400) || elapsed >= 28000) {
                    if (c.runActionAfterVoice && !actionExecuted && c.onAction) {
                        c.onAction();
                        actionExecuted = true;
                    }
                    callStage = 2;
                    callStageStartMs = now;
                }
            } else if (callStage == 2) {
                if (hangUpPressed || (now - callStageStartMs >= 450)) {
                    HangUpAndClosePhone();
                }
            }
            return;
        }

        if (menuOpen) return;

        bool appOpen = natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("appcontacts")) > 0;
        if (appOpen && !wasAppContactsOpen) {
            appContactsOpenedAtMs = now;
            contactsInjectedThisOpen = false;
            pendingSelHandle = 0;
            pendingSelFrame = -1;
            lastKnownSelection = 0;
            selFresh = false;
            scaleformHandle = natives::REQUEST_SCALEFORM_MOVIE("cellphone_ifruit");
            Log("appcontacts opened (sf=%d).", scaleformHandle);
        }
        wasAppContactsOpen = appOpen;

        if (!appOpen) {
            contactsInjectedThisOpen = false;
            pendingSelHandle = 0;
            pendingSelFrame = -1;
            return;
        }

        if (scaleformHandle == 0 || !natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) {
            scaleformHandle = natives::REQUEST_SCALEFORM_MOVIE("cellphone_ifruit");
            return;
        }

        if (!contactsInjectedThisOpen && (now - appContactsOpenedAtMs) >= kInjectDelayMs) {
            InjectAllContacts(scaleformHandle, contacts);
            contactsInjectedThisOpen = true;
            Log("Injected %zu contacts into cellphone_ifruit View 2 (rows 0..%zu).",
                contacts.size(), contacts.size() - 1);
        }

        if (!contactsInjectedThisOpen) return;

        // Suppress native appcontacts select so it never dials Story contacts or shows unavailable alerts
        natives::DISABLE_CONTROL_ACTION(0, 176, TRUE);
        natives::DISABLE_CONTROL_ACTION(2, 176, TRUE);

        PollSelectionAsync(scaleformHandle);

        if ((now - lastSelectTriggerMs) >= 400 &&
            (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) || natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 176))) {
            lastSelectTriggerMs = now;
            int sel = selFresh ? lastKnownSelection : QuerySelectionSync(scaleformHandle);
            Log("Contacts select pressed: sel=%d", sel);

            if (sel >= 0 && sel < static_cast<int>(contacts.size())) {
                natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("appcontacts");

                inCustomCall = true;
                isIncomingCall = false;
                ownPhoneRender = false;
                activeCallContactIdx = sel;
                callStage = 0;
                callStageStartMs = now;
                voiceStarted = false;
                actionExecuted = false;

                natives::TASK_USE_MOBILE_PHONE(natives::PLAYER_PED_ID(), TRUE);
                StopRingSound();
                ringSoundId = natives::GET_SOUND_ID();
                natives::PLAY_SOUND_FRONTEND(ringSoundId, "Dial_and_Remote_Ring", "Phone_SoundSet_Default", TRUE);
                RenderCallScreen(scaleformHandle, contacts[sel], "CELL_211"); // DIALING...
                Log("Dialing contact: %s (row %d)", contacts[sel].name.c_str(), sel);
                BackendClient::Instance().Emit("PHONE", "am_contact_requests", "OUTGOING_CALL", "DIALING", contacts[sel].name);
            }
        }
    }
};

} // namespace lso
