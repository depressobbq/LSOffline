#pragma once

#include "backend_client.hpp"
#include "natives.hpp"
#include "script_loader.hpp"
#include "session_host.hpp"
#include "settings.hpp"
#include <cstdlib>
#include <string>
#include <vector>

namespace lso {

enum class ContractType {
    None,
    VipElimination,   // Clear syndicate crew & recover cash
    ContactPackage,   // Gerald / Agent 14 / Lester: clear site, grab package, deliver to contact
    SimeonRepoCar,    // Simeon: steal a guarded high-end target vehicle & deliver to dealership
    MadrazoHit,       // Martin Madrazo: assassinate guarded cartel boss
    BusinessResupply, // Steal supplies & return to owned business
    BusinessSell,     // Deliver stock to buyer drop-off for full payout
    BusinessSetup,    // Authentic GTAO Setup Mission to stage interior, staff & production
    BusinessDefend    // Police Bust / Rival Gang Raid defense at an owned operational business
};

// Local Offline Mission & Contact Contract Engine
class ContractManager {
public:
    ContractType activeType = ContractType::None;
    std::string activeTitle;
    std::string activeContact;
    std::string activeBizId;
    std::string justCompletedSetupBizId;
    std::string justTriggeredRaidBizId;
    std::string setupBriefing;
    std::string activeEnemyModel = "g_m_y_lost_01";
    std::string activeEnemyWeapon = "WEAPON_SMG";
    int stage = 0;
    Vector3 targetPos;
    Vector3 dropoffPos;
    Hash targetVehicleModel = 0;
    Vehicle missionVehicle = 0;
    std::vector<Vehicle> extraVehicles;
    int guardCount = 5;
    int64_t pendingCashReward = 0;
    int64_t pendingRpReward = 0;
    bool isPoliceRaid = false;
    bool spawnAttempted = false;
    DWORD raidDeadlineMs = 0;
    DWORD nextAutoRaidCheckMs = 0;

    Blip objectiveBlip = 0;
    std::vector<Ped> enemies;
    Hash enemyRelGroup = 0;
    Hash neutralRelGroup = 0;
    bool relGroupInit = false;

    bool IsActive() const { return activeType != ContractType::None; }

    void EnsureRelGroup() {
        if (relGroupInit) return;
        natives::ADD_RELATIONSHIP_GROUP("LSO_SYNDICATE", &enemyRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, enemyRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, Joaat("PLAYER"), enemyRelGroup);
        natives::ADD_RELATIONSHIP_GROUP("LSO_SYNDICATE_NEUTRAL", &neutralRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(3, neutralRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(3, Joaat("PLAYER"), neutralRelGroup);
        relGroupInit = true;
    }

    static Vector3 SnapDropoffToRoad(const Vector3& base, bool isAirfield) {
        Vector3 out = base;
        if (!isAirfield) {
            Vector3 road = base;
            float roadH = 0.0f;
            if (natives::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION(
                    base.x, base.y, base.z, 1.0f, 0.0f, 0.0f, 1, &road, &roadH, 1, 3.0f, 0.0f)) {
                if (natives::Distance3D(base, road) < 60.0f) out = road;
            }
        }
        float gz = out.z;
        if (natives::GET_GROUND_Z_FOR_3D_COORD(out.x, out.y, out.z + 10.0f, &gz, FALSE)) {
            out.z = gz;
        }
        return out;
    }

    static void ReleaseTurnInVehicle(Ped ped, Vehicle& veh) {
        if (veh == 0) return;
        Vehicle v = veh;
        veh = 0;
        if (natives::DOES_ENTITY_EXIST(v)) {
            natives::SET_VEHICLE_FORWARD_SPEED(v, 0.0f);
            if (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == v) {
                natives::TASK_LEAVE_VEHICLE(ped, v, 16);
            }
            natives::SET_VEHICLE_DOORS_LOCKED(v, 2);
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
        }
    }

    void Cleanup() {
        if (natives::DOES_BLIP_EXIST(objectiveBlip)) {
            natives::REMOVE_BLIP(&objectiveBlip);
            objectiveBlip = 0;
        }
        for (Ped& p : enemies) {
            if (natives::DOES_ENTITY_EXIST(p)) {
                natives::SET_PED_AS_NO_LONGER_NEEDED(&p);
            }
        }
        enemies.clear();
        if (missionVehicle != 0 && natives::DOES_ENTITY_EXIST(missionVehicle)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&missionVehicle);
            missionVehicle = 0;
        }
        for (Vehicle& v : extraVehicles) {
            if (natives::DOES_ENTITY_EXIST(v)) {
                natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
            }
        }
        extraVehicles.clear();
        activeType = ContractType::None;
        activeTitle.clear();
        activeContact.clear();
        activeBizId.clear();
        isPoliceRaid = false;
        spawnAttempted = false;
        raidDeadlineMs = 0;
        stage = 0;
        BackendClient::Instance().State("MISSION", "None");
    }

    void SetObjectiveBlip(const Vector3& pos, int sprite, int color, const std::string& label) {
        if (natives::DOES_BLIP_EXIST(objectiveBlip)) {
            natives::REMOVE_BLIP(&objectiveBlip);
            objectiveBlip = 0;
        }
        objectiveBlip = natives::ADD_BLIP_FOR_COORD(pos.x, pos.y, pos.z);
        natives::SET_BLIP_SPRITE(objectiveBlip, sprite);
        natives::SET_BLIP_COLOUR(objectiveBlip, color);
        natives::SET_BLIP_ROUTE(objectiveBlip, TRUE);
        natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(label.c_str());
        natives::END_TEXT_COMMAND_SET_BLIP_NAME(objectiveBlip);
    }

    void SpawnGuardsAt(const Vector3& center, int count, const char* modelName = "g_m_m_armboss_01", const char* weaponName = "WEAPON_SMG", bool startInCombat = true, bool nonCombatant = false) {
        ScopedBlockingWork blockingGuard;
        EnsureRelGroup();
        Hash guardModel = Joaat(modelName);
        if (!natives::IS_MODEL_IN_CDIMAGE(guardModel)) {
            guardModel = Joaat("g_m_y_lost_01");
        }
        if (!natives::LoadModel(guardModel, 2500)) return;

        static const float offsets[8][2] = {
            { 4.5f,  2.0f}, {-4.5f,  2.5f}, { 2.5f, -4.5f}, {-3.5f, -3.5f},
            { 6.5f, -1.5f}, {-6.0f,  0.5f}, { 0.5f,  6.0f}, {-1.0f, -6.0f}
        };

        Ped playerPed = natives::PLAYER_PED_ID();
        for (int i = 0; i < count && i < 8; ++i) {
            float x = center.x + offsets[i][0];
            float y = center.y + offsets[i][1];
            float z = center.z;
            float gz = 0.0f;
            if (natives::GET_GROUND_Z_FOR_3D_COORD(x, y, center.z + 15.0f, &gz, FALSE)) {
                z = gz + 0.25f;
            }
            Ped g = natives::CREATE_PED(26, guardModel, x, y, z, 0.0f, FALSE, FALSE);
            if (natives::DOES_ENTITY_EXIST(g)) {
                natives::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
                if (nonCombatant) {
                    natives::ConfigureMissionPed(g, neutralRelGroup, false);
                    natives::TASK_WANDER_STANDARD(g, 10.0f, 10);
                } else {
                    natives::ConfigureMissionPed(g, enemyRelGroup, true, 28.0f, 20.0f);
                    natives::GIVE_WEAPON_TO_PED(g, Joaat(weaponName), 300, FALSE, TRUE);
                    natives::SET_PED_ACCURACY(g, 38);
                    if (startInCombat) {
                        natives::TaskCombatIfNotInCombat(g, playerPed);
                    }
                }
                enemies.push_back(g);
            }
        }
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(guardModel);
    }

    bool StartVipContract() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }

        auto backendSpawns = WorldDataCache::Instance().FindSpawns("contract", "vip");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 7)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            activeTitle = sp->label.empty() ? "SecuroServ VIP Contract" : sp->label;
            targetPos = Vector3(sp->x, sp->y, sp->z);
            pendingCashReward = 85000;
            guardCount = sp->guards > 0 ? sp->guards : 5;
        } else {
            static const struct { const char* name; Vector3 pos; int64_t pay; } kSites[] = {
                {"Cypress Flats Arms Stash", Vector3(820.2f, -2116.8f, 29.3f), 75000},
                {"Vinewood Hills Cartel Deal", Vector3(-175.4f, 502.3f, 137.4f), 95000},
                {"LSIA Hangar Contraband", Vector3(-1024.5f, -3012.2f, 13.9f), 85000},
                {"La Mesa Syndicate Warehouse", Vector3(954.1f, -1553.6f, 30.8f), 110000},
                {"La Puerta Scrapyard Drop", Vector3(-639.580f, -1637.266f, 24.082f), 65000},
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 7) % 5);
            activeTitle = kSites[idx].name;
            targetPos = kSites[idx].pos;
            pendingCashReward = kSites[idx].pay;
            guardCount = 5;
        }
        activeType = ContractType::VipElimination;
        activeContact = "SecuroServ";
        pendingRpReward = 1500;
        stage = 0;

        SetObjectiveBlip(targetPos, 303, 1, activeTitle);
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        natives::Notify("~b~SecuroServ Contract:~s~ " + activeTitle + "\nClear the syndicate and grab the cash.");
        return true;
    }

    // Gerald: Pier Pressure / Meth Sweep
    bool StartGeraldMission() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        auto backendSpawns = WorldDataCache::Instance().FindSpawns("contract", "gerald");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 5)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            activeTitle = sp->label.empty() ? "Gerald: Package" : sp->label;
            targetPos = Vector3(sp->x, sp->y, sp->z);
            guardCount = sp->guards > 0 ? sp->guards : 2;
        } else {
            static const struct { const char* name; Vector3 pos; } kSites[] = {
                {"Gerald: Pier Pressure", Vector3(-1644.1f, -1095.5f, 13.0f)},
                {"Gerald: Strawberry Deal", Vector3(-145.745f, -1167.937f, 24.282f)},
                {"Gerald: Cypress Deal Bust", Vector3(906.8f, -2169.3f, 30.5f)},
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 5) % 3);
            activeTitle = kSites[idx].name;
            targetPos = kSites[idx].pos;
            guardCount = 2;
        }
        activeType = ContractType::ContactPackage;
        activeContact = "Gerald";
        dropoffPos = Vector3(-56.2f, -1289.8f, 29.2f); // Gerald's Strawberry apartment
        pendingCashReward = 45000;
        pendingRpReward = 1200;
        stage = 0;

        SetObjectiveBlip(targetPos, 496, 2, activeTitle);
        natives::Notify("~g~Gerald:~s~ Hit the dealers, grab the product, and bring it to my place in Strawberry.");
        return true;
    }

    // Simeon: Repo Work (steal guarded car -> Premium Deluxe Motorsport)
    bool StartSimeonRepo() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        auto backendSpawns = WorldDataCache::Instance().FindSpawns("contract", "simeon");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 9)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            activeTitle = sp->label.empty() ? "Simeon Repo" : sp->label;
            targetPos = Vector3(sp->x, sp->y, sp->z);
            targetVehicleModel = Joaat(sp->model.empty() ? "zentorno" : sp->model.c_str());
        } else {
            static const struct { const char* label; const char* model; Vector3 pos; } kRepos[] = {
                {"Simeon Repo: Zentorno", "zentorno", Vector3(750.5f, -1322.3f, 26.28f)},
                {"Simeon Repo: Turismo R", "turismor", Vector3(331.9f, -974.9f, 30.0f)},
                {"Simeon Repo: Pariah", "pariah", Vector3(-146.0f, -1270.0f, 28.31f)},
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 9) % 3);
            activeTitle = kRepos[idx].label;
            targetPos = kRepos[idx].pos;
            targetVehicleModel = Joaat(kRepos[idx].model);
        }
        activeType = ContractType::SimeonRepoCar;
        activeContact = "Simeon";
        dropoffPos = Vector3(-55.568f, -1093.845f, 25.36f); // Exterior PDM lot
        if (const auto* s = WorldDataCache::Instance().FindSpawn("contract", "simeon_dropoff")) {
            dropoffPos = Vector3(s->x, s->y, s->z);
        }
        pendingCashReward = 55000;
        pendingRpReward = 1400;
        guardCount = 1;
        stage = 0;

        SetObjectiveBlip(targetPos, 225, 2, activeTitle);
        natives::Notify("~g~Simeon:~s~ My friend! Repo that target vehicle and bring it to Premium Deluxe Motorsport!");
        return true;
    }

    // Martin Madrazo: Cartel Hit
    bool StartMadrazoHit() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        auto backendSpawns = WorldDataCache::Instance().FindSpawns("contract", "madrazo");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 3)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            activeTitle = sp->label.empty() ? "Madrazo: Cartel Hit" : sp->label;
            targetPos = Vector3(sp->x, sp->y, sp->z);
            guardCount = sp->guards > 0 ? sp->guards : 6;
        } else {
            static const struct { const char* name; Vector3 pos; } kHits[] = {
                {"Madrazo: Vinewood Cartel Hit", Vector3(-1535.2f, 134.5f, 55.6f)},
                {"Madrazo: Observatory Ambush", Vector3(-425.6f, 1123.4f, 325.9f)},
                {"Madrazo: Quarry Execution", Vector3(2946.4f, 2796.2f, 40.8f)},
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 3) % 3);
            activeTitle = kHits[idx].name;
            targetPos = kHits[idx].pos;
            guardCount = 6;
        }
        activeType = ContractType::MadrazoHit;
        activeContact = "Martin Madrazo";
        pendingCashReward = 80000;
        pendingRpReward = 1800;
        stage = 0;

        SetObjectiveBlip(targetPos, 432, 1, activeTitle);
        natives::Notify("~r~Martin Madrazo:~s~ Eliminate the traitor and his bodyguards. Leave no witnesses.");
        return true;
    }

    // Agent 14: Arms Interception
    bool StartAgent14Arms() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        activeType = ContractType::ContactPackage;
        activeContact = "Agent 14";
        activeTitle = "Agent 14: Arms Interception";
        targetPos = Vector3(1729.4f, 3313.6f, 41.2f); // Sandy Shores Airfield
        dropoffPos = Vector3(846.2f, -2364.5f, 30.3f); // Cypress Docks drop
        pendingCashReward = 95000;
        pendingRpReward = 2100;
        guardCount = 6;
        stage = 0;

        SetObjectiveBlip(targetPos, 557, 1, activeTitle);
        natives::Notify("~b~Agent 14:~s~ Rival gunrunners at Sandy Shores Airfield. Take them out and secure the weapons crate.");
        return true;
    }

    // Lester: Fleeca Courier Mini-Heist
    bool StartLesterHeist() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        activeType = ContractType::ContactPackage;
        activeContact = "Lester";
        activeTitle = "Lester: Fleeca Bearer Bonds";
        targetPos = Vector3(-2962.5f, 482.8f, 15.7f); // Great Ocean Fleeca Bank
        dropoffPos = Vector3(707.1f, -966.9f, 30.4f); // Lester's Garment Factory
        pendingCashReward = 165000;
        pendingRpReward = 3200;
        guardCount = 7;
        stage = 0;

        SetObjectiveBlip(targetPos, 500, 2, activeTitle);
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        natives::Notify("~b~Lester:~s~ Heavy armed security outside Fleeca Great Ocean. Hit the courier, grab the bonds, bring them to my factory!");
        return true;
    }

    bool StartBusinessSetup(SessionHost& host, const std::string& bizId) {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        const auto* def = FindPropertyDef(bizId);
        auto* biz = host.profile.FindBusiness(bizId);
        if (!def || !biz || !biz->owned) return false;
        if (biz->setupComplete) {
            natives::Notify("~g~" + def->name + " is already set up and active.");
            return false;
        }

        activeType = ContractType::BusinessSetup;
        activeBizId = bizId;
        dropoffPos = SnapDropoffToRoad(
            (def->vehicleDropoffPos.x != 0.0f || def->vehicleDropoffPos.y != 0.0f)
                ? def->vehicleDropoffPos
                : Vector3(def->exteriorPos.x, def->exteriorPos.y - 7.5f, def->exteriorPos.z),
            def->businessType == "hangar");
        pendingCashReward = 35000;
        pendingRpReward = 1500;
        spawnAttempted = false;
        stage = 0;

        if (def->businessType == "bunker") {
            activeContact = "Agent 14";
            activeTitle = "Bunker Setup: Mobile Equipment";
            targetPos = Vector3(1196.4f, 2655.8f, 37.8f); // Route 68 Harmony
            targetVehicleModel = Joaat("dloader");
            activeEnemyModel = "s_m_m_armoured_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
            guardCount = 5;
            setupBriefing = "~b~Agent 14:~s~ Steal the Mobile Equipment Truck on Route 68 and deliver it to " + def->name + " to start manufacturing.";
        } else if (def->businessType == "nightclub") {
            activeContact = "Tony Prince";
            activeTitle = "Nightclub Setup: Sound Equipment";
            targetPos = Vector3(842.5f, -2142.3f, 29.4f); // Cypress Flats warehouse
            targetVehicleModel = Joaat("pbus2");
            activeEnemyModel = "g_m_y_lost_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~p~Tony Prince:~s~ The Lost MC grabbed our Festival Sound Rig in Cypress Flats! Steal it back and bring it to " + def->name + ".";
        } else if (def->businessType == "office") {
            activeContact = "SecuroServ";
            activeTitle = "Executive Setup: SecuroServ Servers";
            targetPos = Vector3(954.1f, -1553.6f, 30.8f); // La Mesa
            targetVehicleModel = Joaat("rumpo3");
            activeEnemyModel = "g_m_m_armboss_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
            guardCount = 5;
            setupBriefing = "~b~SecuroServ:~s~ Intercept the encrypted server van in La Mesa and deliver it to " + def->name + ".";
        } else if (def->businessType == "agency") {
            activeContact = "Franklin";
            activeTitle = "Agency Setup: Armored SUV & Comms";
            targetPos = Vector3(-1648.3f, -1089.5f, 13.0f); // Del Perro Pier
            targetVehicleModel = Joaat("jubilee");
            activeEnemyModel = "g_m_m_chiboss_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~b~Agency:~s~ Recover the outfitted Agency SUV from the Triad crew at Del Perro Pier and bring it to " + def->name + ".";
        } else if (def->businessType == "garment") {
            activeContact = "Pavel";
            activeTitle = "Garment Factory Setup: FIB Tech Van";
            targetPos = Vector3(1372.5f, -2078.2f, 52.0f); // El Burro Heights
            targetVehicleModel = Joaat("burrito3");
            activeEnemyModel = "s_m_y_blackops_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
            guardCount = 6;
            setupBriefing = "~b~Garment Factory:~s~ Hijack the FIB surveillance tech van in El Burro Heights and deliver it to " + def->name + ".";
        } else if (def->businessType == "arcade") {
            activeContact = "Lester";
            activeTitle = "Arcade Setup: Classic Cabinets";
            targetPos = Vector3(820.2f, -2116.8f, 29.3f); // Cypress Flats
            targetVehicleModel = Joaat("mule3");
            activeEnemyModel = "g_m_y_mexgoon_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~b~Lester:~s~ Steal the box truck full of arcade cabinets from the Vagos in Cypress Flats and deliver it to " + def->name + "!";
        } else if (def->businessType == "salvage") {
            activeContact = "Yusuf";
            activeTitle = "Salvage Yard Setup: Tow Truck Rig";
            targetPos = Vector3(472.2f, -1895.4f, 26.1f); // Rancho
            targetVehicleModel = Joaat("towtruck");
            activeEnemyModel = "g_m_y_lost_02";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~Salvage Yard:~s~ Boost the heavy Tow Truck in Rancho and haul it straight to " + def->name + "!";
        } else if (def->businessType == "bail") {
            activeContact = "Maude";
            activeTitle = "Bail Office Setup: Prisoner Transport Van";
            targetPos = Vector3(730.2f, -1088.9f, 22.2f); // La Mesa
            targetVehicleModel = Joaat("rumpo3");
            activeEnemyModel = "g_m_m_mexboss_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~Bail Office:~s~ Recover the armored transport van in La Mesa and deliver it to " + def->name + "!";
        } else if (def->businessType == "facility") {
            activeContact = "Lester";
            activeTitle = "Facility Setup: Tactical Command Truck";
            targetPos = Vector3(1729.4f, 3313.6f, 41.2f); // Sandy Shores Airfield
            targetVehicleModel = Joaat("insurgent2");
            activeEnemyModel = "s_m_y_blackops_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
            guardCount = 6;
            setupBriefing = "~b~Lester:~s~ Steal the tactical Insurgent from the mercenaries at Sandy Shores Airfield and deliver it to " + def->name + "!";
        } else if (def->businessType == "freakshop") {
            activeContact = "Dax";
            activeTitle = "Acid Lab Setup: Brickade 6x6 Lab";
            targetPos = Vector3(1396.0f, 3601.5f, 34.9f); // Sandy Shores exterior lot
            targetVehicleModel = Joaat("brickade2");
            activeEnemyModel = "g_m_y_lost_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 6;
            setupBriefing = "~p~Dax:~s~ The Lost MC parked a Brickade 6x6 in Sandy Shores — smash their camp and bring it to " + def->name + "!";
        } else if (def->businessType == "hangar") {
            activeContact = "Ron";
            activeTitle = "Hangar Setup: Smuggler Aircraft";
            targetPos = Vector3(1724.5f, 3267.8f, 41.2f); // Sandy Shores Airfield
            targetVehicleModel = Joaat("cuban800");
            activeEnemyModel = "g_m_y_lost_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
            guardCount = 5;
            setupBriefing = "~y~Ron:~s~ Clear out the rival crew at Sandy Shores Airfield and fly their Cuban 800 to " + def->name + "!";
        } else if (def->businessType == "mc_cocaine") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Cocaine Lockup Equipment";
            targetPos = Vector3(1382.0f, 3595.0f, 34.9f); // Sandy Shores exterior road/lot
            targetVehicleModel = Joaat("rumpo3");
            activeEnemyModel = "g_m_y_mexgoon_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Rival crew in Sandy Shores has our cutting & pressing gear. Steal it and deliver it to " + def->name + "!";
        } else if (def->businessType == "mc_meth") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Meth Lab Precursors";
            targetPos = Vector3(-189.2f, 6268.4f, 31.5f); // Paleto Bay
            targetVehicleModel = Joaat("burrito3");
            activeEnemyModel = "g_m_y_lost_02";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Intercept the chemical precursor van in Paleto Bay and deliver it to " + def->name + "!";
        } else if (def->businessType == "mc_weed") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Hydroponic Grow Rig";
            targetPos = Vector3(2432.5f, 4988.0f, 46.2f); // O'Neil Farm exterior driveway
            targetVehicleModel = Joaat("mule");
            activeEnemyModel = "g_m_y_ballaeast_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Grab the truck loaded with grow lamps in Grapeseed and haul it to " + def->name + "!";
        } else if (def->businessType == "mc_cash" || def->businessType == "mc_forgery") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Printing Presses";
            targetPos = Vector3(730.2f, -1088.9f, 22.2f); // La Mesa
            targetVehicleModel = Joaat("boxville");
            activeEnemyModel = "g_m_m_armboss_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Steal the printing press van in La Mesa and haul it straight to " + def->name + "!";
        } else {
            activeContact = "SecuroServ";
            activeTitle = "Business Setup: " + def->name;
            targetPos = Vector3(730.2f, -1088.9f, 22.2f);
            targetVehicleModel = Joaat("granger");
            activeEnemyModel = "g_m_y_lost_01";
            activeEnemyWeapon = "WEAPON_SMG";
            guardCount = 4;
            setupBriefing = "~b~Setup Mission:~s~ Recover the equipment vehicle and deliver it to " + def->name + ".";
        }

        // Override setup spawn/vehicle from lso_backend data/spawns.tsv when available
        if (const auto* sp = WorldDataCache::Instance().FindSpawn("setup", def->businessType)) {
            targetPos = Vector3(sp->x, sp->y, sp->z);
            if (!sp->model.empty()) targetVehicleModel = Joaat(sp->model.c_str());
            if (sp->guards > 0) guardCount = sp->guards;
            if (!sp->enemyModel.empty()) activeEnemyModel = sp->enemyModel;
            if (!sp->weapon.empty()) activeEnemyWeapon = sp->weapon;
            if (!sp->label.empty()) activeTitle = sp->label;
        }

        SetObjectiveBlip(targetPos, 478, 5, activeTitle);
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        natives::Notify(setupBriefing);
        Log("Started Business Setup Mission: %s (%s)", activeTitle.c_str(), bizId.c_str());
        BackendClient::Instance().Script(ScriptLoader::RockstarScriptForSetup(bizId),
                                         "START_SETUP", "OK", activeTitle);
        BackendClient::Instance().State("MISSION", activeTitle);
        return true;
    }

    bool StartBusinessResupply(SessionHost& host, const std::string& bizId) {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        const auto* def = FindPropertyDef(bizId);
        auto* biz = host.profile.FindBusiness(bizId);
        if (!def || !biz || !biz->owned) return false;
        if (!biz->setupComplete) {
            natives::Notify("~y~Complete the Setup Mission for " + def->name + " first.");
            return false;
        }

        auto backendSpawns = WorldDataCache::Instance().FindSpawns("resupply", "pickup");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 11)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            targetPos = Vector3(sp->x, sp->y, sp->z);
            guardCount = sp->guards > 0 ? sp->guards : 2;
        } else {
            static const Vector3 kPickups[] = {
                Vector3(1208.5f, -3114.6f, 5.5f),
                Vector3(2433.8f, 4968.9f, 46.2f),
                Vector3(-568.5f, 5332.1f, 70.2f),
                Vector3(3633.417f, 3770.599f, 27.516f),
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 11) % 4);
            targetPos = kPickups[idx];
            guardCount = 2;
        }
        activeType = ContractType::BusinessResupply;
        activeBizId = bizId;
        activeTitle = "Resupply: " + def->name;
        dropoffPos = SnapDropoffToRoad(
            (def->vehicleDropoffPos.x != 0.0f || def->vehicleDropoffPos.y != 0.0f)
                ? def->vehicleDropoffPos
                : Vector3(def->exteriorPos.x, def->exteriorPos.y - 7.5f, def->exteriorPos.z),
            def->businessType == "hangar");
        pendingCashReward = 15000;
        pendingRpReward = 1000;
        guardCount = 4;
        stage = 0;

        SetObjectiveBlip(targetPos, 478, 5, "Steal Supplies");
        natives::Notify("~y~Resupply Run:~s~ Steal the marked supplies and return them to " + def->name);
        return true;
    }

    bool StartBusinessSell(SessionHost& host, const std::string& bizId) {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        const auto* def = FindPropertyDef(bizId);
        auto* biz = host.profile.FindBusiness(bizId);
        if (!def || !biz || !biz->owned) return false;
        if (!biz->setupComplete) {
            natives::Notify("~y~Complete the Setup Mission for " + def->name + " first.");
            return false;
        }
        if (biz->stock < 5.0f) {
            natives::Notify("~y~Not enough stock to sell yet (need at least 5%).");
            return false;
        }

        auto backendSpawns = WorldDataCache::Instance().FindSpawns("sell", "buyer");
        if (!backendSpawns.empty()) {
            size_t idx = static_cast<size_t>((natives::GET_GAME_TIMER() / 13)) % backendSpawns.size();
            const auto* sp = backendSpawns[idx];
            dropoffPos = Vector3(sp->x, sp->y, sp->z);
        } else {
            static const Vector3 kBuyers[] = {
                Vector3(50.92f, -2560.01f, 6.0f),
                Vector3(-1074.852f, -1257.452f, 5.694f),
                Vector3(901.936f, -1019.426f, 34.967f),
                Vector3(-426.279f, 180.904f, 80.686f),
            };
            int idx = static_cast<int>((natives::GET_GAME_TIMER() / 13) % 4);
            dropoffPos = kBuyers[idx];
        }
        activeType = ContractType::BusinessSell;
        activeBizId = bizId;
        activeTitle = "Sell Stock: " + def->name;
        targetPos = SnapDropoffToRoad(
            (def->vehicleDropoffPos.x != 0.0f || def->vehicleDropoffPos.y != 0.0f)
                ? def->vehicleDropoffPos
                : def->exteriorPos,
            false);
        pendingCashReward = static_cast<int64_t>((biz->stock / 100.0f) * def->maxStockValue);
        pendingRpReward = static_cast<int64_t>(500 + biz->stock * 25.0f);
        spawnAttempted = false;
        stage = 0;

        const char* sellVehName = "speedo4";
        if (def->businessType == "bunker" || def->businessType == "facility") sellVehName = "insurgent2";
        else if (def->businessType == "nightclub") sellVehName = (biz->stock > 60.0f) ? "mule4" : "speedo4";
        else if (def->businessType == "freakshop") sellVehName = "brickade2";
        else if (def->businessType.rfind("mc_", 0) == 0) sellVehName = "boxville";
        else if (def->businessType == "office" || def->businessType == "agency" || def->businessType == "garment") sellVehName = "rumpo3";
        else if (def->businessType == "salvage") sellVehName = "towtruck";
        else if (def->businessType == "hangar") sellVehName = "mule";

        targetVehicleModel = Joaat(sellVehName);
        if (!natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel)) targetVehicleModel = Joaat("mule");

        SetObjectiveBlip(targetPos, 477, 5, "Delivery Vehicle");
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        natives::Notify("~g~Sell Mission Started!~s~ Head to your business to pick up the delivery vehicle (~g~$" +
                        std::to_string(pendingCashReward) + "~s~).");
        BackendClient::Instance().State("MISSION", activeTitle);
        return true;
    }

    // Authentic GTA Online Business Defense / Police Bust / Rival Gang Raid!
    bool StartBusinessDefend(SessionHost& host, const std::string& bizId, bool triggeredAutomatically = false) {
        if (IsActive()) {
            if (!triggeredAutomatically) natives::Notify("~y~Finish or cancel your active job first.");
            return false;
        }
        if (!OfflineSettings::Instance().enableBusinessRaids) {
            if (!triggeredAutomatically) natives::Notify("~y~Business Raids are disabled in Preferences / settings.ini.");
            return false;
        }
        const auto* def = FindPropertyDef(bizId);
        auto* biz = host.profile.FindBusiness(bizId);
        if (!def || !biz || !biz->owned || !biz->setupComplete) {
            if (!triggeredAutomatically) natives::Notify("~y~Business must be owned and set up before it can be raided.");
            return false;
        }

        bool copsEnabled = OfflineSettings::Instance().enableCops;
        isPoliceRaid = copsEnabled &&
                       (def->businessType.rfind("mc_", 0) == 0 || def->businessType == "nightclub" || def->businessType == "freakshop");

        activeType = ContractType::BusinessDefend;
        activeBizId = bizId;
        targetPos = def->exteriorPos;
        pendingCashReward = 30000;
        pendingRpReward = 2000;
        guardCount = 6;
        stage = 0;
        raidDeadlineMs = natives::GET_GAME_TIMER() + 240000; // 4 minutes to clear the raid

        if (isPoliceRaid) {
            activeContact = (def->businessType == "nightclub") ? "Tony Prince" : "LJT";
            activeTitle = "POLICE BUST: Defend " + def->name;
            activeEnemyModel = "s_m_y_swat_01";
            activeEnemyWeapon = "WEAPON_CARBINERIFLE";
        } else {
            activeContact = (def->businessType == "bunker") ? "Agent 14" : "SecuroServ";
            activeTitle = "RIVAL RAID: Defend " + def->name;
            activeEnemyModel = "g_m_y_lost_01";
            activeEnemyWeapon = "WEAPON_SMG";
        }

        justTriggeredRaidBizId = bizId;
        SetObjectiveBlip(targetPos, 161, 1, activeTitle);
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        if (isPoliceRaid) {
            natives::Notify("~r~POLICE RAID!~s~ LSPD & SWAT are busting ~y~" + def->name +
                            "~s~! Eliminate the raid squad before they seize your stock!");
        } else {
            natives::Notify("~r~BUSINESS UNDER ATTACK!~s~ Rival raiders are hitting ~y~" + def->name +
                            "~s~! Wipe them out to save your stock!");
        }
        BackendClient::Instance().Script(isPoliceRaid ? "gb_biker_contraband_defend" : "gb_gunrunning_defend",
                                         "START_DEFEND", "OK", activeTitle);
        BackendClient::Instance().State("MISSION", activeTitle);
        return true;
    }

    int CountAliveEnemies() const {
        int alive = 0;
        for (Ped g : enemies) {
            if (natives::DOES_ENTITY_EXIST(g) && !natives::IS_ENTITY_DEAD(g)) alive++;
        }
        return alive;
    }

    void CompleteJob(SessionHost& host) {
        host.profile.contractsCompleted++;
        host.GrantReward(pendingCashReward, pendingRpReward, activeTitle, true);
        natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
        Cleanup();
    }

    void Tick(SessionHost& host, bool inPseudoOnline, bool inInterior = false) {
        if (!inPseudoOnline) return;

        // Automatic periodic business raid check (every ~12 minutes outdoors when enabled in settings.ini)
        if (!IsActive()) {
            if (OfflineSettings::Instance().enableBusinessRaids && !inInterior) {
                DWORD now = natives::GET_GAME_TIMER();
                if (nextAutoRaidCheckMs == 0) {
                    nextAutoRaidCheckMs = now + 720000; // First raid check after 12 min
                } else if (now >= nextAutoRaidCheckMs) {
                    nextAutoRaidCheckMs = now + 720000;
                    for (const auto& b : host.profile.businesses) {
                        if (b.owned && b.setupComplete && b.stock >= 40.0f) {
                            StartBusinessDefend(host, b.id, true);
                            break;
                        }
                    }
                }
            }
            return;
        }

        // If user turns off raids mid-raid in settings, cleanly cancel active raid
        if (activeType == ContractType::BusinessDefend && !OfflineSettings::Instance().enableBusinessRaids) {
            natives::Notify("~y~Business Raid cancelled (Raids disabled in Preferences).");
            Cleanup();
            return;
        }

        Ped ped = natives::PLAYER_PED_ID();
        Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);

        if (activeType == ContractType::VipElimination) {
            float dist = natives::Distance3D(pPos, targetPos);
            if (stage == 0) {
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, targetPos.z - 1.0f, 0,0,0, 0,0,0, 3.0f,3.0f,1.2f, 220,40,40,150, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 80.0f && enemies.empty()) {
                    SpawnGuardsAt(targetPos, guardCount);
                    natives::Notify("~r~Hostiles spotted!~s~ Clear the area.");
                    stage = 1;
                }
            } else if (stage == 1) {
                if (CountAliveEnemies() == 0) {
                    stage = 2;
                    SetObjectiveBlip(targetPos, 500, 2, "Collect Stash");
                    natives::Notify("~g~Area clear!~s~ Step into the green marker to grab the cash.");
                }
            } else if (stage == 2) {
                float dx = pPos.x - targetPos.x;
                float dy = pPos.y - targetPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - targetPos.z);
                float gz = targetPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, gz - 0.15f, 0,0,0, 0,0,0, 2.5f,2.5f,1.2f, 40,220,90,180, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 3.5f && dz < 6.0f) CompleteJob(host);
            }
        } else if (activeType == ContractType::MadrazoHit) {
            float dist = natives::Distance3D(pPos, targetPos);
            if (stage == 0) {
                if (dist < 85.0f && enemies.empty()) {
                    SpawnGuardsAt(targetPos, guardCount, "g_m_m_mexboss_01", "WEAPON_CARBINERIFLE");
                    natives::Notify("~r~Targets sighted!~s~ Eliminate all cartel members.");
                    stage = 1;
                }
            } else if (stage == 1) {
                if (CountAliveEnemies() == 0) {
                    CompleteJob(host);
                }
            }
        } else if (activeType == ContractType::ContactPackage) {
            if (stage == 0) {
                float dx = pPos.x - targetPos.x;
                float dy = pPos.y - targetPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - targetPos.z);
                float gz = targetPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, gz - 0.15f, 0,0,0, 0,0,0, 2.8f,2.8f,1.2f, 240,200,40,170, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 45.0f && enemies.empty()) {
                    SpawnGuardsAt(targetPos, std::min(guardCount, 2), "g_m_m_armboss_01", "WEAPON_PISTOL", false);
                    natives::Notify("~y~Lookouts near the drop!~s~ Grab the package.");
                }
                if (dist2D < 3.5f && dz < 6.0f) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 500, 2, "Deliver to " + activeContact);
                    natives::Notify("~g~Package secured!~s~ Deliver it to the drop-off.");
                }
            } else if (stage == 1) {
                float dx = pPos.x - dropoffPos.x;
                float dy = pPos.y - dropoffPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dropoffPos.z);
                float gz = dropoffPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(dropoffPos.x, dropoffPos.y, dropoffPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, gz - 0.15f, 0,0,0, 0,0,0, 4.0f,4.0f,1.3f, 40,230,90,180, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 5.0f && dz < 6.0f) CompleteJob(host);
            }
        } else if (activeType == ContractType::SimeonRepoCar) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                if (dist < 90.0f && !spawnAttempted && missionVehicle == 0) {
                    spawnAttempted = true;
                    ScopedBlockingWork blockingGuard;
                    Hash m = (natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel) && natives::IS_MODEL_A_VEHICLE(targetVehicleModel))
                                 ? targetVehicleModel : Joaat("elegy2");
                    if (natives::LoadModel(m, 2500)) {
                        natives::REQUEST_COLLISION_AT_COORD(targetPos.x, targetPos.y, targetPos.z);
                        float vz = targetPos.z;
                        float gz = 0.0f;
                        if (natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE)) vz = gz + 0.35f;
                        missionVehicle = natives::CREATE_VEHICLE(m, targetPos.x, targetPos.y, vz, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(missionVehicle)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(missionVehicle, TRUE, TRUE);
                            natives::ProtectMpVehicle(missionVehicle);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(missionVehicle);
                            natives::SET_VEHICLE_COLOURS(missionVehicle, 27, 0);
                        }
                    }
                    SpawnGuardsAt(targetPos, 1, "a_m_y_business_01", "WEAPON_UNARMED", false, true);
                    natives::Notify("~g~Simeon:~s~ There's the car! Repo it and bring it to my dealership!");
                }
                if (missionVehicle != 0 && natives::DOES_ENTITY_EXIST(missionVehicle)) {
                    if (natives::IS_ENTITY_DEAD(missionVehicle)) {
                        natives::Notify("~r~Repo vehicle destroyed!~s~ Mission failed.");
                        Cleanup();
                        return;
                    }
                    if (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                        stage = 1;
                        SetObjectiveBlip(dropoffPos, 225, 2, "Premium Deluxe Motorsport");
                        natives::Notify("~g~Got the car!~s~ Drive it to Premium Deluxe Motorsport.");
                    }
                }
            } else if (stage == 1) {
                if (!natives::DOES_ENTITY_EXIST(missionVehicle) || natives::IS_ENTITY_DEAD(missionVehicle)) {
                    natives::Notify("~r~Repo vehicle lost!~s~ Mission failed.");
                    Cleanup();
                    return;
                }
                float dx = pPos.x - dropoffPos.x;
                float dy = pPos.y - dropoffPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dropoffPos.z);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 8.0f && dz < 6.0f && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                    ReleaseTurnInVehicle(ped, missionVehicle);
                    CompleteJob(host);
                }
            }
        } else if (activeType == ContractType::BusinessResupply) {
            if (stage == 0) {
                float dx = pPos.x - targetPos.x;
                float dy = pPos.y - targetPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - targetPos.z);
                float gz = targetPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, gz - 0.15f, 0,0,0, 0,0,0, 3.0f,3.0f,1.2f, 240,200,40,170, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 45.0f && enemies.empty()) SpawnGuardsAt(targetPos, std::min(guardCount, 2), "g_m_m_armboss_01", "WEAPON_PISTOL", false);
                if (dist2D < 3.8f && dz < 6.0f) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 478, 2, "Deliver Supplies");
                    natives::Notify("~g~Supplies secured!~s~ Deliver them back to your business.");
                }
            } else if (stage == 1) {
                float dx = pPos.x - dropoffPos.x;
                float dy = pPos.y - dropoffPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dropoffPos.z);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 40,220,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 8.5f && dz < 6.0f) {
                    if (auto* b = host.profile.FindBusiness(activeBizId)) {
                        b->supplies = std::min(100.0f, b->supplies + 50.0f);
                    }
                    host.GrantReward(pendingCashReward, pendingRpReward, "Supplies Delivered (+50%)", true);
                    natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
                    Cleanup();
                }
            }
        } else if (activeType == ContractType::BusinessSell) {
            if (missionVehicle != 0 && (!natives::DOES_ENTITY_EXIST(missionVehicle) || natives::IS_ENTITY_DEAD(missionVehicle))) {
                natives::Notify("~r~Delivery vehicle destroyed!~s~ Sell mission failed.");
                Cleanup();
                return;
            }
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                if (dist < 170.0f && !spawnAttempted && missionVehicle == 0) {
                    spawnAttempted = true;
                    ScopedBlockingWork blockingGuard;
                    Hash m = (natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel) && natives::IS_MODEL_A_VEHICLE(targetVehicleModel))
                                 ? targetVehicleModel : Joaat("mule");
                    if (natives::LoadModel(m, 2500)) {
                        natives::CLEAR_AREA_OF_VEHICLES(targetPos.x, targetPos.y, targetPos.z, 8.0f, FALSE, FALSE, FALSE, FALSE, FALSE);
                        natives::REQUEST_COLLISION_AT_COORD(targetPos.x, targetPos.y, targetPos.z);
                        float vz = targetPos.z;
                        float gz = 0.0f;
                        if (natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE)) vz = gz + 0.4f;
                        missionVehicle = natives::CREATE_VEHICLE(m, targetPos.x, targetPos.y, vz, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(missionVehicle)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(missionVehicle, TRUE, TRUE);
                            natives::ProtectMpVehicle(missionVehicle);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(missionVehicle);
                            natives::SET_VEHICLE_DOORS_LOCKED(missionVehicle, 1);
                        }
                    }
                }
                if (missionVehicle != 0 && natives::DOES_ENTITY_EXIST(missionVehicle) &&
                    natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
                    natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 500, 2, "Stock Delivery Drop-off");
                    natives::Notify("~g~Delivery vehicle boarded!~s~ Drive to the green buyer drop-off.");
                }
            } else {
                float dx = pPos.x - dropoffPos.x;
                float dy = pPos.y - dropoffPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dropoffPos.z);
                if (OfflineSettings::Instance().enableGangWars && dist2D < 85.0f && enemies.empty()) {
                    SpawnGuardsAt(dropoffPos, 4, "g_m_m_armboss_01", "WEAPON_SMG");
                    natives::Notify("~r~Rival crew ambushed the drop-off!~s~ Push through and deliver the stock!");
                }
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.5f,6.5f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                bool inDeliveryVeh = (missionVehicle == 0) ||
                    (natives::DOES_ENTITY_EXIST(missionVehicle) &&
                     natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
                     natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle);
                if (dist2D < 8.5f && dz < 6.0f && inDeliveryVeh) {
                    ReleaseTurnInVehicle(ped, missionVehicle);
                    if (auto* b = host.profile.FindBusiness(activeBizId)) b->stock = 0.0f;
                    CompleteJob(host);
                }
            }
        } else if (activeType == ContractType::BusinessDefend) {
            DWORD now = natives::GET_GAME_TIMER();
            // Fail if player dies or raid timer runs out
            if (natives::IS_ENTITY_DEAD(ped) || (raidDeadlineMs != 0 && now >= raidDeadlineMs)) {
                if (auto* b = host.profile.FindBusiness(activeBizId)) {
                    b->stock = std::max(0.0f, b->stock - 35.0f);
                    b->supplies = std::max(0.0f, b->supplies - 25.0f);
                    host.dirty = true;
                    host.SaveNow();
                }
                natives::Notify(isPoliceRaid
                    ? "~r~BUSTED!~s~ LSPD seized 35% of your business stock!"
                    : "~r~RAID FAILED!~s~ Rival crew looted 35% of your business stock!");
                Cleanup();
                return;
            }

            float dist = natives::Distance3D(pPos, targetPos);
            if (stage == 0) {
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, targetPos.z - 1.0f, 0,0,0, 0,0,0, 5.0f,5.0f,1.4f, 235,35,35,160, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 105.0f && !spawnAttempted && enemies.empty()) {
                    spawnAttempted = true;
                    ScopedBlockingWork blockingGuard;
                    // Spawn 2 raid vehicles (LSPD cruisers for busts or armored gang trucks for rival raids)
                    const char* vehName = isPoliceRaid ? "police3" : "gburrito2";
                    Hash vm = Joaat(vehName);
                    if (!natives::IS_MODEL_IN_CDIMAGE(vm) || !natives::IS_MODEL_A_VEHICLE(vm)) vm = Joaat("granger");
                    if (natives::LoadModel(vm, 2500)) {
                        static const float vOff[2][2] = {{6.5f, 3.5f}, {-6.5f, -3.5f}};
                        for (int k = 0; k < 2; ++k) {
                            float vx = targetPos.x + vOff[k][0];
                            float vy = targetPos.y + vOff[k][1];
                            float vz = targetPos.z;
                            float gz = 0.0f;
                            if (natives::GET_GROUND_Z_FOR_3D_COORD(vx, vy, targetPos.z + 10.0f, &gz, FALSE)) vz = gz + 0.35f;
                            Vehicle rv = natives::CREATE_VEHICLE(vm, vx, vy, vz, k == 0 ? 45.0f : 225.0f, FALSE, FALSE);
                            if (natives::DOES_ENTITY_EXIST(rv)) {
                                natives::SET_ENTITY_AS_MISSION_ENTITY(rv, TRUE, TRUE);
                                natives::SET_VEHICLE_ON_GROUND_PROPERLY(rv);
                                extraVehicles.push_back(rv);
                            }
                        }
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(vm);
                    }
                    SpawnGuardsAt(targetPos, guardCount, activeEnemyModel.c_str(), activeEnemyWeapon.c_str(), false);
                    if (isPoliceRaid && OfflineSettings::Instance().enableCops) {
                        natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 2, FALSE);
                        natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
                    }
                    natives::Notify(isPoliceRaid
                        ? "~r~SWAT & LSPD on scene!~s~ Eliminate all officers to save your stock!"
                        : "~r~Raiders on scene!~s~ Wipe them out to defend your business!");
                    stage = 1;
                }
            } else if (stage == 1) {
                int remaining = CountAliveEnemies();
                DWORD remSec = (raidDeadlineMs > now) ? ((raidDeadlineMs - now) / 1000) : 0;
                activeTitle = (isPoliceRaid ? "POLICE BUST (" : "RIVAL RAID (") +
                              std::to_string(remaining) + " left · " + std::to_string(remSec) + "s)";
                if (remaining == 0) {
                    natives::Notify("~g~BUSINESS DEFENDED!~s~ Your stock is 100% safe!");
                    CompleteJob(host);
                }
            }
        } else if (activeType == ContractType::BusinessSetup) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                if (dist < 110.0f && !spawnAttempted && missionVehicle == 0) {
                    spawnAttempted = true;
                    ScopedBlockingWork blockingGuard;
                    Hash m = (natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel) && natives::IS_MODEL_A_VEHICLE(targetVehicleModel))
                                 ? targetVehicleModel : Joaat("mule");
                    if (natives::LoadModel(m, 3000)) {
                        natives::REQUEST_COLLISION_AT_COORD(targetPos.x, targetPos.y, targetPos.z);
                        float vz = targetPos.z;
                        float gz = 0.0f;
                        if (natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE)) {
                            vz = gz + 0.45f;
                        }
                        missionVehicle = natives::CREATE_VEHICLE(m, targetPos.x, targetPos.y, vz, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(missionVehicle)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(missionVehicle, TRUE, TRUE);
                            natives::ProtectMpVehicle(missionVehicle);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(missionVehicle);
                        }
                    }
                    SpawnGuardsAt(targetPos, guardCount, activeEnemyModel.c_str(), activeEnemyWeapon.c_str(), false);
                    natives::Notify("~y~Equipment spotted!~s~ Clear the guards and steal the vehicle.");
                }
                if (missionVehicle != 0 && natives::DOES_ENTITY_EXIST(missionVehicle)) {
                    if (natives::IS_ENTITY_DEAD(missionVehicle)) {
                        natives::Notify("~r~Setup vehicle destroyed!~s~ Mission failed.");
                        Cleanup();
                        return;
                    }
                    if (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                        stage = 1;
                        const auto* def = FindPropertyDef(activeBizId);
                        std::string destName = def ? def->name : "Business";
                        SetObjectiveBlip(dropoffPos, 478, 2, "Deliver to " + destName);
                        natives::Notify("~g~Equipment secured!~s~ Deliver it to ~b~" + destName + "~s~.");
                    }
                }
            } else if (stage == 1) {
                if (!natives::DOES_ENTITY_EXIST(missionVehicle) || natives::IS_ENTITY_DEAD(missionVehicle)) {
                    natives::Notify("~r~Setup vehicle lost!~s~ Mission failed.");
                    Cleanup();
                    return;
                }
                float dx = pPos.x - dropoffPos.x;
                float dy = pPos.y - dropoffPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dropoffPos.z);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.5f,6.5f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < 10.0f && dz < 6.0f && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                    ReleaseTurnInVehicle(ped, missionVehicle);
                    std::string completedId = activeBizId;
                    host.CompleteBusinessSetup(completedId);
                    justCompletedSetupBizId = completedId;
                    CompleteJob(host);
                    natives::Notify("~g~Setup Complete!~s~ Staff hired, interior upgraded, and initial supplies stocked to 100%.");
                }
            }
        }
    }
};

} // namespace lso
