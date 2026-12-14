#pragma once

#include "natives.hpp"
#include "session_host.hpp"
#include <cmath>
#include <string>
#include <vector>

namespace lso {

// Offline Replacements for Rockstar's ROS-dependent am_mp_* Interior & Exterior Runners
// Brings Diamond Casino Floor (Podium Car + Lucky Wheel + Dealers + Guests + Audio),
// Nightclub (Dancing Crowd + DJ + Exterior Velvet-Rope Line + Club Bass),
// LS Car Meet (Tuner Car Show + Mechanics + Music), MC Biker Drug Houses (Lab Workers + Audio),
// Bunker, CEO Office, Agency, Hangar, and Garment Factory to life without ROS!
class InteriorRunners {
public:
    std::string activeInteriorId;
    std::vector<Ped> interiorPeds;
    std::vector<Vehicle> interiorVehs;

    // Casino Podium rotating car & Lucky Wheel state
    Vehicle casinoPodiumCar = 0;
    float podiumHeading = 0.0f;
    DWORD lastWheelSpinMs = 0;
    bool wheelSpunOnce = false;

    // Exterior Nightclub crowd (streamed only when player is near Vinewood Nightclub)
    std::vector<Ped> exteriorNightclubPeds;
    bool exteriorNightclubActive = false;

    // Interactive interior action requests handled by LsoScriptMain
    bool openCharCreatorRequested = false;
    bool openHeistMenuRequested = false;
    bool enterGarageRequested = false;
    DWORD lastInteractionMs = 0;
    DWORD stonedUntilMs = 0;

    static void SetEmitters(const char* const* list, size_t count, bool enabled, const char* station = nullptr) {
        for (size_t i = 0; i < count; ++i) {
            natives::SET_STATIC_EMITTER_ENABLED(list[i], enabled ? TRUE : FALSE);
            if (enabled && station) {
                natives::SET_EMITTER_RADIO_STATION(list[i], station);
            }
        }
    }

    static void SetAllInteriorAudioOff() {
        static const char* kClub[] = {
            "se_ba_dlc_int_01_main_area", "se_ba_dlc_int_01_main_area_2",
            "se_ba_dlc_int_01_entry_hall", "se_ba_dlc_int_01_bogs",
            "se_ba_dlc_int_01_bars", "se_ba_dlc_int_01_rear_l_corridor"
        };
        static const char* kCasino[] = {
            "se_vw_dlc_casino_main_rm_gamingfloor_01_bar_radio",
            "se_vw_dlc_casino_main_rm_lounge_01_radio",
            "se_vw_dlc_casino_main_rm_reception_radio"
        };
        static const char* kCarMeet[] = {
            "se_tr_tuner_car_meet_meet_rm_music_00",
            "se_tr_tuner_car_meet_meet_rm_music_02",
            "se_tr_tuner_car_meet_main_rm_vehicle_noise_01",
            "dlc_tuner_meet_building_music"
        };
        static const char* kBunker[] = {
            "se_dlc_gr_bunker_radio_01", "se_dlc_gr_bunker_radio_02",
            "se_dlc_gr_bunker_radio_03", "se_dlc_gr_bunker_radio_04"
        };
        static const char* kBiker[] = {
            "se_dlc_biker_weed_warehouse_radio",
            "se_dlc_biker_cash_warehouse_radio",
            "se_bkr_biker_dlc_int_01_bar"
        };
        SetEmitters(kClub, 6, false);
        SetEmitters(kCasino, 3, false);
        SetEmitters(kCarMeet, 4, false);
        SetEmitters(kBunker, 4, false);
        SetEmitters(kBiker, 3, false);
    }

    Ped SpawnLivingPed(const char* modelName, float x, float y, float z, float heading,
                       const char* scenario, std::vector<Ped>& bucket) {
        Hash m = Joaat(modelName);
        if (!natives::LoadModel(m, 1800)) return 0;
        Ped p = natives::CREATE_PED(26, m, x, y, z, heading, FALSE, FALSE);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
        if (natives::DOES_ENTITY_EXIST(p)) {
            natives::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
            natives::SET_ENTITY_INVINCIBLE(p, TRUE);
            natives::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
            natives::SET_PED_CAN_BE_TARGETTED(p, FALSE);
            if (scenario && scenario[0]) {
                natives::TASK_START_SCENARIO_IN_PLACE(p, scenario, 0, TRUE);
            }
            bucket.push_back(p);
        }
        return p;
    }

    Vehicle SpawnDisplayVehicle(const char* modelName, float x, float y, float z, float heading,
                                int c1, int c2, bool freeze = true) {
        Hash m = Joaat(modelName);
        if (!natives::IS_MODEL_IN_CDIMAGE(m)) m = Joaat("elegy2");
        if (!natives::LoadModel(m, 1800)) return 0;
        Vehicle v = natives::CREATE_VEHICLE(m, x, y, z, heading, FALSE, FALSE);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
        if (natives::DOES_ENTITY_EXIST(v)) {
            natives::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
            natives::SET_VEHICLE_ON_GROUND_PROPERLY(v);
            natives::SET_VEHICLE_COLOURS(v, c1, c2);
            natives::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
            natives::SET_VEHICLE_DOORS_LOCKED(v, 2); // Display car
            natives::SET_ENTITY_INVINCIBLE(v, TRUE);
            if (freeze) natives::FREEZE_ENTITY_POSITION(v, TRUE);
            interiorVehs.push_back(v);
        }
        return v;
    }

    void ClearInterior() {
        for (Ped& p : interiorPeds) {
            if (natives::DOES_ENTITY_EXIST(p)) natives::DELETE_PED(&p);
        }
        interiorPeds.clear();
        for (Vehicle& v : interiorVehs) {
            if (natives::DOES_ENTITY_EXIST(v)) natives::DELETE_VEHICLE(&v);
        }
        interiorVehs.clear();
        casinoPodiumCar = 0;
        activeInteriorId.clear();
        SetAllInteriorAudioOff();
        if (stonedUntilMs != 0) {
            stonedUntilMs = 0;
            natives::CLEAR_TIMECYCLE_MODIFIER();
            natives::SET_PED_IS_DRUNK(natives::PLAYER_PED_ID(), FALSE);
        }
    }

    void ClearExteriorNightclub() {
        for (Ped& p : exteriorNightclubPeds) {
            if (natives::DOES_ENTITY_EXIST(p)) natives::DELETE_PED(&p);
        }
        exteriorNightclubPeds.clear();
        natives::SET_STATIC_EMITTER_ENABLED("se_ba_dlc_club_exterior", FALSE);
        exteriorNightclubActive = false;
    }

    void ActivateInterior(const PropertyDef& def, bool staged) {
        ClearInterior();
        activeInteriorId = def.id;

        if (def.businessType == "nightclub" && staged) {
            static const char* kClub[] = {
                "se_ba_dlc_int_01_main_area", "se_ba_dlc_int_01_main_area_2",
                "se_ba_dlc_int_01_entry_hall", "se_ba_dlc_int_01_bogs",
                "se_ba_dlc_int_01_bars", "se_ba_dlc_int_01_rear_l_corridor"
            };
            SetEmitters(kClub, 6, true, "RADIO_22_DLC_BATTLE_MIX1_RADIO");

            // VIP / Staff / DJ
            SpawnLivingPed("ig_tonyprince",      -1567.2f, -3010.5f, -74.4f, 195.0f, "WORLD_HUMAN_STAND_MOBILE", interiorPeds);
            SpawnLivingPed("s_m_m_bouncer_01",   -1571.2f, -3012.8f, -74.4f, 145.0f, "WORLD_HUMAN_GUARD_STAND", interiorPeds);
            SpawnLivingPed("s_f_y_bartender_01", -1577.8f, -3016.2f, -74.4f,  90.0f, "WORLD_HUMAN_STAND_IMPATIENT", interiorPeds);
            SpawnLivingPed("ig_sol",             -1602.9f, -3012.6f, -77.8f, 270.0f, "WORLD_HUMAN_PARTYING", interiorPeds);

            // Animated dancing crowd across the main Nightclub dance floor
            static const struct { const char* m; float x, y, z, h; } kDancers[] = {
                {"a_f_y_clubcust_01", -1596.5f, -3011.2f, -79.0f,  90.0f},
                {"a_m_y_clubcust_01", -1597.8f, -3013.4f, -79.0f,  85.0f},
                {"a_f_y_clubcust_02", -1595.4f, -3014.6f, -79.0f,  95.0f},
                {"a_m_y_clubcust_02", -1599.2f, -3011.8f, -79.0f,  80.0f},
                {"a_f_y_clubcust_03", -1598.6f, -3015.0f, -79.0f, 100.0f},
                {"a_m_y_clubcust_03", -1594.0f, -3012.5f, -79.0f,  90.0f},
                {"a_f_y_vinewood_01", -1596.0f, -3009.4f, -79.0f, 110.0f},
                {"a_m_y_vinewood_02", -1593.5f, -3015.2f, -79.0f,  75.0f},
            };
            for (const auto& d : kDancers) {
                SpawnLivingPed(d.m, d.x, d.y, d.z, d.h, "WORLD_HUMAN_PARTYING", interiorPeds);
            }
            Log("Nightclub Runner active: %zu NPCs + 6 club audio emitters.", interiorPeds.size());
        } else if (def.id == "casino_main") {
            static const char* kCasino[] = {
                "se_vw_dlc_casino_main_rm_gamingfloor_01_bar_radio",
                "se_vw_dlc_casino_main_rm_lounge_01_radio",
                "se_vw_dlc_casino_main_rm_reception_radio"
            };
            SetEmitters(kCasino, 3, true, "RADIO_14_DANCE_02");

            // Rotating Podium Supercar on the Diamond Casino Podium
            podiumHeading = 0.0f;
            casinoPodiumCar = SpawnDisplayVehicle("krieger", 1100.0f, 220.0f, -48.99f, 0.0f, 28, 111, true);

            // Casino Reception, Dealers, Guests, Cocktail Staff & Security
            static const struct { const char* m; float x, y, z, h; const char* sc; } kCasinoNpcs[] = {
                {"u_f_m_casinocash_01", 1087.6f, 221.1f, -49.2f, 180.0f, "WORLD_HUMAN_STAND_IMPATIENT"},
                {"s_m_y_casino_01",     1115.6f, 227.5f, -49.4f, 210.0f, "WORLD_HUMAN_STAND_IMPATIENT"},
                {"s_f_y_casino_01",     1144.8f, 268.2f, -51.8f, 135.0f, "WORLD_HUMAN_STAND_IMPATIENT"},
                {"s_m_m_highsec_01",    1095.5f, 211.0f, -49.0f, 220.0f, "WORLD_HUMAN_GUARD_STAND"},
                {"a_f_y_bevhills_02",   1107.2f, 226.4f, -49.4f,  60.0f, "WORLD_HUMAN_DRINKING"},
                {"a_m_y_bevhills_01",   1105.0f, 228.5f, -49.4f, 140.0f, "WORLD_HUMAN_HANG_OUT_STREET"},
                {"a_f_y_vinewood_02",   1112.5f, 216.2f, -49.4f, 300.0f, "WORLD_HUMAN_STAND_MOBILE"},
                {"a_m_m_business_01",   1118.2f, 212.5f, -49.4f, 260.0f, "WORLD_HUMAN_DRINKING"},
            };
            for (const auto& n : kCasinoNpcs) {
                SpawnLivingPed(n.m, n.x, n.y, n.z, n.h, n.sc, interiorPeds);
            }
            Log("Diamond Casino Runner active: Podium Car + Lucky Wheel + %zu NPCs.", interiorPeds.size());
        } else if (def.id == "car_meet") {
            static const char* kCarMeet[] = {
                "se_tr_tuner_car_meet_meet_rm_music_00",
                "se_tr_tuner_car_meet_meet_rm_music_02",
                "se_tr_tuner_car_meet_main_rm_vehicle_noise_01",
                "dlc_tuner_meet_building_music"
            };
            SetEmitters(kCarMeet, 4, true, "RADIO_36_AUDIOPLAYER");

            // Custom Tuner Showcase Cars lined up inside the LS Car Meet
            static const struct { const char* m; float x, y, z, h; int c1, c2; } kShowCars[] = {
                {"jester4", -2016.0f, 1110.0f, -25.36f,  90.0f,  28,  0},
                {"euros",   -2016.0f, 1116.0f, -25.36f,  90.0f,  64, 12},
                {"calico",  -2016.0f, 1122.0f, -25.36f,  90.0f, 111, 27},
                {"comet6",  -2026.0f, 1110.0f, -25.36f, 270.0f,  89,  0},
                {"zr350",   -2026.0f, 1116.0f, -25.36f, 270.0f,  53, 12},
                {"vectre",  -2026.0f, 1122.0f, -25.36f, 270.0f,  73,  0},
            };
            for (const auto& c : kShowCars) {
                SpawnDisplayVehicle(c.m, c.x, c.y, c.z, c.h, c.c1, c.c2, true);
            }
            SpawnLivingPed("s_m_y_xmech_02",    -2012.0f, 1112.0f, -25.36f, 100.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
            SpawnLivingPed("a_m_y_stlat_01",    -2012.5f, 1118.0f, -25.36f,  85.0f, "WORLD_HUMAN_HANG_OUT_STREET", interiorPeds);
            SpawnLivingPed("a_f_y_hipster_02",  -2022.0f, 1112.5f, -25.36f, 260.0f, "WORLD_HUMAN_STAND_MOBILE", interiorPeds);
            SpawnLivingPed("a_m_y_hipster_01",  -2022.5f, 1119.0f, -25.36f, 275.0f, "WORLD_HUMAN_SMOKING", interiorPeds);
            Log("LS Car Meet Runner active: %zu showcase cars + %zu NPCs.", interiorVehs.size(), interiorPeds.size());
        } else if ((def.businessType == "mc_cocaine" || def.businessType == "mc_meth" ||
                    def.businessType == "mc_weed" || def.businessType == "mc_cash" ||
                    def.businessType == "mc_forgery") && staged) {
            static const char* kBiker[] = {
                "se_dlc_biker_weed_warehouse_radio",
                "se_dlc_biker_cash_warehouse_radio",
                "se_bkr_biker_dlc_int_01_bar"
            };
            SetEmitters(kBiker, 3, true, "RADIO_01_CLASS_ROCK");

            const char* workerModel = (def.businessType == "mc_meth") ? "s_m_y_factory_01"
                                    : (def.businessType == "mc_weed") ? "a_m_y_hipster_02"
                                                                      : "mp_f_cocaine_01";
            SpawnLivingPed(workerModel,        def.interiorSpawnPos.x + 3.2f, def.interiorSpawnPos.y - 3.5f, def.interiorSpawnPos.z, 180.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
            SpawnLivingPed(workerModel,        def.interiorSpawnPos.x - 2.5f, def.interiorSpawnPos.y - 5.2f, def.interiorSpawnPos.z,  90.0f, "WORLD_HUMAN_JANITOR", interiorPeds);
            SpawnLivingPed("g_m_y_lost_01",    def.interiorSpawnPos.x + 1.8f, def.interiorSpawnPos.y - 1.8f, def.interiorSpawnPos.z, 210.0f, "WORLD_HUMAN_GUARD_STAND", interiorPeds);
            SpawnLivingPed("g_m_y_lost_02",    def.interiorSpawnPos.x - 1.8f, def.interiorSpawnPos.y - 2.2f, def.interiorSpawnPos.z, 150.0f, "WORLD_HUMAN_SMOKING", interiorPeds);
            Log("MC Drug House Runner active (%s): %zu workers & guards.", def.id.c_str(), interiorPeds.size());
        } else if (def.businessType == "bunker" && staged) {
            static const char* kBunker[] = {
                "se_dlc_gr_bunker_radio_01", "se_dlc_gr_bunker_radio_02",
                "se_dlc_gr_bunker_radio_03", "se_dlc_gr_bunker_radio_04"
            };
            SetEmitters(kBunker, 4, true, "RADIO_04_PUNK");
            SpawnLivingPed("s_m_m_scientist_01", def.interiorSpawnPos.x + 2.5f, def.interiorSpawnPos.y + 5.0f, def.interiorSpawnPos.z, 180.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
            SpawnLivingPed("s_m_y_ammucity_01",  def.interiorSpawnPos.x + 0.5f, def.interiorSpawnPos.y + 7.5f, def.interiorSpawnPos.z, 160.0f, "WORLD_HUMAN_WELDING", interiorPeds);
            SpawnLivingPed("s_m_m_armoured_01",  def.interiorSpawnPos.x - 2.6f, def.interiorSpawnPos.y + 4.2f, def.interiorSpawnPos.z, 165.0f, "WORLD_HUMAN_GUARD_STAND", interiorPeds);
        } else if (def.businessType == "office" && staged) {
            SpawnLivingPed("a_f_y_business_02",  def.interiorSpawnPos.x + 1.8f, def.interiorSpawnPos.y + 4.0f, def.interiorSpawnPos.z, 190.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
            SpawnLivingPed("s_m_m_highsec_01",   def.interiorSpawnPos.x - 2.0f, def.interiorSpawnPos.y + 2.5f, def.interiorSpawnPos.z, 170.0f, "WORLD_HUMAN_GUARD_STAND", interiorPeds);
        } else if (def.businessType == "agency" && staged) {
            SpawnLivingPed("a_f_y_business_04",  def.interiorSpawnPos.x + 2.0f, def.interiorSpawnPos.y + 3.0f, def.interiorSpawnPos.z, 180.0f, "WORLD_HUMAN_STAND_MOBILE", interiorPeds);
            SpawnLivingPed("s_m_m_highsec_02",   def.interiorSpawnPos.x - 2.2f, def.interiorSpawnPos.y + 2.2f, def.interiorSpawnPos.z, 165.0f, "WORLD_HUMAN_GUARD_STAND", interiorPeds);
        } else if (def.businessType == "hangar" && staged) {
            SpawnLivingPed("s_m_y_xmech_02",     def.interiorSpawnPos.x + 2.8f, def.interiorSpawnPos.y + 5.5f, def.interiorSpawnPos.z, 180.0f, "WORLD_HUMAN_WELDING", interiorPeds);
            SpawnLivingPed("s_m_y_airworker",    def.interiorSpawnPos.x - 3.0f, def.interiorSpawnPos.y + 6.0f, def.interiorSpawnPos.z, 160.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
        } else if ((def.businessType == "garment" || def.businessType == "arcade" ||
                    def.businessType == "salvage" || def.businessType == "bail" ||
                    def.businessType == "facility" || def.businessType == "freakshop") && staged) {
            SpawnLivingPed("s_m_m_armoured_01",  def.interiorSpawnPos.x + 2.0f, def.interiorSpawnPos.y + 3.2f, def.interiorSpawnPos.z, 180.0f, "WORLD_HUMAN_CLIPBOARD", interiorPeds);
            SpawnLivingPed("s_m_y_xmech_02",     def.interiorSpawnPos.x - 2.2f, def.interiorSpawnPos.y + 3.0f, def.interiorSpawnPos.z, 155.0f, "WORLD_HUMAN_STAND_MOBILE", interiorPeds);
        }
    }

    void SpinCasinoLuckyWheel(SessionHost& host) {
        DWORD now = natives::GET_GAME_TIMER();
        if (wheelSpunOnce && (now - lastWheelSpinMs) < 900000) { // 15-min cooldown
            DWORD remSec = (900000 - (now - lastWheelSpinMs)) / 1000;
            natives::Notify("~y~Lucky Wheel:~s~ Come back in " + std::to_string(remSec / 60 + 1) + " min for your next spin.");
            return;
        }
        wheelSpunOnce = true;
        lastWheelSpinMs = now;
        natives::PLAY_SOUND_FRONTEND(-1, "SPIN_START", "DLC_VW_CASINO_LUCKY_WHEEL_SOUNDS", TRUE);

        int roll = static_cast<int>((now / 13) % 10);
        if (roll == 0) {
            // Jackpot: Free Podium Supercar!
            GarageVehicle gv;
            gv.label = "Benefactor Krieger (Podium)";
            gv.modelHash = Joaat("krieger");
            gv.plate = "DIAMOND";
            gv.primaryColor = 28;
            gv.secondaryColor = 111;
            host.profile.garage.push_back(gv);
            host.dirty = true;
            host.SaveNow();
            natives::PLAY_SOUND_FRONTEND(-1, "WIN", "HUD_AWARDS", TRUE);
            natives::Notify("~g~LUCKY WHEEL JACKPOT!~s~ You won the ~b~Benefactor Krieger~s~! Delivered to your 10-Car Garage.");
        } else if (roll <= 4) {
            int64_t prize = (roll == 1) ? 100000 : 50000;
            host.GrantReward(prize, 500, "Lucky Wheel Cash Prize", true);
        } else {
            int64_t rpPrize = (roll <= 7) ? 5000 : 10000;
            host.GrantReward(10000, rpPrize, "Lucky Wheel RP Prize", true);
        }
    }

    void Tick(SessionHost& host, const std::string& currentInteriorPropId, bool inOfflineMode) {
        if (!inOfflineMode) {
            if (!activeInteriorId.empty()) ClearInterior();
            if (exteriorNightclubActive) ClearExteriorNightclub();
            return;
        }

        // 1. Inside Casino Main Floor: rotate Podium Car smoothly + interactive Lucky Wheel
        if (currentInteriorPropId == "casino_main") {
            if (casinoPodiumCar != 0 && natives::DOES_ENTITY_EXIST(casinoPodiumCar)) {
                podiumHeading = std::fmod(podiumHeading + 0.35f, 360.0f);
                natives::SET_ENTITY_HEADING(casinoPodiumCar, podiumHeading);
            }
            Ped ped = natives::PLAYER_PED_ID();
            Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);
            Vector3 wheelPos(1111.05f, 229.85f, -49.64f);
            float d = natives::Distance3D(pPos, wheelPos);
            if (d < 22.0f) {
                natives::DRAW_MARKER(1, wheelPos.x, wheelPos.y, wheelPos.z - 0.9f,
                                     0, 0, 0, 0, 0, 0, 1.3f, 1.3f, 0.8f,
                                     245, 200, 50, 190, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            }
            if (d < 2.2f && !natives::IS_PAUSE_MENU_ACTIVE()) {
                natives::ShowHelp("Press ~INPUT_CONTEXT~ to spin the ~y~Lucky Wheel~s~.");
                if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                    SpinCasinoLuckyWheel(host);
                }
            }
        }

        // 2. Outdoors near ANY owned & open Nightclub: stream velvet-rope bouncer, clubgoers & muffled bass!
        if (currentInteriorPropId.empty()) {
            Ped ped = natives::PLAYER_PED_ID();
            Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);
            const PropertyDef* nearClub = nullptr;
            float nearDist = 1e9f;
            for (const auto& def : PropertyCatalog()) {
                if (def.businessType != "nightclub") continue;
                auto* nc = host.profile.FindBusiness(def.id);
                if (!nc || !nc->owned || !nc->setupComplete) continue;
                float d = natives::Distance3D(pPos, def.exteriorPos);
                if (d < nearDist) {
                    nearDist = d;
                    nearClub = &def;
                }
            }

            if (nearClub && nearDist < 55.0f && !exteriorNightclubActive) {
                exteriorNightclubActive = true;
                natives::SET_STATIC_EMITTER_ENABLED("se_ba_dlc_club_exterior", TRUE);
                natives::SET_EMITTER_RADIO_STATION("se_ba_dlc_club_exterior", "RADIO_22_DLC_BATTLE_MIX1_RADIO");
                Vector3 c = nearClub->exteriorPos;
                float h = nearClub->exteriorHeading;
                SpawnLivingPed("s_m_m_bouncer_01",  c.x - 1.4f, c.y - 0.2f, c.z, h, "WORLD_HUMAN_GUARD_STAND", exteriorNightclubPeds);
                SpawnLivingPed("a_f_y_clubcust_01", c.x + 1.5f, c.y - 2.2f, c.z, h + 180.0f, "WORLD_HUMAN_HANG_OUT_STREET", exteriorNightclubPeds);
                SpawnLivingPed("a_m_y_clubcust_01", c.x + 2.8f, c.y - 2.9f, c.z, h + 175.0f, "WORLD_HUMAN_STAND_MOBILE", exteriorNightclubPeds);
                SpawnLivingPed("a_f_y_clubcust_02", c.x + 4.0f, c.y - 3.6f, c.z, h + 170.0f, "WORLD_HUMAN_HANG_OUT_STREET", exteriorNightclubPeds);
            } else if (exteriorNightclubActive && (!nearClub || nearDist > 75.0f)) {
                ClearExteriorNightclub();
            }
        } else if (exteriorNightclubActive) {
            ClearExteriorNightclub();
        }

        if (stonedUntilMs != 0 && natives::GET_GAME_TIMER() >= stonedUntilMs) {
            stonedUntilMs = 0;
            natives::CLEAR_TIMECYCLE_MODIFIER();
            natives::SET_PED_IS_DRUNK(natives::PLAYER_PED_ID(), FALSE);
        }
        // 3. Place-by-place Interactive Interior & World Objects (from data/interactions.tsv)
        if (!natives::IS_PAUSE_MENU_ACTIVE()) {
            const auto& ints = WorldDataCache::Instance().interactions;
            std::string activeBizType;
            if (!currentInteriorPropId.empty()) {
                if (const auto* def = FindPropertyDef(currentInteriorPropId)) {
                    activeBizType = def->businessType;
                }
            }
            Ped ped = natives::PLAYER_PED_ID();
            Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);
            DWORD now = natives::GET_GAME_TIMER();
            bool ready = (now - lastInteractionMs) > 1200;

            for (const auto& r : ints) {
                bool match = false;
                if (!currentInteriorPropId.empty()) {
                    match = (r.scope == currentInteriorPropId || (!activeBizType.empty() && r.scope == activeBizType));
                } else {
                    match = (r.scope == "world");
                }
                if (!match) continue;

                Vector3 pos(r.x, r.y, r.z);
                float dx = pPos.x - pos.x;
                float dy = pPos.y - pos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - pos.z);
                if (dist2D > 25.0f || dz > 6.0f) continue;

                natives::DRAW_MARKER(1, pos.x, pos.y, pos.z - 0.95f, 0, 0, 0, 0, 0, 0,
                                     1.15f, 1.15f, 0.65f, 175, 95, 255, 170,
                                     FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                if (dist2D < r.radius && dz < 3.0f && ready) {
                    natives::ShowHelp(r.helpText);
                    if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                        lastInteractionMs = now;
                        ExecuteInteraction(host, currentInteriorPropId, r);
                        break;
                    }
                }
            }

            // 4. Physical 3D Prop Auto-Detection inside interiors (zero floating markers!)
            if (!currentInteriorPropId.empty() && ready) {
                static const struct {
                    const char* model;
                    const char* action;
                    const char* label;
                    const char* help;
                    int64_t rp;
                } kProps[] = {
                    {"prop_bong_01",            "bong_smoke",  "Bong",              "Press ~INPUT_CONTEXT~ to ~g~Hit the Bong~s~ (+25 RP).", 25},
                    {"p_whiskey_bottle_s",      "drink_heal",  "Bar & Drinks",      "Press ~INPUT_CONTEXT~ to grab a ~g~Drink~s~ (Full Health & Armor).", 25},
                    {"prop_whiskey_bottle",     "drink_heal",  "Bar & Drinks",      "Press ~INPUT_CONTEXT~ to grab a ~g~Drink~s~ (Full Health & Armor).", 25},
                    {"prop_wheatgrass",         "drink_heal",  "Green Juice",       "Press ~INPUT_CONTEXT~ to drink ~g~Green Juice~s~ (Full Health & Armor).", 25},
                    {"p_cs_bowl_01b_s",         "drink_heal",  "Green Juice",       "Press ~INPUT_CONTEXT~ to drink ~g~Green Juice~s~ (Full Health & Armor).", 25},
                    {"prop_tv_flat_01",         "tv_watch",    "Apartment TV",      "Press ~INPUT_CONTEXT~ to watch ~b~Weazel News / CNT~s~.", 10},
                    {"prop_tv_flat_02",         "tv_watch",    "Apartment TV",      "Press ~INPUT_CONTEXT~ to watch ~b~Weazel News / CNT~s~.", 10},
                    {"prop_tv_flat_michael",    "tv_watch",    "Apartment TV",      "Press ~INPUT_CONTEXT~ to watch ~b~Weazel News / CNT~s~.", 10},
                    {"v_res_tre_wardrobe",      "wardrobe",    "Wardrobe",          "Press ~INPUT_CONTEXT~ to open ~b~Wardrobe & Character Editor~s~.", 0},
                    {"apa_mp_h_str_avunitm_03", "tv_watch",    "Living Room TV",    "Press ~INPUT_CONTEXT~ to watch ~b~Weazel News / CNT~s~.", 10},
                };
                for (const auto& kp : kProps) {
                    Entity obj = natives::GET_CLOSEST_OBJECT_OF_TYPE(pPos.x, pPos.y, pPos.z, 2.3f, Joaat(kp.model), FALSE, FALSE, FALSE);
                    if (obj != 0 && natives::DOES_ENTITY_EXIST(obj)) {
                        Vector3 oPos = natives::GET_ENTITY_COORDS(obj, TRUE);
                        natives::DRAW_MARKER(2, oPos.x, oPos.y, oPos.z + 0.55f, 0,0,0, 180.0f,0,0,
                                             0.28f,0.28f,0.28f, 175,95,255,200, TRUE,TRUE,2,FALSE,nullptr,nullptr,FALSE);
                        natives::ShowHelp(kp.help);
                        if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                            lastInteractionMs = now;
                            BackendInteractionRow r;
                            r.action = kp.action;
                            r.label = kp.label;
                            r.rpReward = kp.rp;
                            ExecuteInteraction(host, currentInteriorPropId, r);
                            break;
                        }
                        break;
                    }
                }
            }
        }
    }

    static void PlayInteractionAnim(Ped ped, const char* dict, const char* anim, int durationMs = 2500) {
        natives::REQUEST_ANIM_DICT(dict);
        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::HAS_ANIM_DICT_LOADED(dict) && (natives::GET_GAME_TIMER() - start) < 250) {
            Wait(10);
        }
        if (natives::HAS_ANIM_DICT_LOADED(dict)) {
            natives::TASK_PLAY_ANIM(ped, dict, anim, 4.0f, -4.0f, durationMs, 49, 0.0f, FALSE, FALSE, FALSE);
        }
    }

    void ExecuteInteraction(SessionHost& host, const std::string& propId, const BackendInteractionRow& r) {
        Ped ped = natives::PLAYER_PED_ID();
        if (r.action == "wardrobe") {
            openCharCreatorRequested = true;
            return;
        }
        if (r.action == "heist_board") {
            openHeistMenuRequested = true;
            return;
        }
        if (r.action == "garage_enter") {
            enterGarageRequested = true;
            return;
        }
        if (r.action == "safe_collect") {
            if (!propId.empty()) {
                host.CollectSafeCash(propId);
            }
            return;
        }
        if (r.cashDelta < 0) {
            if (!host.SpendFunds(-r.cashDelta, r.label)) {
                natives::Notify("~r~Not enough funds~s~ for " + r.label + ".");
                return;
            }
        }
        if (r.action == "drink_heal" || r.action == "strip_drink") {
            PlayInteractionAnim(ped, "amb@world_human_drinking@beer@male@idle_a", "idle_a", 2400);
            natives::SET_ENTITY_HEALTH(ped, natives::GET_PED_MAX_HEALTH(ped));
            natives::SET_PED_ARMOUR(ped, 100);
            natives::RESET_PED_VISIBLE_DAMAGE(ped);
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~g~" + r.label + ":~s~ Health & Armor restored!");
        } else if (r.action == "shower") {
            PlayInteractionAnim(ped, "mp_safehouseshower@male@", "shower_idle_a", 2400);
            natives::SET_ENTITY_HEALTH(ped, natives::GET_PED_MAX_HEALTH(ped));
            natives::SET_PED_ARMOUR(ped, 100);
            natives::RESET_PED_VISIBLE_DAMAGE(ped);
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~b~" + r.label + ":~s~ Cleaned up, Health & Armor restored!");
        } else if (r.action == "bong_smoke") {
            PlayInteractionAnim(ped, "anim@safehouse@bong", "bong_stage1", 2800);
            natives::SET_TIMECYCLE_MODIFIER("stoned");
            natives::SET_PED_IS_DRUNK(ped, TRUE);
            natives::SHAKE_GAMEPLAY_CAM("DRUNK_SHAKE", 0.55f);
            stonedUntilMs = natives::GET_GAME_TIMER() + 20000;
            natives::SET_ENTITY_HEALTH(ped, natives::GET_PED_MAX_HEALTH(ped));
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~g~" + r.label + ":~s~ You're feeling high (20s)!");
        } else if (r.action == "tv_watch") {
            PlayInteractionAnim(ped, "amb@prop_human_seat_chair@male@generic@idle_a", "idle_a", 3000);
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~b~" + r.label + ":~s~ Tuned into Weazel News & CNT!");
        } else if (r.action == "bed_sleep") {
            natives::DO_SCREEN_FADE_OUT(350);
            Wait(400);
            natives::SET_ENTITY_HEALTH(ped, natives::GET_PED_MAX_HEALTH(ped));
            natives::SET_PED_ARMOUR(ped, 100);
            natives::RESET_PED_VISIBLE_DAMAGE(ped);
            natives::DO_SCREEN_FADE_IN(450);
            natives::Notify("~b~" + r.label + ":~s~ Rested & healed!");
        } else if (r.action == "dj_dance") {
            PlayInteractionAnim(ped, "anim@amb@nightclub@dancers@solomun_entourage@", "mi_dance_facedj_17_v1_male^1", 3200);
            natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~p~" + r.label + ":~s~ Club popularity boosted!");
        } else if (r.action == "arcade_play") {
            PlayInteractionAnim(ped, "amb@prop_human_seat_chair@male@generic@idle_a", "idle_a", 2600);
            natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~y~" + r.label + ":~s~ New High Score recorded!");
        } else if (r.action == "armory") {
            natives::SET_PED_ARMOUR(ped, 100);
            static const char* kWeps[] = {"WEAPON_PISTOL", "WEAPON_CARBINERIFLE", "WEAPON_SMG", "WEAPON_PUMPSHOTGUN"};
            for (const char* w : kWeps) {
                Hash wh = Joaat(w);
                if (!natives::HAS_PED_GOT_WEAPON(ped, wh, FALSE)) {
                    natives::GIVE_WEAPON_TO_PED(ped, wh, 300, FALSE, FALSE);
                } else {
                    natives::GIVE_WEAPON_TO_PED(ped, wh, 120, FALSE, FALSE);
                }
            }
            natives::PLAY_SOUND_FRONTEND(-1, "WEAPON_PURCHASE", "HUD_AMMO_SHOP_SOUNDSET", TRUE);
            natives::Notify("~y~" + r.label + ":~s~ Ammo & Armor refilled!");
            return;
        } else {
            natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~b~" + r.label + "~s~ completed!");
        }

        if (r.cashDelta > 0 || r.rpReward > 0) {
            host.GrantReward(std::max<int64_t>(0, r.cashDelta), r.rpReward, r.label, true);
        }
    }
};

} // namespace lso
