#pragma once

#include "backend_client.hpp"
#include "mission_passed.hpp"
#include "profile.hpp"
#include "natives.hpp"
#include "settings.hpp"
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

namespace lso {

struct PropertyDef {
    std::string id;
    std::string name;
    std::string category;     // "Safehouse", "Business", "Office", "Garage", "Hub"
    std::string businessType; // "nightclub", "bunker", "office", "mc_cocaine", "mc_meth", "mc_weed", "mc_cash", "mc_forgery", "hangar", "agency", "arcade", "salvage", "bail", "facility", "freakshop", "garment", "safehouse", "garage", "hub"
    std::string website;      // "foreclosures", "dynasty8exec", "dynasty8", ""
    int64_t price;
    Vector3 exteriorPos;
    float exteriorHeading;
    Vector3 interiorSpawnPos; // Slightly inside from door so you don't re-trigger exit
    float interiorHeading;
    Vector3 interiorExitPos;  // Physical exit door corona inside the MLO
    std::string primaryIpl;
    std::vector<std::string> unsetupEntitySets; // Bare/empty state BEFORE Business Setup Mission
    std::vector<std::string> entitySets;        // Fully staged state AFTER Setup Mission (or for safehouses)
    bool hasInterior;
    bool isBusiness;
    bool isPublicHub;      // Free enterable world hub (Casino Floor, LS Car Meet, 10-Car Garage)
    bool isPhysicalGarage; // Walkable 10-car garage spawning profile.garage vehicles
    int64_t maxStockValue;
    int64_t passiveSafePerMin;
    Vector3 terminalPos{0.0f, 0.0f, 0.0f};       // Business laptop/computer corona inside MLO
    Vector3 vehicleDropoffPos{0.0f, 0.0f, 0.0f}; // Street/apron vehicle dropoff for setup & resupply
};

struct DealershipVehicle {
    std::string name;
    std::string modelName;
    int64_t price;
    int defaultPrimary;
    int defaultSecondary;
};

inline const std::vector<DealershipVehicle>& DealershipCatalog() {
    static const std::vector<DealershipVehicle> catalog = {
        {"Annis Elegy RH8",          "elegy2",      0,       27, 0},
        {"Karin Kuruma (Armored)",   "kuruma2",     525000,  0,  27},
        {"Grotti Turismo R",         "turismor",    500000,  28, 0},
        {"Pegassi Zentorno",         "zentorno",    725000,  12, 38},
        {"HVY Nightshark",           "nightshark",  1245000, 12, 12},
        {"Ocelot Pariah",            "pariah",      1420000, 64, 0},
        {"Buzzard Attack Chopper",   "buzzard",     1750000, 0,  0},
        {"Sparrow Helicopter",       "seasparrow2", 1815000, 0,  27},
        {"Benefactor Krieger",       "krieger",     2875000, 111, 0},
        {"Pegassi Oppressor Mk I",   "oppressor",   2750000, 0,  28},
    };
    return catalog;
}

inline std::vector<PropertyDef>& MutablePropertyCatalog() {
    static const std::vector<std::string> kNcUnsetup = {
        "Int01_ba_Style01", "Int01_ba_style01_podium", "Int01_ba_clubname_01",
        "Int01_ba_bar_content", "Int01_ba_Worklamps", "Int01_ba_Clutter", "Int01_ba_deliverytruck"
    };
    static const std::vector<std::string> kNcStaged = {
        "Int01_ba_security_upgrade", "Int01_ba_equipment_setup", "Int01_ba_equipment_upgrade",
        "Int01_ba_Style02", "Int01_ba_style02_podium", "int01_ba_lights_screen", "Int01_ba_Screen",
        "Int01_ba_bar_content", "Int01_ba_booze_01", "Int01_ba_booze_02", "Int01_ba_booze_03",
        "Int01_ba_dj03", "DJ_03_Lights_01", "Int01_ba_lightgrid_01", "Int01_ba_clubname_01", "Int01_ba_dry_ice"
    };
    static const std::vector<std::string> kBunkerUnsetup = {"Bunker_Style_A", "standard_bunker_set", "standard_security_set"};
    static const std::vector<std::string> kBunkerStaged = {
        "Bunker_Style_B", "upgrade_bunker_set", "security_upgrade",
        "Office_Upgrade_set", "gun_range_lights", "gun_locker_upgrade", "Gun_schematic_set"
    };
    static const std::vector<std::string> kCokeStaged = {
        "set_up", "equipment_upgrade", "coke_press_upgrade",
        "production_upgrade", "table_equipment_upgrade", "security_high", "coke_cut_04", "coke_cut_05"
    };
    static const std::vector<std::string> kMethUnsetup = {"meth_lab_empty"};
    static const std::vector<std::string> kMethStaged = {
        "meth_lab_upgrade", "meth_lab_setup", "meth_lab_security_high", "meth_lab_production"
    };
    static const std::vector<std::string> kWeedUnsetup = {"weed_standard_equip", "weed_low_security"};
    static const std::vector<std::string> kWeedStaged = {
        "weed_upgrade_equip", "weed_security_upgrade", "weed_production", "weed_set_up", "weed_drying", "weed_chairs",
        "weed_growtha_stage3", "light_growtha_stage23_upgrade", "weed_hosea",
        "weed_growthb_stage3", "light_growthb_stage23_upgrade", "weed_hoseb",
        "weed_growthc_stage3", "light_growthc_stage23_upgrade", "weed_hosec",
        "weed_growthd_stage3", "light_growthd_stage23_upgrade", "weed_hosed",
        "weed_growthe_stage3", "light_growthe_stage23_upgrade", "weed_hosee",
        "weed_growthf_stage3", "light_growthf_stage23_upgrade", "weed_hosef"
    };
    static const std::vector<std::string> kCashUnsetup = {"counterfeit_standard_equip", "counterfeit_low_security"};
    static const std::vector<std::string> kCashStaged = {
        "counterfeit_upgrade_equip", "counterfeit_security", "counterfeit_setup",
        "counterfeit_cashpile10d", "counterfeit_cashpile20d", "counterfeit_cashpile100d",
        "dryera_on", "dryerb_on", "dryerc_on", "dryerd_on", "money_cutter", "special_chairs"
    };
    static const std::vector<std::string> kForgeryUnsetup = {"equipment_basic", "security_low"};
    static const std::vector<std::string> kForgeryStaged = {
        "equipment_upgrade", "security_high", "set_up", "interior_upgrade", "chair01", "chair02", "chair03", "production"
    };
    static const std::vector<std::string> kHangarUnsetup = {"set_tint_shell", "set_bedroom_tint", "set_lighting_hangar_a"};
    static const std::vector<std::string> kHangarStaged = {
        "set_tint_shell", "set_bedroom_modern", "set_crane_tint", "set_modarea",
        "set_lighting_tint_props", "set_floor_1", "set_floor_decal_1", "set_lighting_wall_neutral", "set_lighting_hangar_c"
    };

    static std::vector<PropertyDef> catalog = {
        // --- DYNASTY 8 REAL ESTATE (Apartments, Penthouses, 10-Car Garages) ---
        {
            "apt_del_perro", "Eclipse Towers, Apt 31", "Safehouse", "safehouse", "dynasty8", 0,
            Vector3(-773.48f, 310.63f, 84.70f), 180.0f,
            Vector3(-774.01f, 342.04f, 196.69f), 180.0f, Vector3(-773.92f, 344.20f, 196.69f),
            "", {}, {}, true, false, false, false, 0, 0
        },
        {
            "garage_eclipse", "Eclipse Towers 10-Car Garage", "Garage", "garage", "dynasty8", 0,
            Vector3(-796.20f, 299.60f, 85.70f), 180.0f,
            Vector3(228.0f, -1003.2f, -99.0f), 0.0f, Vector3(240.3f, -1004.8f, -99.0f),
            "", {}, {}, true, false, true, true, 0, 0
        },
        {
            "casino_penthouse", "Diamond Casino Penthouse", "Safehouse", "safehouse", "dynasty8", 1500000,
            Vector3(925.3f, 46.2f, 81.1f), 60.0f,
            Vector3(976.6f, 67.2f, 116.16f), 180.0f, Vector3(976.6f, 70.3f, 116.16f),
            "vw_casino_penthouse", {},
            {"Set_Pent_Tint_Shell", "Set_Pent_Pattern_01", "Set_Pent_Spa_Bar_Open", "Set_Pent_Media_Bar_Open",
             "Set_Pent_Dealer", "Set_Pent_Arcade_Modern", "Set_Pent_Bar_Clutter", "Set_Pent_Clutter_01"},
            true, false, false, false, 0, 0
        },
        {
            "apt_integrity", "4 Integrity Way, Apt 28", "Safehouse", "safehouse", "dynasty8", 476000,
            Vector3(-47.5f, -585.8f, 37.9f), 160.0f,
            Vector3(-31.3f, -594.9f, 80.03f), 250.0f, Vector3(-35.3f, -580.4f, 88.71f),
            "apa_v_mp_h_02_a", {}, {}, true, false, false, false, 0, 0
        },
        {
            "apt_tinsel", "Tinsel Towers, Apt 42", "Safehouse", "safehouse", "dynasty8", 492000,
            Vector3(-614.9f, 46.5f, 43.6f), 180.0f,
            Vector3(-603.5f, 58.9f, 98.20f), 100.0f, Vector3(-606.8f, 58.9f, 98.20f),
            "apa_v_mp_h_03_a", {}, {}, true, false, false, false, 0, 0
        },

        // --- PUBLIC WORLD HUBS ---
        {
            "casino_main", "The Diamond Casino & Resort", "Hub", "hub", "", 0,
            Vector3(935.9f, 46.8f, 81.1f), 145.0f,
            Vector3(1089.75f, 206.40f, -49.00f), 0.0f, Vector3(1089.75f, 203.20f, -49.00f),
            "vw_casino_main", {}, {}, true, false, true, false, 0, 0
        },
        {
            "car_meet", "LS Car Meet", "Hub", "hub", "", 0,
            Vector3(780.9f, -1867.9f, 29.2f), 265.0f,
            Vector3(-2000.0f, 1113.21f, -25.36f), 270.0f, Vector3(-1997.0f, 1113.21f, -25.36f),
            "tr_tuner_meetup", {},
            {"entity_set_meet_crew", "entity_set_meet_lights", "entity_set_player", "entity_set_test_lights", "entity_set_time_trial"},
            true, false, true, false, 0, 0
        },

        // --- MAZE BANK FORECLOSURES: ALL 10 NIGHTCLUBS (EXACT am_mp_property_ext.c STREET DOORS!) ---
        {
            "nightclub_vinewood", "Downtown Vinewood Nightclub", "Business", "nightclub", "foreclosures", 1670000,
            Vector3(371.01f, 252.25f, 103.01f), 160.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_vinewood_west", "West Vinewood Nightclub", "Business", "nightclub", "foreclosures", 1700000,
            Vector3(-21.84f, 219.44f, 105.72f), 180.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_del_perro", "Del Perro Nightclub", "Business", "nightclub", "foreclosures", 1645000,
            Vector3(-1237.55f, -693.92f, 22.78f), 125.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_strawberry", "Strawberry Nightclub", "Business", "nightclub", "foreclosures", 1525000,
            Vector3(-164.33f, -1292.63f, 30.32f), 90.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_mission_row", "Mission Row Nightclub", "Business", "nightclub", "foreclosures", 1440000,
            Vector3(333.18f, -994.42f, 28.33f), 180.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_la_mesa", "La Mesa Nightclub", "Business", "nightclub", "foreclosures", 1500000,
            Vector3(733.97f, -1291.12f, 25.29f), 270.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_vespucci", "Vespucci Canals Nightclub", "Business", "nightclub", "foreclosures", 1320000,
            Vector3(-1173.52f, -1173.86f, 4.62f), 110.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_cypress", "Cypress Flats Nightclub", "Business", "nightclub", "foreclosures", 1370000,
            Vector3(908.84f, -2097.37f, 29.56f), 0.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_lsia", "LSIA Nightclub", "Business", "nightclub", "foreclosures", 1135000,
            Vector3(-670.84f, -2392.56f, 12.94f), 150.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },
        {
            "nightclub_elysian", "Elysian Island Nightclub", "Business", "nightclub", "foreclosures", 1080000,
            Vector3(227.78f, -3136.90f, 4.79f), 90.0f,
            Vector3(-1569.4f, -3014.2f, -74.4f), 0.0f, Vector3(-1569.4f, -3017.4f, -74.4f),
            "ba_int_placement_ba_interior_0_dlc_int_01_ba_milo_", kNcUnsetup, kNcStaged,
            true, true, false, false, 850000, 25000
        },

        // --- MAZE BANK FORECLOSURES: 6 GUNRUNNING BUNKERS (OWN ALL 6 SIMULTANEOUSLY!) ---
        {
            "bunker_chumash", "Chumash Gunrunning Bunker", "Business", "bunker", "foreclosures", 1650000,
            Vector3(-3158.1f, 1376.6f, 16.9f), 270.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },
        {
            "bunker_farmhouse", "Farmhouse Bunker", "Business", "bunker", "foreclosures", 2375000,
            Vector3(1570.4f, 2254.5f, 78.9f), 180.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },
        {
            "bunker_route68", "Route 68 Bunker", "Business", "bunker", "foreclosures", 1950000,
            Vector3(24.4f, 2959.7f, 58.4f), 90.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },
        {
            "bunker_smoketree", "Smoke Tree Road Bunker", "Business", "bunker", "foreclosures", 2205000,
            Vector3(2126.8f, 3335.0f, 48.2f), 90.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },
        {
            "bunker_zancudo", "Lago Zancudo Bunker", "Business", "bunker", "foreclosures", 1550000,
            Vector3(-3058.7f, 3329.2f, 12.6f), 270.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },
        {
            "bunker_paleto", "Paleto Forest Bunker", "Business", "bunker", "foreclosures", 1165000,
            Vector3(-783.1f, 5934.7f, 24.3f), 0.0f,
            Vector3(899.55f, -3242.2f, -98.04f), 0.0f, Vector3(899.55f, -3246.03f, -98.04f),
            "gr_grdlc_interior_placement_interior_1_grdlc_int_02_milo_", kBunkerUnsetup, kBunkerStaged,
            true, true, false, false, 1050000, 0
        },

        // --- MAZE BANK FORECLOSURES: MC BIKER DRUG HOUSES (OWN ALL LOCATIONS AT ONCE!) ---
        {
            "mc_cocaine", "Alamo Sea Cocaine Lockup", "Business", "mc_cocaine", "foreclosures", 975000,
            Vector3(387.0f, 3585.0f, 33.3f), 0.0f,
            Vector3(1088.6f, -3187.5f, -38.99f), 180.0f, Vector3(1088.6f, -3184.5f, -38.99f),
            "bkr_biker_interior_placement_interior_4_biker_dlc_int_ware03_milo", {}, kCokeStaged,
            true, true, false, false, 525000, 0
        },
        {
            "mc_cocaine_morningwood", "Morningwood Cocaine Lockup", "Business", "mc_cocaine", "foreclosures", 1852500,
            Vector3(-1462.6f, -381.8f, 38.9f), 225.0f,
            Vector3(1088.6f, -3187.5f, -38.99f), 180.0f, Vector3(1088.6f, -3184.5f, -38.99f),
            "bkr_biker_interior_placement_interior_4_biker_dlc_int_ware03_milo", {}, kCokeStaged,
            true, true, false, false, 525000, 0
        },
        {
            "mc_cocaine_elysian", "Elysian Island Cocaine Lockup", "Business", "mc_cocaine", "foreclosures", 1462500,
            Vector3(-253.3f, -2591.2f, 6.0f), 180.0f,
            Vector3(1088.6f, -3187.5f, -38.99f), 180.0f, Vector3(1088.6f, -3184.5f, -38.99f),
            "bkr_biker_interior_placement_interior_4_biker_dlc_int_ware03_milo", {}, kCokeStaged,
            true, true, false, false, 525000, 0
        },
        {
            "mc_meth", "Grand Senora Meth Lab", "Business", "mc_meth", "foreclosures", 910000,
            Vector3(1737.0f, 3022.0f, 62.6f), 0.0f,
            Vector3(997.0f, -3200.6f, -36.39f), 270.0f, Vector3(995.0f, -3200.6f, -36.39f),
            "bkr_biker_interior_placement_interior_2_biker_dlc_int_ware01_milo", kMethUnsetup, kMethStaged,
            true, true, false, false, 446000, 0
        },
        {
            "mc_meth_elburro", "El Burro Heights Meth Lab", "Business", "mc_meth", "foreclosures", 1729000,
            Vector3(1454.5f, -1652.0f, 67.0f), 90.0f,
            Vector3(997.0f, -3200.6f, -36.39f), 270.0f, Vector3(995.0f, -3200.6f, -36.39f),
            "bkr_biker_interior_placement_interior_2_biker_dlc_int_ware01_milo", kMethUnsetup, kMethStaged,
            true, true, false, false, 446000, 0
        },
        {
            "mc_meth_paleto", "Paleto Bay Meth Lab", "Business", "mc_meth", "foreclosures", 1024000,
            Vector3(52.9f, 6338.8f, 31.4f), 220.0f,
            Vector3(997.0f, -3200.6f, -36.39f), 270.0f, Vector3(995.0f, -3200.6f, -36.39f),
            "bkr_biker_interior_placement_interior_2_biker_dlc_int_ware01_milo", kMethUnsetup, kMethStaged,
            true, true, false, false, 446000, 0
        },
        {
            "mc_weed", "San Chianski Weed Farm", "Business", "mc_weed", "foreclosures", 715000,
            Vector3(2855.0f, 4447.0f, 48.5f), 0.0f,
            Vector3(1066.3f, -3183.4f, -39.16f), 90.0f, Vector3(1068.5f, -3183.4f, -39.16f),
            "bkr_biker_interior_placement_interior_3_biker_dlc_int_ware02_milo", kWeedUnsetup, kWeedStaged,
            true, true, false, false, 315000, 0
        },
        {
            "mc_weed_vinewood", "Downtown Vinewood Weed Farm", "Business", "mc_weed", "foreclosures", 1358500,
            Vector3(102.2f, 175.3f, 104.6f), 160.0f,
            Vector3(1066.3f, -3183.4f, -39.16f), 90.0f, Vector3(1068.5f, -3183.4f, -39.16f),
            "bkr_biker_interior_placement_interior_3_biker_dlc_int_ware02_milo", kWeedUnsetup, kWeedStaged,
            true, true, false, false, 315000, 0
        },
        {
            "mc_cash_senora", "Grand Senora Counterfeit Cash", "Business", "mc_cash", "foreclosures", 845000,
            Vector3(636.6f, 2785.8f, 42.0f), 180.0f,
            Vector3(1138.0f, -3198.5f, -39.67f), 0.0f, Vector3(1138.0f, -3199.2f, -39.67f),
            "bkr_biker_interior_placement_interior_5_biker_dlc_int_ware04_milo", kCashUnsetup, kCashStaged,
            true, true, false, false, 367500, 0
        },
        {
            "mc_cash_vespucci", "Vespucci Canals Counterfeit Cash", "Business", "mc_cash", "foreclosures", 1605500,
            Vector3(-1171.2f, -1380.8f, 4.9f), 290.0f,
            Vector3(1138.0f, -3198.5f, -39.67f), 0.0f, Vector3(1138.0f, -3199.2f, -39.67f),
            "bkr_biker_interior_placement_interior_5_biker_dlc_int_ware04_milo", kCashUnsetup, kCashStaged,
            true, true, false, false, 367500, 0
        },
        {
            "mc_forgery_grapeseed", "Grapeseed Document Forgery", "Business", "mc_forgery", "foreclosures", 650000,
            Vector3(1657.1f, 4851.7f, 42.0f), 270.0f,
            Vector3(1173.5f, -3196.6f, -39.01f), 90.0f, Vector3(1174.0f, -3196.6f, -39.01f),
            "bkr_biker_interior_placement_interior_6_biker_dlc_int_ware05_milo", kForgeryUnsetup, kForgeryStaged,
            true, true, false, false, 157500, 0
        },
        {
            "mc_forgery_textile", "Textile City Document Forgery", "Business", "mc_forgery", "foreclosures", 1235000,
            Vector3(299.1f, -759.2f, 29.3f), 70.0f,
            Vector3(1173.5f, -3196.6f, -39.01f), 90.0f, Vector3(1174.0f, -3196.6f, -39.01f),
            "bkr_biker_interior_placement_interior_6_biker_dlc_int_ware05_milo", kForgeryUnsetup, kForgeryStaged,
            true, true, false, false, 157500, 0
        },

        // --- MAZE BANK FORECLOSURES: HANGARS, ARCADE, SALVAGE YARD, BAIL OFFICE, FACILITY ---
        {
            "hangar_lsia", "LSIA Hangar A17", "Business", "hangar", "foreclosures", 1200000,
            Vector3(-1154.0f, -3411.5f, 13.9f), 330.0f,
            Vector3(-1266.0f, -3009.8f, -48.5f), 0.0f, Vector3(-1266.0f, -3014.0f, -48.5f),
            "sm_smugdlc_interior_placement_interior_0_smugdlc_int_01_milo_", kHangarUnsetup, kHangarStaged,
            true, true, false, false, 750000, 0
        },
        {
            "hangar_zancudo", "Fort Zancudo Hangar 3499", "Business", "hangar", "foreclosures", 2650000,
            Vector3(-2022.5f, 3158.1f, 32.8f), 150.0f,
            Vector3(-1266.0f, -3009.8f, -48.5f), 0.0f, Vector3(-1266.0f, -3014.0f, -48.5f),
            "sm_smugdlc_interior_placement_interior_0_smugdlc_int_01_milo_", kHangarUnsetup, kHangarStaged,
            true, true, false, false, 750000, 0
        },
        {
            "arcade_vinewood", "Eight-Bit Vinewood Arcade", "Business", "arcade", "foreclosures", 2530000,
            Vector3(596.0f, 129.0f, 98.0f), 160.0f,
            Vector3(2730.0f, -384.5f, -49.0f), 0.0f, Vector3(2730.0f, -388.0f, -49.0f),
            "", {"entity_set_arcade_set_derelict"},
            {"entity_set_constant_geometry", "entity_set_arcade_set_ceiling_flat", "entity_set_arcade_set_streetx4", "entity_set_screens"},
            true, true, false, false, 450000, 12000
        },
        {
            "salvage_strawberry", "Strawberry Salvage Yard", "Business", "salvage", "foreclosures", 2570000,
            Vector3(-47.5f, -1389.0f, 29.3f), 180.0f,
            Vector3(1077.3f, -2278.0f, -49.0f), 0.0f, Vector3(1077.3f, -2281.5f, -49.0f),
            "", {"set_mechanic_basic", "set_safe_basic"},
            {"set_mechanic_upgrade", "set_safe_upgrade", "set_tint_b"},
            true, true, false, false, 650000, 18000
        },
        {
            "bail_vinewood", "Downtown Vinewood Bail Office", "Business", "bail", "foreclosures", 2620000,
            Vector3(567.0f, 127.0f, 98.0f), 160.0f,
            Vector3(565.9f, -2685.5f, -49.0f), 180.0f, Vector3(565.9f, -2682.5f, -49.0f),
            "", {"set_style_01"}, {"set_style_02", "set_safe_01"},
            true, true, false, false, 500000, 15000
        },
        {
            "facility_route68", "Route 68 Doomsday Facility", "Business", "facility", "foreclosures", 2312500,
            Vector3(481.0f, 2995.1f, 43.9f), 90.0f,
            Vector3(345.0f, 4842.0f, -59.0f), 180.0f, Vector3(345.0f, 4846.0f, -59.0f),
            "xm_x17dlc_int_placement_interior_33_x17dlc_int_02_milo_",
            {"set_int_02_shell"}, {"set_int_02_shell", "set_int_02_security_room", "set_int_02_cannon", "set_int_02_lounge3"},
            true, true, false, false, 1200000, 0
        },

        // --- DYNASTY 8 EXECUTIVE: ALL 4 CEO OFFICES + AGENCY + GARMENT FACTORY + FREAKSHOP ---
        {
            "office_mazebank", "Maze Bank West CEO Office", "Office", "office", "dynasty8exec", 1000000,
            Vector3(-1379.5f, -500.2f, 33.2f), 10.0f,
            Vector3(-1392.1f, -477.5f, 72.04f), 10.0f, Vector3(-1392.6f, -480.5f, 72.04f),
            "ex_sm_15_office_02b", {}, {"cash_set_01", "swag_art3", "swag_med3"},
            true, true, false, false, 500000, 12000
        },
        {
            "office_mazebank_tower", "Maze Bank Tower CEO Office", "Office", "office", "dynasty8exec", 4000000,
            Vector3(-69.8f, -800.7f, 44.2f), 160.0f,
            Vector3(-75.8f, -823.5f, 243.39f), 160.0f, Vector3(-75.8f, -827.0f, 243.39f),
            "ex_dt1_11_office_02b", {}, {"cash_set_01", "swag_art3", "swag_med3"},
            true, true, false, false, 500000, 15000
        },
        {
            "office_arcadius", "Arcadius Business Center Office", "Office", "office", "dynasty8exec", 2250000,
            Vector3(-117.2f, -604.5f, 36.3f), 250.0f,
            Vector3(-141.2f, -617.5f, 168.82f), 160.0f, Vector3(-141.2f, -620.9f, 168.82f),
            "ex_dt1_02_office_02b", {}, {"cash_set_01", "swag_art3", "swag_med3"},
            true, true, false, false, 500000, 12000
        },
        {
            "office_lombank", "Lombank West CEO Office", "Office", "office", "dynasty8exec", 3100000,
            Vector3(-1581.1f, -558.2f, 35.0f), 35.0f,
            Vector3(-1579.8f, -561.5f, 108.52f), 210.0f, Vector3(-1579.8f, -565.1f, 108.52f),
            "ex_sm_13_office_02b", {}, {"cash_set_01", "swag_art3", "swag_med3"},
            true, true, false, false, 500000, 14000
        },
        {
            "agency_hawick", "Hawick Agency", "Business", "agency", "dynasty8exec", 2830000,
            Vector3(387.5f, -60.2f, 103.4f), 160.0f,
            Vector3(384.81f, -60.73f, 102.36f), 0.0f, Vector3(384.81f, -63.80f, 102.36f),
            "sf_fixeroffice_hw1_08",
            {"Entity_Set_Standard_Office", "Entity_Set_Moving"},
            {"Entity_Set_Armoury", "Entity_Set_Wpaper_9", "Entity_Set_Tint_AG", "Entity_Set_Spare_Seats",
             "Entity_Set_Player_Seats", "Entity_Set_Player_Desk", "Entity_Set_Art_1", "Entity_set_disc_01"},
            true, true, false, false, 650000, 20000
        },
        {
            "garment_factory", "Darnell Bros Garment Factory", "Business", "garment", "dynasty8exec", 2350000,
            Vector3(717.0f, -977.0f, 24.1f), 270.0f,
            Vector3(752.31f, -997.24f, -47.0f), 0.0f, Vector3(752.31f, -1000.2f, -47.0f),
            "m24_2_garment_factory", {},
            {"set_pent_rob_idol_01", "set_pent_rob_idol_02", "set_zanc_armor", "set_sonar", "set_malware_drive"},
            true, true, false, false, 600000, 10000
        },
        {
            "freakshop_acid", "Freakshop & Acid Lab", "Business", "freakshop", "dynasty8exec", 750000,
            Vector3(596.0f, -419.0f, 24.7f), 85.0f,
            Vector3(571.0f, -417.0f, -69.6f), 180.0f, Vector3(571.0f, -413.0f, -69.6f),
            "", {"entity_set_roller_door_closed"}, {"entity_set_roller_door_open"},
            true, true, false, false, 351000, 0
        }
    };
    return catalog;
}

inline const std::vector<PropertyDef>& PropertyCatalog() {
    return MutablePropertyCatalog();
}

struct WorldDataCache {
    std::vector<BackendCutsceneRow> cutscenes;
    BackendExoticData exotics;
    std::vector<BackendSpawnRow> spawns;
    std::vector<BackendInteractionRow> interactions;
    std::vector<BackendShopRow> shops;

    static WorldDataCache& Instance() {
        static WorldDataCache inst;
        return inst;
    }

    const BackendCutsceneRow* FindCutscene(const std::string& key) const {
        for (const auto& c : cutscenes) {
            if (c.key == key || c.cutsceneName == key) return &c;
        }
        return nullptr;
    }

    const BackendSpawnRow* FindSpawn(const std::string& category, const std::string& id) const {
        for (const auto& s : spawns) {
            if (s.category == category && s.id == id) return &s;
        }
        return nullptr;
    }

    std::vector<const BackendSpawnRow*> FindSpawns(const std::string& category, const std::string& id) const {
        std::vector<const BackendSpawnRow*> out;
        for (const auto& s : spawns) {
            if (s.category == category && s.id == id) out.push_back(&s);
        }
        return out;
    }
};

inline const PropertyDef* FindPropertyDef(const std::string& id) {
    for (const auto& def : PropertyCatalog()) {
        if (def.id == id) return &def;
    }
    return nullptr;
}

enum class SessionMode {
    LocalOfflineSolo
};

struct SessionConfig {
    // Strictly local offline configuration (dev tools off by default for authentic progression)
    bool allowDevCheats = false;

    static std::string ConfigPath() {
        return DataDir() + "\\session_config.ini";
    }

    void Save() const {
        EnsureDataDir();
        std::ofstream f(ConfigPath(), std::ios::trunc);
        if (!f.is_open()) return;
        f << "# Los Santos Offline - Local Configuration\n";
        f << "# Set allow_dev_cheats=1 ONLY for sandbox testing (0 = Standard Progression).\n";
        f << "allow_dev_cheats=" << (allowDevCheats ? 1 : 0) << "\n";
    }

    void Load() {
        std::ifstream f(ConfigPath());
        if (!f.is_open()) {
            allowDevCheats = false;
            Save();
            return;
        }
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            try {
                if (k == "allow_dev_cheats") allowDevCheats = (std::stoi(v) != 0);
            } catch (...) {}
        }
        Log("Loaded session_config.ini (allow_dev_cheats=%d)", allowDevCheats ? 1 : 0);
    }
};

// Local Offline Session & Economy Engine
class SessionHost {
public:
    SessionMode mode = SessionMode::LocalOfflineSolo;
    SessionConfig config;
    PlayerProfile profile;
    DWORD lastBusinessTickMs = 0;
    DWORD lastAutoSaveMs = 0;
    DWORD lastHeartbeatMs = 0;
    bool backendConnected = false;
    bool dirty = false;

    void ApplyServerWallet(const BackendTxResult& res) {
        if (!res.approved) return;
        bool changed = (profile.bank != res.bank || profile.cash != res.cash ||
                        profile.rp != res.rp || profile.rank != res.rank);
        profile.bank = res.bank;
        profile.cash = res.cash;
        profile.rp   = res.rp;
        profile.rank = std::max(1, res.rank);
        if (res.hasSyncedProps && profile.ownedProperties != res.syncedProps) {
            profile.ownedProperties = res.syncedProps;
            SyncOwnedBusinessesFromProperties();
            changed = true;
        }
        if (res.wasReset) {
            profile.characterCreated = false;
            profile.ownedProperties.clear();
            profile.businesses.clear();
            profile.garage.clear();
            SyncOwnedBusinessesFromProperties();
            changed = true;
        }
        if (changed) dirty = true;
    }

    void SyncWorldDataFromBackend() {
        auto& bc = BackendClient::Instance();
        auto& cat = MutablePropertyCatalog();

        // Ensure sensible defaults for terminalPos & vehicleDropoffPos even before backend sync
        for (auto& def : cat) {
            if (def.terminalPos.x == 0.0f && def.terminalPos.y == 0.0f && def.terminalPos.z == 0.0f) {
                def.terminalPos = Vector3(def.interiorSpawnPos.x, def.interiorSpawnPos.y + 3.2f, def.interiorSpawnPos.z);
            }
            if (def.vehicleDropoffPos.x == 0.0f && def.vehicleDropoffPos.y == 0.0f && def.vehicleDropoffPos.z == 0.0f) {
                def.vehicleDropoffPos = Vector3(def.exteriorPos.x, def.exteriorPos.y - 7.5f, def.exteriorPos.z);
            }
        }

        std::vector<BackendPropertyRow> propRows;
        if (bc.QueryProperties(propRows)) {
            int applied = 0;
            for (const auto& r : propRows) {
                for (auto& def : cat) {
                    if (def.id == r.id) {
                        def.exteriorPos = Vector3(r.extX, r.extY, r.extZ);
                        def.exteriorHeading = r.extH;
                        def.interiorSpawnPos = Vector3(r.intX, r.intY, r.intZ);
                        def.interiorHeading = r.intH;
                        def.interiorExitPos = Vector3(r.exitX, r.exitY, r.exitZ);
                        def.terminalPos = Vector3(r.termX, r.termY, r.termZ);
                        def.vehicleDropoffPos = Vector3(r.dropX, r.dropY, r.dropZ);
                        def.primaryIpl = r.primaryIpl;
                        def.unsetupEntitySets = r.unsetupSets;
                        def.entitySets = r.entitySets;
                        applied++;
                        break;
                    }
                }
            }
            Log("Synced %d property definitions from lso_backend.", applied);
        }

        auto& cache = WorldDataCache::Instance();
        if (bc.QueryCutscenes(cache.cutscenes)) {
            Log("Synced %zu cutscenes from lso_backend.", cache.cutscenes.size());
        }
        if (bc.QueryExoticExports(cache.exotics)) {
            Log("Synced Exotic Exports from lso_backend (%zu spawns, %zu models).",
                cache.exotics.spawns.size(), cache.exotics.models.size());
        }
        if (bc.QuerySpawns("*", cache.spawns)) {
            Log("Synced %zu world spawn entries from lso_backend.", cache.spawns.size());
        }
        if (bc.QueryInteractions(cache.interactions)) {
            Log("Synced %zu place-by-place interactions from lso_backend.", cache.interactions.size());
        }
        if (bc.QueryShops(cache.shops)) {
            Log("Synced %zu shop/item entries from lso_backend.", cache.shops.size());
        }
    }

    static void ApplyRankUnlocks(int oldRank, int newRank) {
        Ped ped = natives::PLAYER_PED_ID();
        if (natives::DOES_ENTITY_EXIST(ped)) {
            int maxHp = PlayerProfile::MaxHealthForRank(newRank);
            natives::SET_ENTITY_MAX_HEALTH(ped, maxHp);
            if (newRank > oldRank) {
                natives::SET_ENTITY_HEALTH(ped, maxHp);
            }
            if (newRank >= 11 && oldRank < 11) {
                Hash para = Joaat("GADGET_PARACHUTE");
                if (!natives::HAS_PED_GOT_WEAPON(ped, para, FALSE)) {
                    natives::GIVE_WEAPON_TO_PED(ped, para, 1, FALSE, FALSE);
                }
            }
        }
    }

    bool ConnectToBackend() {
        auto res = BackendClient::Instance().Handshake(
            profile.playerId, profile.bank, profile.cash,
            profile.rp, profile.rank, profile.ownedProperties);
        if (res.approved) {
            backendConnected = true;
            ApplyServerWallet(res);
            SyncWorldDataFromBackend();
            ApplyRankUnlocks(profile.rank, profile.rank);
            lastHeartbeatMs = natives::GET_GAME_TIMER();
            SaveNow();
            Log("Backend handshake OK: bank=%lld cash=%lld rp=%lld rank=%d",
                (long long)profile.bank, (long long)profile.cash, (long long)profile.rp, profile.rank);
            return true;
        }
        backendConnected = false;
        SyncWorldDataFromBackend();
        Log("Backend handshake FAILED: %s", res.error.c_str());
        return false;
    }

    void Initialize() {
        config.Load();
        OfflineSettings::Instance().Load();
        ProfileStore::Load(profile);
        SyncOwnedBusinessesFromProperties();
        lastBusinessTickMs = natives::GET_GAME_TIMER();
        lastAutoSaveMs = lastBusinessTickMs;
    }

    bool CheatsAllowed() const {
        return config.allowDevCheats;
    }

    void SyncOwnedBusinessesFromProperties() {
        for (const auto& def : PropertyCatalog()) {
            if (!def.isBusiness) continue;
            auto* b = profile.FindBusiness(def.id);
            if (!b) {
                profile.businesses.push_back({def.id, profile.OwnsProperty(def.id), 0.0f, 0.0f, 0, 0});
            } else if (profile.OwnsProperty(def.id)) {
                b->owned = true;
            }
        }
    }

    int64_t TotalFunds() const {
        return profile.bank + profile.cash;
    }

    bool SpendFunds(int64_t amount, const std::string& reason = "Service Spend") {
        if (amount <= 0) return true;

        auto res = BackendClient::Instance().TxSpend(profile.playerId, reason, amount);
        if (res.backendReachable) {
            backendConnected = true;
            if (!res.approved) {
                natives::Notify("~r~Transaction Declined:~s~ " + res.error);
                return false;
            }
            ApplyServerWallet(res);
            dirty = true;
            SaveNow();
            return true;
        }

        backendConnected = false;
        if (OfflineSettings::Instance().requireBackend) {
            natives::Notify("~r~Backend Offline:~s~ Start ~y~lso_backend~s~ to process transactions.");
            return false;
        }

        if (TotalFunds() < amount) return false;
        if (profile.bank >= amount) {
            profile.bank -= amount;
        } else {
            int64_t rem = amount - profile.bank;
            profile.bank = 0;
            profile.cash -= rem;
        }
        dirty = true;
        SaveNow();
        return true;
    }

    void GrantReward(int64_t cashAmount, int64_t rpAmount, const std::string& reason, bool toBank = true) {
        int oldRank = profile.rank;
        int64_t oldRp = profile.rp;
        int64_t finalCash = cashAmount;
        int64_t finalRp = rpAmount;
        int64_t curFloor = PlayerProfile::RpThresholdForRank(profile.rank);
        int64_t nextCeil = PlayerProfile::RpThresholdForRank(std::min(8000, profile.rank + 1));

        auto res = BackendClient::Instance().TxEarn(profile.playerId, reason, cashAmount, rpAmount, toBank);
        if (res.backendReachable) {
            backendConnected = true;
            if (!res.approved) {
                natives::Notify("~r~Reward Rejected:~s~ " + res.error);
                return;
            }
            finalCash = res.finalAmount;
            if (res.finalRp > 0) finalRp = res.finalRp;
            curFloor = res.curRankRp;
            nextCeil = res.nextRankRp;
            ApplyServerWallet(res);
        } else {
            backendConnected = false;
            if (OfflineSettings::Instance().requireBackend) {
                natives::Notify("~r~Backend Offline:~s~ Start ~y~lso_backend~s~ to record rewards.");
                return;
            }
            float payMult = OfflineSettings::Instance().payoutMultiplier;
            finalCash = static_cast<int64_t>(cashAmount * payMult);
            if (toBank) profile.bank += finalCash;
            else profile.cash += finalCash;
            profile.rp += finalRp;
            profile.rank = PlayerProfile::ComputeRankFromRP(profile.rp);
            curFloor = PlayerProfile::RpThresholdForRank(profile.rank);
            nextCeil = PlayerProfile::RpThresholdForRank(std::min(8000, profile.rank + 1));
        }

        ApplyRankUnlocks(oldRank, profile.rank);
        profile.totalEarned += finalCash;
        dirty = true;
        SaveNow();

        Log("Reward granted (%s): +$%lld, +%lld RP (Rank %d)", reason.c_str(),
            (long long)finalCash, (long long)finalRp, profile.rank);

        bool isPettyPickup = (reason.find("Business Safe") != std::string::npos || reason == "Bonus");
        if (finalRp >= 100 && !isPettyPickup) {
            MissionPassedOverlay::Instance().Show(
                "MISSION PASSED", reason,
                finalCash, finalRp,
                oldRp, profile.rp, oldRank, profile.rank,
                curFloor, nextCeil, 0);
        } else {
            std::ostringstream oss;
            oss << "~g~+$" << finalCash << "~s~  ~b~+" << finalRp << " RP~s~\n" << reason;
            natives::Notify(oss.str());
            if (profile.rank > oldRank) {
                natives::PLAY_SOUND_FRONTEND(-1, "RANK_UP", "HUD_AWARDS", TRUE);
                natives::Notify("~b~RANK UP!~s~ You reached ~y~Rank " + std::to_string(profile.rank));
            }
        }
    }

    bool BuyProperty(const std::string& propId) {
        const auto* def = FindPropertyDef(propId);
        if (!def) return false;
        if (profile.OwnsProperty(propId)) {
            natives::Notify("~y~You already own " + def->name);
            return false;
        }

        auto res = BackendClient::Instance().TxBuyProperty(profile.playerId, def->id, def->businessType, def->price);
        if (res.backendReachable) {
            backendConnected = true;
            if (!res.approved) {
                natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                natives::Notify("~r~Purchase Declined:~s~ " + res.error);
                return false;
            }
            ApplyServerWallet(res);
        } else {
            backendConnected = false;
            if (OfflineSettings::Instance().requireBackend) {
                natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                natives::Notify("~r~Backend Offline:~s~ Start ~y~lso_backend~s~ to buy properties.");
                return false;
            }
            if (!OfflineSettings::Instance().enableMultiOwnership && def->isBusiness) {
                for (const auto& other : PropertyCatalog()) {
                    if (other.businessType == def->businessType && profile.OwnsProperty(other.id)) {
                        natives::Notify("~y~Multi-Ownership is disabled in Preferences.");
                        return false;
                    }
                }
            }
            if (!SpendFunds(def->price, "Buy " + def->name)) {
                natives::Notify("~r~Insufficient funds!~s~ Need $" + std::to_string(def->price));
                return false;
            }
        }

        profile.ownedProperties.push_back(propId);
        SyncOwnedBusinessesFromProperties();
        if (auto* b = profile.FindBusiness(propId)) {
            b->owned = true;
            b->setupComplete = false;
            b->supplies = 0.0f;
        }
        dirty = true;
        SaveNow();
        natives::PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        if (def->isBusiness) {
            natives::Notify("~g~Purchased!~s~ " + def->name + "\nVisit the property to complete the ~y~Setup Mission~s~.");
        } else {
            natives::Notify("~g~Purchased!~s~ " + def->name);
        }
        return true;
    }

    bool CompleteBusinessSetup(const std::string& bizId) {
        auto* b = profile.FindBusiness(bizId);
        if (!b || !b->owned) return false;
        b->setupComplete = true;
        b->supplies = 100.0f;
        dirty = true;
        SaveNow();
        BackendClient::Instance().RosLocal("STATS", "STAT_SET_BOOL(SETUP_" + bizId + ")", "OK", "setupComplete=1 supplies=100%");
        Log("Business setup completed: %s", bizId.c_str());
        return true;
    }

    bool BuyVehicleByHash(Hash modelHash, const std::string& displayName, int64_t price,
                          int primaryColor = 0, int secondaryColor = 0,
                          const std::string& websiteName = "eyefind") {
        auto res = BackendClient::Instance().TxBuyVehicle(profile.playerId, modelHash, displayName, price);
        if (res.backendReachable) {
            backendConnected = true;
            if (!res.approved) {
                natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                natives::Notify("~r~Purchase Declined:~s~ " + res.error);
                return false;
            }
            ApplyServerWallet(res);
        } else {
            backendConnected = false;
            if (OfflineSettings::Instance().requireBackend) {
                natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                natives::Notify("~r~Backend Offline:~s~ Start ~y~lso_backend~s~ to buy vehicles.");
                return false;
            }
            if (!SpendFunds(price, "Buy " + displayName)) {
                natives::Notify("~r~Insufficient funds!~s~ Need $" + std::to_string(price));
                return false;
            }
        }

        GarageVehicle gv;
        gv.label = displayName;
        gv.modelHash = modelHash;
        gv.plate = "46LS" + std::to_string(100 + profile.garage.size());
        gv.primaryColor = primaryColor;
        gv.secondaryColor = secondaryColor;
        profile.garage.push_back(gv);
        dirty = true;
        SaveNow();
        BackendClient::Instance().Emit("WEB", "appinternet.c", "BUY_VEHICLE", "OK",
                                       websiteName + " " + displayName + " $" + std::to_string(price));
        natives::PLAY_SOUND_FRONTEND(-1, "PROPERTY_PURCHASE", "HUD_AWARDS", TRUE);
        natives::Notify("~g~Purchased on " + websiteName + "!~s~\n" + displayName + " delivered to your Personal Garage.");
        return true;
    }

    bool BuyDealershipVehicle(const DealershipVehicle& dv) {
        return BuyVehicleByHash(Joaat(dv.modelName.c_str()), dv.name, dv.price,
                                dv.defaultPrimary, dv.defaultSecondary, "Dealership");
    }

    bool BuySupplies(const std::string& bizId, int64_t cost = 75000) {
        auto* b = profile.FindBusiness(bizId);
        if (!b || !b->owned) return false;
        if (!b->setupComplete) {
            natives::Notify("~y~Complete the Setup Mission for this business first.");
            return false;
        }
        if (b->supplies >= 99.0f) {
            natives::Notify("~y~Supplies are already full.");
            return false;
        }
        if (!SpendFunds(cost)) {
            natives::Notify("~r~Need $" + std::to_string(cost) + " to buy supplies.");
            return false;
        }
        b->supplies = 100.0f;
        dirty = true;
        SaveNow();
        natives::Notify("~g~Supplies delivered~s~ (100%). Production active.");
        return true;
    }

    int64_t CollectSafeCash(const std::string& bizId) {
        auto* b = profile.FindBusiness(bizId);
        if (!b || !b->owned || b->safeCash <= 0) return 0;
        int64_t amt = b->safeCash;
        b->safeCash = 0;
        GrantReward(amt, 150, "Collected Business Safe", false);
        return amt;
    }

    void DepositAllCash() {
        if (profile.cash <= 0) return;
        int64_t amt = profile.cash;
        auto res = BackendClient::Instance().TxDeposit(profile.playerId, amt);
        if (res.backendReachable) {
            backendConnected = true;
            if (!res.approved) {
                natives::Notify("~r~Maze Bank:~s~ " + res.error);
                return;
            }
            ApplyServerWallet(res);
        } else {
            backendConnected = false;
            if (OfflineSettings::Instance().requireBackend) {
                natives::Notify("~r~Backend Offline:~s~ Start ~y~lso_backend~s~ to deposit cash.");
                return;
            }
            profile.bank += amt;
            profile.cash = 0;
        }
        dirty = true;
        SaveNow();
        natives::Notify("~g~Maze Bank:~s~ Deposited $" + std::to_string(amt));
    }

    void Tick(bool inPseudoOnline) {
        if (!inPseudoOnline) return;
        DWORD now = natives::GET_GAME_TIMER();

        // Sync authoritative balance & session health with lso_backend every 5 seconds
        if (now - lastHeartbeatMs >= 5000) {
            lastHeartbeatMs = now;
            auto hb = BackendClient::Instance().Heartbeat(profile.playerId);
            if (hb.approved) {
                if (!backendConnected) {
                    natives::Notify("~g~Backend Reconnected:~s~ Authoritative transactions online.");
                }
                backendConnected = true;
                ApplyServerWallet(hb);
            } else if (!hb.backendReachable) {
                if (backendConnected && OfflineSettings::Instance().requireBackend) {
                    natives::Notify("~r~Backend Disconnected!~s~ Restart ~y~lso_backend~s~ to resume transactions.");
                }
                backendConnected = false;
            } else if (hb.error == "RESET") {
                profile.characterCreated = false;
                profile.rp = 0;
                profile.rank = 1;
                profile.bank = 250000;
                profile.cash = 25000;
                profile.ownedProperties.clear();
                profile.businesses.clear();
                profile.garage.clear();
                SyncOwnedBusinessesFromProperties();
                dirty = true;
                SaveNow();
                natives::Notify("~r~Server Reset:~s~ Your character was reset by the server.");
            } else if (hb.error == "BANNED") {
                natives::Notify("~r~Account Banned:~s~ Contact the server administrator.");
            } else {
                // Backend restarted and lost session state -> re-handshake cleanly
                ConnectToBackend();
            }
        }

        if (now - lastBusinessTickMs >= 15000) {
            float minutesElapsed = (now - lastBusinessTickMs) / 60000.0f;
            lastBusinessTickMs = now;

            for (auto& b : profile.businesses) {
                if (!b.owned || !b.setupComplete) continue;
                const auto* def = FindPropertyDef(b.id);
                if (!def) continue;

                float prodMult = OfflineSettings::Instance().businessProductionMult;
                if (def->passiveSafePerMin > 0 && b.safeCash < 250000) {
                    int64_t gain = static_cast<int64_t>(def->passiveSafePerMin * minutesElapsed * prodMult);
                    if (gain > 0) {
                        b.safeCash = std::min<int64_t>(250000, b.safeCash + gain);
                        dirty = true;
                    }
                }

                if (b.supplies > 0.0f && b.stock < 100.0f) {
                    float rate = 2.5f * (1.0f + 0.35f * b.upgradeLevel) * prodMult;
                    float used = std::min(b.supplies, rate * minutesElapsed * 1.4f);
                    float produced = std::min(100.0f - b.stock, rate * minutesElapsed);
                    b.supplies = std::max(0.0f, b.supplies - used);
                    b.stock = std::min(100.0f, b.stock + produced);
                    dirty = true;
                }
            }
        }

        if (dirty && (now - lastAutoSaveMs >= 45000)) {
            SaveNow();
        }
    }

    void SaveNow() {
        if (ProfileStore::Save(profile)) {
            dirty = false;
            lastAutoSaveMs = natives::GET_GAME_TIMER();
        }
    }
};

} // namespace lso
