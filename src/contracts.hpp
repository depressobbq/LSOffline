#pragma once

#include "backend_client.hpp"
#include "natives.hpp"
#include "script_loader.hpp"
#include "session_host.hpp"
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
    BusinessSetup     // Authentic GTAO Setup Mission to stage interior, staff & production
};

// Host-Authoritative Mission & Contact Contract Engine
class ContractManager {
public:
    ContractType activeType = ContractType::None;
    std::string activeTitle;
    std::string activeContact;
    std::string activeBizId;
    std::string justCompletedSetupBizId;
    std::string setupBriefing;
    int stage = 0;
    Vector3 targetPos;
    Vector3 dropoffPos;
    Hash targetVehicleModel = 0;
    Vehicle missionVehicle = 0;
    int guardCount = 5;
    int64_t pendingCashReward = 0;
    int64_t pendingRpReward = 0;

    Blip objectiveBlip = 0;
    std::vector<Ped> enemies;
    Hash enemyRelGroup = 0;
    bool relGroupInit = false;

    bool IsActive() const { return activeType != ContractType::None; }

    void EnsureRelGroup() {
        if (relGroupInit) return;
        natives::ADD_RELATIONSHIP_GROUP("LSO_SYNDICATE", &enemyRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, enemyRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, Joaat("PLAYER"), enemyRelGroup);
        relGroupInit = true;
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
        activeType = ContractType::None;
        activeTitle.clear();
        activeContact.clear();
        activeBizId.clear();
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

    void SpawnGuardsAt(const Vector3& center, int count, const char* modelName = "g_m_m_armboss_01", const char* weaponName = "WEAPON_SMG") {
        EnsureRelGroup();
        Hash guardModel = Joaat(modelName);
        if (!natives::LoadModel(guardModel, 3000)) return;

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
                natives::SET_PED_RELATIONSHIP_GROUP_HASH(g, enemyRelGroup);
                natives::GIVE_WEAPON_TO_PED(g, Joaat(weaponName), 300, FALSE, TRUE);
                natives::SET_PED_ACCURACY(g, 38);
                natives::SET_PED_COMBAT_ATTRIBUTES(g, 46, TRUE);
                natives::TASK_COMBAT_PED(g, playerPed, 0, 16);
                enemies.push_back(g);
            }
        }
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(guardModel);
    }

    bool StartVipContract() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }

        static const struct { const char* name; Vector3 pos; int64_t pay; } kSites[] = {
            {"Cypress Flats Arms Stash", Vector3(820.2f, -2116.8f, 29.3f), 75000},
            {"Vinewood Hills Cartel Deal", Vector3(-175.4f, 502.3f, 137.4f), 95000},
            {"LSIA Hangar Contraband", Vector3(-1024.5f, -3012.2f, 13.9f), 85000},
            {"La Mesa Syndicate Warehouse", Vector3(954.1f, -1553.6f, 30.8f), 110000},
            {"Del Perro Pier Drop", Vector3(-1648.3f, -1089.5f, 13.0f), 65000},
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 7) % 5);
        activeType = ContractType::VipElimination;
        activeContact = "SecuroServ";
        activeTitle = kSites[idx].name;
        targetPos = kSites[idx].pos;
        pendingCashReward = kSites[idx].pay;
        pendingRpReward = 1500;
        guardCount = 5;
        stage = 0;

        SetObjectiveBlip(targetPos, 303, 1, activeTitle);
        natives::PLAY_SOUND_FRONTEND(-1, "Event_Start_Text", "GTAO_FM_Events_Soundset", TRUE);
        natives::Notify("~b~SecuroServ Contract:~s~ " + activeTitle + "\nClear the syndicate and grab the cash.");
        return true;
    }

    // Gerald: Pier Pressure / Meth Sweep
    bool StartGeraldMission() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        static const struct { const char* name; Vector3 pos; } kSites[] = {
            {"Gerald: Pier Pressure", Vector3(-1644.1f, -1095.5f, 13.0f)},
            {"Gerald: Rancho Meth Sweep", Vector3(472.2f, -1895.4f, 26.1f)},
            {"Gerald: Cypress Deal Bust", Vector3(906.8f, -2169.3f, 30.5f)},
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 5) % 3);
        activeType = ContractType::ContactPackage;
        activeContact = "Gerald";
        activeTitle = kSites[idx].name;
        targetPos = kSites[idx].pos;
        dropoffPos = Vector3(-56.2f, -1289.8f, 29.2f); // Gerald's Strawberry apartment
        pendingCashReward = 45000;
        pendingRpReward = 1200;
        guardCount = 5;
        stage = 0;

        SetObjectiveBlip(targetPos, 496, 2, activeTitle);
        natives::Notify("~g~Gerald:~s~ Hit the dealers, grab the product, and bring it to my place in Strawberry.");
        return true;
    }

    // Simeon: Repo Work (steal guarded car -> Premium Deluxe Motorsport)
    bool StartSimeonRepo() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        static const struct { const char* label; const char* model; Vector3 pos; } kRepos[] = {
            {"Simeon Repo: Zentorno", "zentorno", Vector3(-1183.5f, -1489.2f, 4.4f)},
            {"Simeon Repo: Turismo R", "turismor", Vector3(-1896.8f, -310.2f, 49.2f)},
            {"Simeon Repo: Pariah", "pariah", Vector3(1148.5f, -777.8f, 57.6f)},
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 9) % 3);
        activeType = ContractType::SimeonRepoCar;
        activeContact = "Simeon";
        activeTitle = kRepos[idx].label;
        targetPos = kRepos[idx].pos;
        dropoffPos = Vector3(-56.4f, -1098.6f, 26.4f); // Premium Deluxe Motorsport
        targetVehicleModel = Joaat(kRepos[idx].model);
        pendingCashReward = 55000;
        pendingRpReward = 1400;
        guardCount = 4;
        stage = 0;

        SetObjectiveBlip(targetPos, 225, 2, activeTitle);
        natives::Notify("~g~Simeon:~s~ My friend! Repo that target vehicle and bring it to Premium Deluxe Motorsport!");
        return true;
    }

    // Martin Madrazo: Cartel Hit
    bool StartMadrazoHit() {
        if (IsActive()) { natives::Notify("~y~Finish or cancel your active job first."); return false; }
        static const struct { const char* name; Vector3 pos; } kHits[] = {
            {"Madrazo: Vinewood Cartel Hit", Vector3(-1535.2f, 134.5f, 55.6f)},
            {"Madrazo: Observatory Ambush", Vector3(-425.6f, 1123.4f, 325.9f)},
            {"Madrazo: Quarry Execution", Vector3(2946.4f, 2796.2f, 40.8f)},
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 3) % 3);
        activeType = ContractType::MadrazoHit;
        activeContact = "Martin Madrazo";
        activeTitle = kHits[idx].name;
        targetPos = kHits[idx].pos;
        pendingCashReward = 80000;
        pendingRpReward = 1800;
        guardCount = 6;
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
        dropoffPos = def->exteriorPos;
        pendingCashReward = 35000;
        pendingRpReward = 1500;
        stage = 0;

        if (def->businessType == "bunker") {
            activeContact = "Agent 14";
            activeTitle = "Bunker Setup: Mobile Equipment";
            targetPos = Vector3(1196.4f, 2655.8f, 37.8f); // Route 68 Harmony
            targetVehicleModel = Joaat("brickade");
            guardCount = 5;
            setupBriefing = "~b~Agent 14:~s~ Steal the Mobile Equipment Truck on Route 68 and deliver it to " + def->name + " to start manufacturing.";
        } else if (def->businessType == "nightclub") {
            activeContact = "Tony Prince";
            activeTitle = "Nightclub Setup: Sound Equipment";
            targetPos = Vector3(842.5f, -2142.3f, 29.4f); // Cypress Flats warehouse
            targetVehicleModel = Joaat("pbus2");
            guardCount = 5;
            setupBriefing = "~p~Tony Prince:~s~ The Lost MC grabbed our Festival Sound Rig in Cypress Flats! Steal it back and bring it to " + def->name + ".";
        } else if (def->businessType == "office") {
            activeContact = "SecuroServ";
            activeTitle = "Executive Setup: SecuroServ Servers";
            targetPos = Vector3(954.1f, -1553.6f, 30.8f); // La Mesa
            targetVehicleModel = Joaat("rumpo3");
            guardCount = 5;
            setupBriefing = "~b~SecuroServ:~s~ Intercept the encrypted server van in La Mesa and deliver it to " + def->name + ".";
        } else if (def->businessType == "hangar") {
            activeContact = "Ron";
            activeTitle = "Hangar Setup: Smuggler Aircraft";
            targetPos = Vector3(1724.5f, 3267.8f, 41.2f); // Sandy Shores Airfield
            targetVehicleModel = Joaat("cuban800");
            guardCount = 5;
            setupBriefing = "~y~Ron:~s~ Clear out the rival crew at Sandy Shores Airfield and fly their Cuban 800 to " + def->name + "!";
        } else if (def->businessType == "mc_cocaine") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Cocaine Lockup Equipment";
            targetPos = Vector3(1392.4f, 3605.2f, 34.9f); // Sandy Shores
            targetVehicleModel = Joaat("rumpo3");
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Rival crew in Sandy Shores has our cutting & pressing gear. Steal it and deliver it to " + def->name + "!";
        } else if (def->businessType == "mc_meth") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Meth Lab Precursors";
            targetPos = Vector3(-189.2f, 6268.4f, 31.5f); // Paleto Bay
            targetVehicleModel = Joaat("burrito3");
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Intercept the chemical precursor van in Paleto Bay and deliver it to " + def->name + "!";
        } else if (def->businessType == "mc_weed") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Hydroponic Grow Rig";
            targetPos = Vector3(2446.8f, 4972.1f, 46.2f); // Grapeseed Farm
            targetVehicleModel = Joaat("mule");
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Grab the truck loaded with grow lamps in Grapeseed and haul it to " + def->name + "!";
        } else if (def->businessType == "mc_cash" || def->businessType == "mc_forgery") {
            activeContact = "LJT";
            activeTitle = "MC Setup: Printing Presses";
            targetPos = Vector3(730.2f, -1088.9f, 22.2f); // La Mesa
            targetVehicleModel = Joaat("boxville");
            guardCount = 5;
            setupBriefing = "~y~LJT:~s~ Steal the printing press van in La Mesa and haul it straight to " + def->name + "!";
        } else {
            activeContact = "SecuroServ";
            activeTitle = "Business Setup: " + def->name;
            targetPos = Vector3(730.2f, -1088.9f, 22.2f);
            targetVehicleModel = Joaat("granger");
            guardCount = 4;
            setupBriefing = "~b~Setup Mission:~s~ Recover the equipment vehicle and deliver it to " + def->name + ".";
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

        static const Vector3 kPickups[] = {
            Vector3(1208.5f, -3114.6f, 5.5f),
            Vector3(2433.8f, 4968.9f, 42.3f),
            Vector3(-568.5f, 5332.1f, 70.2f),
            Vector3(730.2f, -1088.9f, 22.2f),
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 11) % 4);

        activeType = ContractType::BusinessResupply;
        activeBizId = bizId;
        activeTitle = "Resupply: " + def->name;
        targetPos = kPickups[idx];
        dropoffPos = def->exteriorPos;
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

        static const Vector3 kBuyers[] = {
            Vector3(1201.4f, -3253.6f, 5.5f),
            Vector3(-1152.2f, -1564.8f, 4.4f),
            Vector3(1966.5f, 3741.8f, 32.2f),
            Vector3(-1894.2f, 2046.5f, 140.8f),
        };
        int idx = static_cast<int>((natives::GET_GAME_TIMER() / 13) % 4);

        activeType = ContractType::BusinessSell;
        activeBizId = bizId;
        activeTitle = "Sell Stock: " + def->name;
        dropoffPos = kBuyers[idx];
        pendingCashReward = static_cast<int64_t>((biz->stock / 100.0f) * def->maxStockValue);
        pendingRpReward = static_cast<int64_t>(500 + biz->stock * 25.0f);
        stage = 1;

        SetObjectiveBlip(dropoffPos, 500, 2, "Stock Delivery Drop-off");
        natives::Notify("~g~Sell Mission Started!~s~ Deliver stock to the green marker for ~g~$" +
                        std::to_string(pendingCashReward));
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

    void Tick(SessionHost& host, bool inPseudoOnline) {
        if (!inPseudoOnline || !IsActive()) return;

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
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, targetPos.z - 1.0f, 0,0,0, 0,0,0, 2.5f,2.5f,1.2f, 40,220,90,180, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 3.0f) CompleteJob(host);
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
                float dist = natives::Distance3D(pPos, targetPos);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, targetPos.z - 1.0f, 0,0,0, 0,0,0, 2.8f,2.8f,1.2f, 240,200,40,170, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 80.0f && enemies.empty()) {
                    SpawnGuardsAt(targetPos, guardCount, "g_m_m_armboss_01", "WEAPON_CARBINERIFLE");
                    natives::Notify("~r~Guards alerted!~s~ Fight through and grab the package.");
                }
                if (dist < 3.0f) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 500, 2, "Deliver to " + activeContact);
                    natives::Notify("~g~Package secured!~s~ Deliver it to the drop-off.");
                }
            } else if (stage == 1) {
                float dist = natives::Distance3D(pPos, dropoffPos);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 4.0f,4.0f,1.3f, 40,230,90,180, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 4.5f) CompleteJob(host);
            }
        } else if (activeType == ContractType::SimeonRepoCar) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                if (dist < 90.0f && missionVehicle == 0) {
                    Hash m = natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel) ? targetVehicleModel : Joaat("elegy2");
                    if (natives::LoadModel(m, 3000)) {
                        missionVehicle = natives::CREATE_VEHICLE(m, targetPos.x, targetPos.y, targetPos.z, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(missionVehicle)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(missionVehicle, TRUE, TRUE);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(missionVehicle);
                            natives::SET_VEHICLE_COLOURS(missionVehicle, 27, 0);
                        }
                    }
                    SpawnGuardsAt(targetPos, guardCount);
                    natives::Notify("~g~Simeon:~s~ There's the car! Steal it and bring it to my dealership!");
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
                float dist = natives::Distance3D(pPos, dropoffPos);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 7.5f && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                    Vehicle toDelete = missionVehicle;
                    missionVehicle = 0;
                    natives::SET_VEHICLE_FORWARD_SPEED(toDelete, 0.0f);
                    natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
                    natives::SET_ENTITY_COORDS(ped, dropoffPos.x + 2.5f, dropoffPos.y, dropoffPos.z + 0.35f, FALSE, FALSE, FALSE, TRUE);
                    Wait(150);
                    if (natives::DOES_ENTITY_EXIST(toDelete)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(toDelete, TRUE, TRUE);
                        natives::DELETE_VEHICLE(&toDelete);
                    }
                    CompleteJob(host);
                }
            }
        } else if (activeType == ContractType::BusinessResupply) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, targetPos.z - 1.0f, 0,0,0, 0,0,0, 3.0f,3.0f,1.2f, 240,200,40,170, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 65.0f && enemies.empty()) SpawnGuardsAt(targetPos, guardCount);
                if (dist < 3.2f) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 478, 2, "Deliver Supplies");
                    natives::Notify("~g~Supplies secured!~s~ Deliver them back to your business.");
                }
            } else if (stage == 1) {
                float dist = natives::Distance3D(pPos, dropoffPos);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 40,220,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 7.5f) {
                    if (auto* b = host.profile.FindBusiness(activeBizId)) {
                        b->supplies = std::min(100.0f, b->supplies + 50.0f);
                    }
                    host.GrantReward(pendingCashReward, pendingRpReward, "Supplies Delivered (+50%)", true);
                    natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
                    Cleanup();
                }
            }
        } else if (activeType == ContractType::BusinessSell) {
            float dist = natives::Distance3D(pPos, dropoffPos);
            natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
            if (dist < 7.5f) {
                if (auto* b = host.profile.FindBusiness(activeBizId)) b->stock = 0.0f;
                CompleteJob(host);
            }
        } else if (activeType == ContractType::BusinessSetup) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, targetPos);
                if (dist < 110.0f && missionVehicle == 0) {
                    Hash m = natives::IS_MODEL_IN_CDIMAGE(targetVehicleModel) ? targetVehicleModel : Joaat("mule");
                    if (natives::LoadModel(m, 3500)) {
                        natives::REQUEST_COLLISION_AT_COORD(targetPos.x, targetPos.y, targetPos.z);
                        Wait(50);
                        float vz = targetPos.z;
                        float gz = 0.0f;
                        if (natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE)) {
                            vz = gz + 0.5f;
                        }
                        missionVehicle = natives::CREATE_VEHICLE(m, targetPos.x, targetPos.y, vz, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(missionVehicle)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(missionVehicle, TRUE, TRUE);
                            natives::ProtectMpVehicle(missionVehicle);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(missionVehicle);
                        }
                    }
                    SpawnGuardsAt(targetPos, guardCount, "g_m_y_lost_01", "WEAPON_SMG");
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
                float dist = natives::Distance3D(pPos, dropoffPos);
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 1.0f, 0,0,0, 0,0,0, 6.5f,6.5f,1.8f, 40,230,90,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist < 8.0f && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == missionVehicle) {
                    Vehicle toDelete = missionVehicle;
                    missionVehicle = 0;
                    natives::SET_VEHICLE_FORWARD_SPEED(toDelete, 0.0f);
                    natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
                    natives::SET_ENTITY_COORDS(ped, dropoffPos.x + 2.5f, dropoffPos.y, dropoffPos.z + 0.35f, FALSE, FALSE, FALSE, TRUE);
                    Wait(150);
                    if (natives::DOES_ENTITY_EXIST(toDelete)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(toDelete, TRUE, TRUE);
                        natives::DELETE_VEHICLE(&toDelete);
                    }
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
