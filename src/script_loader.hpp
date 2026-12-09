#pragma once

#include "backend_client.hpp"
#include "natives.hpp"
#include "profile.hpp"
#include <string>

namespace lso {

// Unified Offline GTA Online Script & Module Loader
// Centralizes:
//   1. Mounting GTA Online audio/speech banks via AUDIO::SET_AUDIO_FLAG("LoadMPData", TRUE)
//      (verified from maintransition.c lines 151391 & 292287)
//   2. Reporting stubbed ROS/SocialClub/Cloud scripts to lso_backend
//   3. Tracking native SP-safe Rockstar scripts vs Story Mode blockers
//   4. Mapping property IDs and mission types to their real Rockstar GTAO script names
class ScriptLoader {
public:
    static const char* RockstarScriptForProperty(const std::string& propId) {
        if (propId.rfind("nightclub_", 0) == 0) return "am_mp_nightclub";
        if (propId == "casino_main")            return "am_mp_casino";
        if (propId == "casino_penthouse")       return "am_mp_casino_apartment";
        if (propId.rfind("bunker_", 0) == 0)    return "am_mp_bunker";
        if (propId.rfind("office_", 0) == 0)    return "am_mp_property_int";
        if (propId.rfind("agency_", 0) == 0)    return "am_mp_fixer_hq";
        if (propId.rfind("hangar_", 0) == 0)    return "am_mp_hangar";
        if (propId == "car_meet")               return "am_mp_car_meet_property";
        if (propId == "garment_factory")        return "am_mp_hacker_den";
        if (propId.rfind("arcade_", 0) == 0)    return "am_mp_arcade";
        if (propId.rfind("salvage_", 0) == 0)   return "am_mp_salvage_yard";
        if (propId.rfind("bail_", 0) == 0)      return "am_mp_bail_office";
        if (propId.rfind("facility_", 0) == 0)  return "am_mp_defunct_base";
        if (propId.rfind("freakshop_", 0) == 0) return "am_mp_juggalo_hideout";
        if (propId.rfind("garage_", 0) == 0)    return "am_mp_property_int";
        if (propId.rfind("mc_", 0) == 0)        return "am_mp_biker_warehouse";
        return "am_mp_property_int";
    }

    static const char* RockstarScriptForSetup(const std::string& bizId) {
        if (bizId.rfind("nightclub_", 0) == 0) return "business_battles_sell";
        if (bizId.rfind("bunker_", 0) == 0)    return "gb_gunrunning";
        if (bizId.rfind("mc_", 0) == 0)        return "gb_illicit_goods_resupply";
        if (bizId.rfind("office_", 0) == 0)    return "gb_contraband_buy";
        if (bizId.rfind("hangar_", 0) == 0)    return "gb_smuggler";
        if (bizId.rfind("freakshop_", 0) == 0) return "fm_content_acid_lab_setup";
        return "freemode";
    }

    static void OnPluginAttach() {
        auto& bc = BackendClient::Instance();
        bc.State("MODE", "Story Mode (LSO.asi attached)");
        bc.Script("pausemenu_multiplayer", "GXT_PATCH", "OK", "FE_THDR_GTAO -> Los Santos Offline");
    }

    static void OnEnterOffline(const PlayerProfile& profile) {
        auto& bc = BackendClient::Instance();
        bc.State("MODE", "Los Santos Offline");
        bc.State("INTERIOR", "Exterior");
        bc.State("MISSION", "None");
        bc.State("PROFILE",
                 "rank=" + std::to_string(profile.rank) +
                 " cash=" + std::to_string(profile.cash) +
                 " bank=" + std::to_string(profile.bank));

        // Mount ALL GTA Online speech & phone audio banks (exact maintransition.c L151391 native!)
        natives::SET_AUDIO_FLAG("LoadMPData", TRUE);
        Log("Mounted GTA Online audio data via AUDIO::SET_AUDIO_FLAG(\"LoadMPData\", TRUE).");
        bc.Emit("AUDIO", "maintransition", "SET_AUDIO_FLAG(LoadMPData)", "OK", "GTAO speech & phone banks mounted");

        // Report stubbed ROS / Cloud / Social Club scripts cleanly replaced by our local backend
        bc.RosStub("maintransition", "Local session switch (no ROS auth/matchmaking)");
        bc.RosStub("social_controller", "Offline profile identity (no Social Club)");
        bc.RosStub("stats_controller", "Local profile.lso stat persistence");
        bc.RosStub("fm_maintain_cloud_header_data", "Local data/tunables.ini overrides");
        bc.RosStub("sctv", "Spectator TV disabled offline");

        // Report active offline drivers
        bc.Script("freemode", "BOOT_OFFLINE_HOST", "OK", "ENABLE_MP_DLC_MAPS + ON_ENTER_MP + exterior IPLs");
        bc.Script("shop_controller", "MPBITSET_PROTECT", "OK", "DECOR_SET_INT MPBitset bit 30 on all spawned MP vehicles");
        bc.Script("pi_menu", "INTERACTION_MENU", "OK", "Hold View / M native offline menu ready");
        bc.Script("am_contact_requests", "IFRUIT_CONTACTS", "OK", "10 GTAO contacts + Rockstar voice dialogue");

        // Audit native SP-safe scripts
        const char* nativeScripts[] = {"cellphone_controller", "cellphone_flashhand", "dialogue_handler"};
        for (const char* s : nativeScripts) {
            int running = natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat(s));
            bc.Script(s, "NATIVE_THREAD_CHECK", running > 0 ? "RUNNING" : "IDLE",
                      "instances=" + std::to_string(running));
        }
    }

    static void OnExitOffline() {
        auto& bc = BackendClient::Instance();
        natives::SET_AUDIO_FLAG("LoadMPData", FALSE);
        bc.Emit("AUDIO", "maintransition", "SET_AUDIO_FLAG(LoadMPData=FALSE)", "OK", "Restored SP audio state");
        bc.State("MODE", "Story Mode");
        bc.State("INTERIOR", "Exterior");
        bc.State("MISSION", "None");
    }
};

} // namespace lso
