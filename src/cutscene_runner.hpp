#pragma once

#include "backend_client.hpp"
#include "natives.hpp"
#include "profile.hpp"
#include "session_host.hpp"
#include <string>

namespace lso {

// Offline Rockstar GTA Online Mocap Cutscene Runner (ZERO ROS / ZERO network required!)
// Plays real GTA Online intro & grand-opening cutscenes starring a faithful clone of your
// own Freemode character (head blend, hair, clothes) with full MLO interiors pinned.
class CutsceneRunner {
public:
    static const char* IntroCutsceneForProperty(const std::string& propId) {
        if (propId.rfind("nightclub_", 0) == 0) return "club_intro";
        if (propId.rfind("bunker_", 0) == 0)    return "bunk_int";
        if (propId.rfind("hangar_", 0) == 0)    return "hang_int";
        if (propId == "casino_main")            return "mpcas_int";
        if (propId.rfind("agency_", 0) == 0)    return "fix_agy_int1";
        if (propId == "car_meet")               return "tun_meet_int";
        if (propId == "garment_factory")        return "xm24_factory_int";
        if (propId.rfind("arcade_", 0) == 0)    return "hs3_arc_int";
        if (propId.rfind("salvage_", 0) == 0)   return "xm4_yard_int";
        if (propId.rfind("bail_", 0) == 0)      return "sum24_office_int";
        return nullptr;
    }

    static const char* SetupCompleteCutsceneForBusiness(const std::string& bizId) {
        if (bizId.rfind("nightclub_", 0) == 0) return "club_open";
        return nullptr;
    }

    static bool Play(const char* cutsceneName, PlayerProfile& profile, bool onceOnly = true) {
        if (!cutsceneName || !cutsceneName[0]) return false;
        if (onceOnly && profile.HasSeenCutscene(cutsceneName)) return false;

        ScopedBlockingWork blockingGuard;
        std::string cutStr(cutsceneName);
        const BackendCutsceneRow* bRow = WorldDataCache::Instance().FindCutscene(cutStr);

        bool isClubIntro = (cutStr == "club_intro" || cutStr == "CLUB_INTRO");
        bool isClubOpen  = (cutStr == "club_open"  || cutStr == "CLUB_OPEN");

        // Load & pin any extra interior MLO required by the cutscene (e.g. Nightclub basement)
        Interior extraInt = 0;
        std::string extraIplStr;
        float extraX = -1505.783f, extraY = -3012.587f, extraZ = -80.0f;
        std::vector<std::string> extraSets;
        if (bRow && !bRow->extraIpl.empty()) {
            extraIplStr = bRow->extraIpl;
            extraX = bRow->extraIntX; extraY = bRow->extraIntY; extraZ = bRow->extraIntZ;
            extraSets = bRow->extraSets;
        } else if (isClubIntro || isClubOpen) {
            extraIplStr = "ba_int_placement_ba_interior_1_dlc_int_02_ba_milo_";
            extraSets = {"Int02_ba_floor01", "Int02_ba_FanBlocker01", "Int02_ba_DeskPC", "Int02_ba_clutterstuff"};
        }
        if (!extraIplStr.empty()) {
            if (!natives::IS_IPL_ACTIVE(extraIplStr.c_str())) {
                natives::REQUEST_IPL(extraIplStr.c_str());
            }
            DWORD bStart = natives::GET_GAME_TIMER();
            while (extraInt == 0 && (natives::GET_GAME_TIMER() - bStart) < 1500) {
                extraInt = natives::GET_INTERIOR_AT_COORDS(extraX, extraY, extraZ);
                Wait(20);
            }
            if (extraInt != 0) {
                natives::PIN_INTERIOR_IN_MEMORY(extraInt);
                natives::CAP_INTERIOR(extraInt, FALSE);
                for (const auto& s : extraSets) natives::ENABLE_INTERIOR_PROP(extraInt, s.c_str());
                natives::REFRESH_INTERIOR(extraInt);
                DWORD rStart = natives::GET_GAME_TIMER();
                while (!natives::IS_INTERIOR_READY(extraInt) && (natives::GET_GAME_TIMER() - rStart) < 2000) {
                    Wait(20);
                }
                Log("Pinned extra MLO %d for %s.", extraInt, cutsceneName);
            }
        }

        const std::string reqName = (bRow && !bRow->cutsceneName.empty()) ? bRow->cutsceneName : cutStr;
        int64_t pbFlags = 0;
        if (bRow) {
            pbFlags = profile.appearance.female ? bRow->pbFemale : bRow->pbMale;
        } else if (isClubIntro) {
            pbFlags = 255 | (profile.appearance.female ? 512 : 256) |
                      1024 | 2048 | 4096 | 8192 | 16384 |
                      8388608 | 16777216 | 33554432 | 67108864;
        } else if (isClubOpen) {
            pbFlags = 31 | 32 | 16384 | 32768 | 65536;
        }

        Log("Requesting Rockstar GTAO cutscene: %s (pb=%lld)", reqName.c_str(), (long long)pbFlags);
        bool usedPlaybackList = false;
        if (pbFlags != 0) {
            natives::REQUEST_CUTSCENE_WITH_PLAYBACK_LIST(reqName.c_str(), static_cast<int>(pbFlags), 8);
            usedPlaybackList = true;
        } else {
            natives::REQUEST_CUTSCENE(reqName.c_str(), 8);
        }

        bool setStreamFlags = false;
        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::HAS_CUTSCENE_LOADED() && (natives::GET_GAME_TIMER() - start) < 4500) {
            if (!setStreamFlags && natives::CAN_REQUEST_ASSETS_FOR_CUTSCENE_ENTITY()) {
                natives::SET_CUTSCENE_ENTITY_STREAMING_FLAGS("MP_1", 0, 1);
                setStreamFlags = true;
            }
            Wait(0);
        }
        if (!natives::HAS_CUTSCENE_LOADED() && usedPlaybackList) {
            Log("Playback-list request timed out for '%s'; retrying standard REQUEST_CUTSCENE.", reqName.c_str());
            natives::REMOVE_CUTSCENE();
            Wait(0);
            natives::REQUEST_CUTSCENE(reqName.c_str(), 8);
            setStreamFlags = false;
            start = natives::GET_GAME_TIMER();
            while (!natives::HAS_CUTSCENE_LOADED() && (natives::GET_GAME_TIMER() - start) < 4500) {
                if (!setStreamFlags && natives::CAN_REQUEST_ASSETS_FOR_CUTSCENE_ENTITY()) {
                    natives::SET_CUTSCENE_ENTITY_STREAMING_FLAGS("MP_1", 0, 1);
                    setStreamFlags = true;
                }
                Wait(0);
            }
        }
        if (!natives::HAS_CUTSCENE_LOADED()) {
            Log("WARN: Cutscene '%s' did not load within timeout; skipping cleanly.", reqName.c_str());
            BackendClient::Instance().Miss("cutscene_runner", reqName, "HAS_CUTSCENE_LOADED timed out");
            natives::REMOVE_CUTSCENE();
            if (extraInt != 0) natives::UNPIN_INTERIOR(extraInt);
            return false;
        }

        Ped playerPed = natives::PLAYER_PED_ID();
        Ped cutClone = natives::CLONE_PED(playerPed, 0.0f, FALSE, TRUE);
        Ped regPed = (cutClone != 0 && natives::DOES_ENTITY_EXIST(cutClone)) ? cutClone : playerPed;
        if (cutClone != 0 && natives::DOES_ENTITY_EXIST(cutClone)) {
            natives::SET_ENTITY_AS_MISSION_ENTITY(cutClone, TRUE, TRUE);
            DWORD stStart = natives::GET_GAME_TIMER();
            while (natives::GET_NUMBER_OF_STREAMING_REQUESTS() > 0 && (natives::GET_GAME_TIMER() - stStart) < 1200) {
                Wait(0);
            }
        }

        if (!setStreamFlags) {
            natives::SET_CUTSCENE_ENTITY_STREAMING_FLAGS("MP_1", 0, 1);
        }
        natives::REGISTER_ENTITY_FOR_CUTSCENE(regPed, "MP_1", 0, 0, 64);
        natives::SET_CUTSCENE_PED_COMPONENT_VARIATION_FROM_PED("MP_1", playerPed, 0);
        if (bRow) {
            for (const auto& sec : bRow->secondaryEntities) {
                natives::REGISTER_ENTITY_FOR_CUTSCENE(0, sec.c_str(), 3, 0, 64);
            }
        }
        if (regPed != playerPed) {
            natives::SET_ENTITY_VISIBLE(playerPed, FALSE, FALSE);
        }

        natives::SET_CUTSCENE_FADE_VALUES(FALSE, FALSE, FALSE, FALSE);
        natives::DO_SCREEN_FADE_IN(400);
        natives::START_CUTSCENE(0);
        if (bRow && bRow->useOrigin) {
            natives::SET_CUTSCENE_ORIGIN(bRow->originX, bRow->originY, bRow->originZ, bRow->originH, -1);
        }

        DWORD playStart = natives::GET_GAME_TIMER();
        while (!natives::IS_CUTSCENE_PLAYING() && (natives::GET_GAME_TIMER() - playStart) < 3500) {
            if (natives::IS_SCREEN_FADED_OUT()) natives::DO_SCREEN_FADE_IN(300);
            Wait(0);
        }

        if (!natives::IS_CUTSCENE_PLAYING()) {
            Log("WARN: Cutscene '%s' failed to start playing within 3.5s; aborting cleanly.", reqName.c_str());
            natives::STOP_CUTSCENE_IMMEDIATELY();
            natives::REMOVE_CUTSCENE();
            if (cutClone != 0 && natives::DOES_ENTITY_EXIST(cutClone)) {
                natives::DELETE_PED(&cutClone);
            }
            natives::SET_ENTITY_VISIBLE(playerPed, TRUE, FALSE);
            if (extraInt != 0) natives::UNPIN_INTERIOR(extraInt);
            natives::DO_SCREEN_FADE_IN(300);
            return false;
        }

        int totalDur = natives::GET_CUTSCENE_TOTAL_DURATION();
        Log("Playing Rockstar cutscene: %s (duration=%dms, press A/B/Enter/Space to skip)", reqName.c_str(), totalDur);
        BackendClient::Instance().Emit("CUTSCENE", isClubIntro || isClubOpen ? "am_mp_nightclub" : "freemode",
                                       reqName, "PLAYING", "durationMs=" + std::to_string(totalDur));

        while (natives::IS_CUTSCENE_ACTIVE()) {
            if ((natives::GET_GAME_TIMER() - playStart) > 1200) {
                bool skip = (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 201) != FALSE) ||
                            (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE) ||
                            (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 202) != FALSE) ||
                            (natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 22)  != FALSE) ||
                            (natives::IS_CONTROL_JUST_PRESSED(2, 201) != FALSE) ||
                            (natives::IS_CONTROL_JUST_PRESSED(0, 22)  != FALSE);
                if (skip) {
                    Log("User skipped Rockstar cutscene: %s at %dms", cutsceneName, natives::GET_CUTSCENE_TIME());
                    natives::STOP_CUTSCENE_IMMEDIATELY();
                    break;
                }
            }

            if ((natives::GET_GAME_TIMER() - playStart) > 420000) {
                natives::STOP_CUTSCENE_IMMEDIATELY();
                break;
            }
            Wait(0);
        }

        natives::REMOVE_CUTSCENE();
        if (cutClone != 0 && natives::DOES_ENTITY_EXIST(cutClone)) {
            natives::DELETE_PED(&cutClone);
        }
        natives::SET_ENTITY_VISIBLE(playerPed, TRUE, FALSE);
        if (extraInt != 0) {
            natives::UNPIN_INTERIOR(extraInt);
        }
        if (!extraIplStr.empty() && natives::IS_IPL_ACTIVE(extraIplStr.c_str())) {
            natives::REMOVE_IPL(extraIplStr.c_str());
        }
        natives::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);
        natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), TRUE, 0);
        natives::FREEZE_ENTITY_POSITION(natives::PLAYER_PED_ID(), FALSE);
        natives::DO_SCREEN_FADE_IN(400);

        if (onceOnly) {
            profile.MarkCutsceneSeen(cutsceneName);
            ProfileStore::Save(profile);
        }
        Log("Finished Rockstar cutscene: %s", cutsceneName);
        BackendClient::Instance().Emit("CUTSCENE", isClubIntro || isClubOpen ? "am_mp_nightclub" : "freemode",
                                       cutsceneName, "FINISHED", "clean exit");
        return true;
    }
};

} // namespace lso
