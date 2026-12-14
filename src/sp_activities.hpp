#pragma once

#include "backend_client.hpp"
#include "mission_passed.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include "settings.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace lso {

struct SpActivitySpot {
    std::string id;
    std::string defaultName;
    std::string scriptName;
    std::string shortDesc;
    int blipSprite = 304;
    int blipColor = 5;
    Vector3 startPos;
    float startHeading = 0.0f;
};

// Playable GTA V Story-Mode-Exclusive Activities (unavailable in GTA Online),
// synced, tracked, and paid out authoritatively by the local `lso_backend` server
// (`data/config/activities.ini` & `data/players/<playerId>.db`).
class SpActivityManager {
public:
    bool active = false;
    std::string activeId;
    std::string activeName;
    std::string activeScript;
    int stage = 0;
    int checkpointIdx = 0;
    DWORD startedAtMs = 0;
    int64_t expectedPayout = 0;
    int64_t expectedRp = 0;

    Vehicle activityVehicle = 0;
    Vehicle secondaryVehicle = 0; // Towed car or armored van
    std::vector<Ped> targets;
    std::vector<Blip> targetBlips;
    Blip objectiveBlip = 0;
    std::vector<Vector3> routePoints;
    Vector3 dropoffPos{};
    bool towedAttached = false;
    bool passengerBoarded = false;
    Hash enemyRelGroup = 0;
    bool relGroupInit = false;

    // Server-synced metadata from `GET_ACTIVITIES`
    std::vector<BackendActivityInfo> serverCatalog;
    std::unordered_map<std::string, BackendActivityInfo> serverById;
    DWORD lastSyncMs = 0;

    // World map blips for all enabled Story Activities
    std::unordered_map<std::string, Blip> worldBlips;
    bool worldBlipsBuilt = false;

    static const std::vector<SpActivitySpot>& Spots() {
        static const std::vector<SpActivitySpot> kSpots = {
            {"hunting",         "Chiliad Wildlife Hunting",        "hunting1.c",       "Track & hunt 4 wild animals in Chiliad Wilderness",    141, 17, {-773.2f,  5598.4f,  33.6f}, 170.0f},
            {"triathlon",       "Vespucci Beach Triathlon",        "triathlonsp.c",    "Swim, cycle, and sprint along Vespucci Beach",         126,  3, {-1245.5f, -1738.0f,  4.0f}, 305.0f},
            {"towing",          "Rancho Impound Towing",           "towing.c",         "Hook illegally parked cars & haul to Rancho Impound",   68, 47, {408.8f,   -1625.2f, 29.3f}, 230.0f},
            {"taxi",            "Downtown Cab Co. Fares",          "taxilauncher.c",   "Pick up & deliver passengers around Los Santos",       198,  5, {896.5f,   -179.4f,  74.7f}, 240.0f},
            {"bail_bond",       "Maude's Bail Bond Bounty",        "bailbond1.c",      "Track & neutralize Blaine County bail jumpers",        303, 44, {2724.5f,  4144.2f,  44.1f}, 270.0f},
            {"street_race",     "Hao's Street Race",               "hao1.c",                 "8-checkpoint midnight street course through LS",       315,  1, {704.5f,   -1088.0f, 22.4f}, 270.0f},
            {"offroad_race",    "Raton Canyon Off-Road Trial",     "offroad_races.c",        "Dirtbike checkpoint run across Raton Canyon",          315, 21, {-1522.861f, 4416.78f,  11.384f}, 250.0f},
            {"submarine_waste", "Sonar Collections Nuclear Waste", "submersible.c",          "Dive in a Kraken sub to recover nuclear barrels",      308, 25, {-1599.2f, 5202.8f,   1.5f}, 300.0f},
            {"base_jump",       "Dom's Extreme Base Jump",         "re_parachute.c",         "Parachute off Mt. Chiliad into the drop zone",          94, 38, {450.2f,   5566.5f, 781.2f}, 260.0f},
            {"armored_truck",   "Armored Security Van Ambush",     "re_securityvan.c",       "Intercept a Gruppe 6 armored van & loot the cash",      67,  2, {218.5f,   -808.2f,  30.7f}, 160.0f},
            {"sea_race",        "Pacific Ocean Sea Race",          "sea_race1.c",            "Seashark ocean buoy circuit off Del Perro",            315,  3, {-1604.0f, -1180.0f,  0.5f}, 235.0f},
            {"stunt_plane",     "Blaine County Stunt Plane Trial", "stunt_plane_races.c",    "Fly a Mallard stunt plane through Alamo Sea rings",    251, 46, {1734.0f,  3285.0f,  41.2f}, 215.0f},
            {"wildlife_photo",  "Wildlife Photography Challenge",  "wildlife_photography.c", "Track & photograph 3 wild animals in Paleto Forest",   184,  2, {-556.0f,  5326.0f,  73.6f},  90.0f},
            {"rampage",         "Blaine County Rampage",           "rampage1.c",             "Clear hostile redneck waves in Sandy Shores",           84,  1, {1975.0f,  3812.0f,  32.4f},  45.0f},
            {"drug_shootout",   "Chiliad Drug Deal Shootout",      "re_deal_gone_wrong.c",   "Clear the cartel deal gone wrong & grab the cash",     500,  2, {-1168.0f, 4926.0f, 222.5f}, 180.0f},
            {"arms_airdrop",    "Arms Trafficking Air Drop",       "trafficking_air.c",      "Fly McKenzie Field Cuban 800 & drop 4 cargo crates",   307,  5, {2133.0f,  4784.0f,  41.0f},  25.0f},
            {"gang_attack",     "Freemode Gang Attack",            "fm_hideout_controler.c", "Clear rival syndicate hideout in Cypress Flats",       310,  1, {870.8577f, -2232.3228f, 29.5508f}, 180.0f},
        };
        return kSpots;
    }

    static const SpActivitySpot* FindSpot(const std::string& id) {
        for (const auto& s : Spots()) {
            if (s.id == id) return &s;
        }
        return nullptr;
    }

    bool IsActive() const { return active; }

    void EnsureRelGroup() {
        if (relGroupInit) return;
        natives::ADD_RELATIONSHIP_GROUP("LSO_SP_ACT_HOSTILE", &enemyRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, enemyRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, Joaat("PLAYER"), enemyRelGroup);
        relGroupInit = true;
    }

    void SyncFromBackend(bool force = false, const std::string& playerId = "") {
        DWORD now = natives::GET_GAME_TIMER();
        if (!force && now - lastSyncMs < 8000) return;
        lastSyncMs = now;

        std::vector<BackendActivityInfo> fresh;
        if (BackendClient::Instance().QueryActivities(fresh, playerId)) {
            serverCatalog = fresh;
            serverById.clear();
            for (const auto& a : serverCatalog) {
                serverById[a.id] = a;
            }
        }
    }

    bool IsEnabledOnServer(const std::string& id) const {
        auto it = serverById.find(id);
        if (it == serverById.end()) return true;
        return it->second.enabled;
    }

    int64_t GetServerPayout(const std::string& id) const {
        auto it = serverById.find(id);
        return (it != serverById.end()) ? it->second.payout : 20000;
    }

    int64_t GetServerRp(const std::string& id) const {
        auto it = serverById.find(id);
        return (it != serverById.end()) ? it->second.rp : 800;
    }

    int GetCompletions(const std::string& id) const {
        auto it = serverById.find(id);
        return (it != serverById.end()) ? it->second.completions : 0;
    }

    void ClearWorldBlips() {
        for (auto& kv : worldBlips) {
            if (natives::DOES_BLIP_EXIST(kv.second)) {
                natives::REMOVE_BLIP(&kv.second);
            }
        }
        worldBlips.clear();
        worldBlipsBuilt = false;
    }

    void RefreshWorldBlips(bool worldActive) {
        ClearWorldBlips();
        if (!worldActive) return;
        SyncFromBackend(true);
        for (const auto& spot : Spots()) {
            if (!IsEnabledOnServer(spot.id)) continue;
            Blip b = natives::ADD_BLIP_FOR_COORD(spot.startPos.x, spot.startPos.y, spot.startPos.z);
            natives::SET_BLIP_SPRITE(b, spot.blipSprite);
            natives::SET_BLIP_COLOUR(b, spot.blipColor);
            natives::SET_BLIP_SCALE(b, 0.80f);
            natives::SET_BLIP_AS_SHORT_RANGE(b, TRUE);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(spot.defaultName.c_str());
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(b);
            worldBlips[spot.id] = b;
        }
        worldBlipsBuilt = true;
    }

    void Cleanup() {
        if (natives::DOES_BLIP_EXIST(objectiveBlip)) {
            natives::REMOVE_BLIP(&objectiveBlip);
            objectiveBlip = 0;
        }
        for (Blip& b : targetBlips) {
            if (natives::DOES_BLIP_EXIST(b)) natives::REMOVE_BLIP(&b);
        }
        targetBlips.clear();
        for (Ped& p : targets) {
            if (natives::DOES_ENTITY_EXIST(p)) natives::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
        targets.clear();
        if (activityVehicle != 0 && natives::DOES_ENTITY_EXIST(activityVehicle)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&activityVehicle);
            activityVehicle = 0;
        }
        if (secondaryVehicle != 0 && natives::DOES_ENTITY_EXIST(secondaryVehicle)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&secondaryVehicle);
            secondaryVehicle = 0;
        }
        routePoints.clear();
        active = false;
        activeId.clear();
        activeName.clear();
        activeScript.clear();
        stage = 0;
        checkpointIdx = 0;
        towedAttached = false;
        passengerBoarded = false;
        BackendClient::Instance().State("MISSION", "None");
    }

    void SetObjectiveBlip(const Vector3& pos, int sprite, int color, const std::string& label, bool route = true) {
        if (natives::DOES_BLIP_EXIST(objectiveBlip)) {
            natives::REMOVE_BLIP(&objectiveBlip);
            objectiveBlip = 0;
        }
        objectiveBlip = natives::ADD_BLIP_FOR_COORD(pos.x, pos.y, pos.z);
        natives::SET_BLIP_SPRITE(objectiveBlip, sprite);
        natives::SET_BLIP_COLOUR(objectiveBlip, color);
        natives::SET_BLIP_ROUTE(objectiveBlip, route ? TRUE : FALSE);
        natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(label.c_str());
        natives::END_TEXT_COMMAND_SET_BLIP_NAME(objectiveBlip);
    }

    Vehicle SpawnActivityVeh(const char* modelName, const Vector3& pos, float heading, bool putPlayerIn = true) {
        ScopedBlockingWork guard;
        Hash h = Joaat(modelName);
        if (!natives::LoadModel(h, 3000)) return 0;
        natives::CLEAR_AREA_OF_VEHICLES(pos.x, pos.y, pos.z, 8.0f, FALSE, FALSE, FALSE, FALSE, FALSE);
        Vehicle v = natives::CREATE_VEHICLE(h, pos.x, pos.y, pos.z + 0.5f, heading, FALSE, TRUE);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(h);
        if (v != 0 && natives::DOES_ENTITY_EXIST(v)) {
            natives::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
            if (std::string(modelName) != "submersible2") {
                natives::SET_VEHICLE_ON_GROUND_PROPERLY(v);
            }
            natives::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
            if (putPlayerIn) {
                natives::SET_PED_INTO_VEHICLE(natives::PLAYER_PED_ID(), v, -1);
            }
        }
        return v;
    }

    void SafeTeleport(const Vector3& pos, float heading) {
        ScopedBlockingWork guard;
        Ped ped = natives::PLAYER_PED_ID();
        natives::REQUEST_COLLISION_AT_COORD(pos.x, pos.y, pos.z);
        natives::SET_ENTITY_COORDS(ped, pos.x, pos.y, pos.z, FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, heading);
        DWORD t0 = GetTickCount();
        while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (GetTickCount() - t0) < 1200) {
            Wait(0);
        }
    }

    bool StartActivity(SessionHost& host, const std::string& actId) {
        if (active) {
            natives::Notify("~y~Finish or cancel your active Story Activity first.");
            return false;
        }
        const SpActivitySpot* spot = FindSpot(actId);
        if (!spot) return false;

        int64_t pay = 0, rp = 0;
        std::string srvName, err;
        if (!BackendClient::Instance().StartActivity(host.profile.playerId, actId, pay, rp, srvName, err)) {
            natives::Notify("~r~Activity Denied~s~\n" + err);
            return false;
        }

        Cleanup();
        active = true;
        activeId = actId;
        activeName = srvName.empty() ? spot->defaultName : srvName;
        activeScript = spot->scriptName;
        expectedPayout = pay;
        expectedRp = rp;
        startedAtMs = natives::GET_GAME_TIMER();
        stage = 0;
        checkpointIdx = 0;

        BackendClient::Instance().Script(activeScript, "LAUNCH_SP_ACTIVITY", "OK", activeName);
        BackendClient::Instance().State("MISSION", "Story Activity: " + activeName);
        natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);

        // Setup each distinct Story Mode activity!
        if (actId == "hunting") {
            SafeTeleport(spot->startPos, spot->startHeading);
            natives::GIVE_WEAPON_TO_PED(natives::PLAYER_PED_ID(), Joaat("WEAPON_SNIPERRIFLE"), 60, FALSE, TRUE);
            static const char* kAnimals[4] = {"a_c_deer", "a_c_deer", "a_c_coyote", "a_c_mtlion"};
            static const Vector3 kAnimalPos[4] = {
                {-710.0f, 5535.0f, 38.0f},
                {-645.0f, 5480.0f, 44.0f},
                {-830.0f, 5440.0f, 37.0f},
                {-755.0f, 5395.0f, 48.0f}
            };
            ScopedBlockingWork guard;
            for (int i = 0; i < 4; ++i) {
                Hash ah = Joaat(kAnimals[i]);
                if (!natives::LoadModel(ah, 2000)) continue;
                float gz = kAnimalPos[i].z;
                natives::GET_GROUND_Z_FOR_3D_COORD(kAnimalPos[i].x, kAnimalPos[i].y, kAnimalPos[i].z + 40.0f, &gz, FALSE);
                Ped a = natives::CREATE_PED(28, ah, kAnimalPos[i].x, kAnimalPos[i].y, gz + 0.5f, static_cast<float>(i * 90), FALSE, TRUE);
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(ah);
                if (natives::DOES_ENTITY_EXIST(a)) {
                    natives::SET_ENTITY_AS_MISSION_ENTITY(a, TRUE, TRUE);
                    natives::TASK_WANDER_STANDARD(a, 10.0f, 10);
                    Blip b = natives::ADD_BLIP_FOR_ENTITY(a);
                    natives::SET_BLIP_SPRITE(b, 141);
                    natives::SET_BLIP_COLOUR(b, 17);
                    natives::SET_BLIP_SCALE(b, 0.75f);
                    targets.push_back(a);
                    targetBlips.push_back(b);
                }
            }
            natives::Notify("~o~" + activeName + "~s~\nTrack & hunt all ~y~4 wild animals~s~ in Chiliad Wilderness.");
        }
        else if (actId == "triathlon") {
            SafeTeleport({-1285.0f, -1775.0f, 0.5f}, 305.0f);
            routePoints = {
                {-1332.0f, -1725.0f, 0.5f},   // Swim 1
                {-1365.0f, -1650.0f, 0.5f},   // Swim 2 -> shore transition
                {-1292.0f, -1580.0f, 4.3f},   // Bike pickup!
                {-1352.0f, -1385.0f, 4.3f},   // Bike 1
                {-1415.0f, -1170.0f, 4.6f},   // Bike 2
                {-1485.0f, -960.0f,  8.0f},   // Bike 3 -> Foot transition
                {-1545.0f, -895.0f, 10.1f},   // Sprint Finish!
            };
            SetObjectiveBlip(routePoints[0], 1, 3, "Triathlon Swim Buoy", false);
            natives::Notify("~b~" + activeName + "~s~\nStage 1: ~b~Swim~s~ to the ocean buoys, then cycle & sprint!");
        }
        else if (actId == "towing") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("towtruck", spot->startPos, spot->startHeading, true);
            Vector3 brokenPos = {232.0f, -1382.0f, 30.5f};
            secondaryVehicle = SpawnActivityVeh("premier", brokenPos, 140.0f, false);
            dropoffPos = {408.8f, -1625.2f, 29.3f};
            SetObjectiveBlip(brokenPos, 68, 47, "Illegally Parked Vehicle", true);
            natives::Notify("~y~" + activeName + "~s~\nDrive to the ~y~marked vehicle~s~, back up to it, and press ~y~E~s~ to hook!");
        }
        else if (actId == "taxi") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("taxi", spot->startPos, spot->startHeading, true);
            Vector3 pickup = {284.0f, -582.0f, 43.2f};
            dropoffPos = {-1038.0f, -2732.0f, 20.1f}; // LSIA Terminal
            ScopedBlockingWork guard;
            Hash ph = Joaat("a_m_y_business_01");
            if (natives::LoadModel(ph, 2000)) {
                Ped fare = natives::CREATE_PED(4, ph, pickup.x, pickup.y, pickup.z, 70.0f, FALSE, TRUE);
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(ph);
                if (natives::DOES_ENTITY_EXIST(fare)) {
                    natives::SET_ENTITY_AS_MISSION_ENTITY(fare, TRUE, TRUE);
                    natives::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(fare, TRUE);
                    targets.push_back(fare);
                }
            }
            SetObjectiveBlip(pickup, 280, 5, "Taxi Fare Pickup", true);
            natives::Notify("~y~" + activeName + "~s~\nPick up the ~y~fare~s~ at Pillbox Hill and drive them to LSIA!");
        }
        else if (actId == "bail_bond") {
            SafeTeleport(spot->startPos, spot->startHeading);
            Vector3 quarryPos = {2954.0f, 2788.0f, 41.5f}; // Davis Quartz Quarry (Maude's classic #1!)
            EnsureRelGroup();
            ScopedBlockingWork guard;
            Hash bh = Joaat("g_m_m_chicold_01");
            if (natives::LoadModel(bh, 2500)) {
                for (int i = 0; i < 4; ++i) {
                    float a = i * 1.57f;
                    Ped p = natives::CREATE_PED(26, bh, quarryPos.x + std::cos(a) * 5.0f, quarryPos.y + std::sin(a) * 5.0f, quarryPos.z + 0.5f, 0.0f, FALSE, TRUE);
                    if (natives::DOES_ENTITY_EXIST(p)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
                        natives::SET_PED_RELATIONSHIP_GROUP_HASH(p, enemyRelGroup);
                        natives::GIVE_WEAPON_TO_PED(p, Joaat(i == 0 ? "WEAPON_CARBINERIFLE" : "WEAPON_PISTOL"), 200, FALSE, TRUE);
                        natives::SET_PED_COMBAT_ATTRIBUTES(p, 46, TRUE);
                        natives::SET_PED_ACCURACY(p, 40);
                        Blip b = natives::ADD_BLIP_FOR_ENTITY(p);
                        natives::SET_BLIP_SPRITE(b, i == 0 ? 303 : 1);
                        natives::SET_BLIP_COLOUR(b, 1);
                        targets.push_back(p);
                        targetBlips.push_back(b);
                    }
                }
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(bh);
            }
            SetObjectiveBlip(quarryPos, 303, 44, "Bail Jumper (Davis Quartz)", true);
            natives::Notify("~o~" + activeName + "~s~\nTrack down the ~r~bail jumper~s~ hiding at Davis Quartz Quarry!");
        }
        else if (actId == "street_race") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("elegy2", spot->startPos, spot->startHeading, true);
            routePoints = {
                {515.0f,  -1085.0f, 29.2f},
                {240.0f,  -1040.0f, 29.3f},
                {45.0f,   -845.0f,  30.7f},
                {-210.0f, -660.0f,  33.5f},
                {-460.0f, -380.0f,  34.2f},
                {-175.0f, -155.0f,  44.0f},
                {210.0f,  -355.0f,  44.1f},
                {565.0f,  -780.0f,  25.2f}
            };
            SetObjectiveBlip(routePoints[0], 1, 1, "Street Race Checkpoint", true);
            natives::Notify("~r~" + activeName + "~s~\nHit all ~y~8 street checkpoints~s~ as fast as you can!");
        }
        else if (actId == "offroad_race") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("sanchez2", spot->startPos, spot->startHeading, true);
            routePoints = {
                {-1415.0f, 4442.0f, 21.0f},
                {-1255.0f, 4445.0f, 24.0f},
                {-1075.0f, 4418.0f, 25.0f},
                {-880.0f,  4395.0f, 26.0f},
                {-675.0f,  4412.0f, 34.0f},
                {-465.0f,  4445.0f, 45.0f},
                {-285.0f,  4355.0f, 42.0f},
                {-145.0f,  4265.0f, 40.0f}
            };
            SetObjectiveBlip(routePoints[0], 1, 21, "Off-Road Checkpoint", false);
            natives::Notify("~o~" + activeName + "~s~\nRip through all ~y~8 Raton Canyon dirt checkpoints~s~!");
        }
        else if (actId == "submarine_waste") {
            Vector3 subPos = {-1614.0f, 5260.0f, 0.2f};
            SafeTeleport(subPos, 320.0f);
            activityVehicle = SpawnActivityVeh("submersible2", subPos, 320.0f, true);
            routePoints = {
                {-1700.0f, 5355.0f, -16.0f},
                {-1815.0f, 5450.0f, -22.0f},
                {-1740.0f, 5590.0f, -18.0f},
                {-1610.0f, 5480.0f, -14.0f}
            };
            SetObjectiveBlip(routePoints[0], 308, 25, "Nuclear Waste Barrel", false);
            natives::Notify("~g~" + activeName + "~s~\nDive your Kraken submarine to recover ~g~4 nuclear waste barrels~s~!");
        }
        else if (actId == "base_jump") {
            SafeTeleport(spot->startPos, spot->startHeading);
            natives::GIVE_WEAPON_TO_PED(natives::PLAYER_PED_ID(), Joaat("GADGET_PARACHUTE"), 1, FALSE, FALSE);
            dropoffPos = {-225.0f, 6220.0f, 31.5f}; // Paleto Bay Sawmill field
            SetObjectiveBlip(dropoffPos, 94, 38, "Base Jump Drop Zone", false);
            natives::Notify("~b~" + activeName + "~s~\nLeap off ~y~Mt. Chiliad~s~ and parachute into the Paleto drop zone!");
        }
        else if (actId == "armored_truck") {
            Vector3 vanPos = {232.0f, -790.0f, 30.6f}; // Legion Square open parking lot (100% open & accessible)
            secondaryVehicle = SpawnActivityVeh("stockade", vanPos, 340.0f, false);
            EnsureRelGroup();
            ScopedBlockingWork guard;
            Hash gh = Joaat("s_m_m_armoured_01");
            if (natives::LoadModel(gh, 2500)) {
                for (int i = 0; i < 3; ++i) {
                    Ped g = natives::CREATE_PED(26, gh, vanPos.x + (i - 1) * 3.0f, vanPos.y - 3.5f, vanPos.z + 0.5f, 0.0f, FALSE, TRUE);
                    if (natives::DOES_ENTITY_EXIST(g)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
                        natives::SET_PED_RELATIONSHIP_GROUP_HASH(g, enemyRelGroup);
                        natives::GIVE_WEAPON_TO_PED(g, Joaat(i == 0 ? "WEAPON_PUMPSHOTGUN" : "WEAPON_PISTOL"), 120, FALSE, TRUE);
                        natives::SET_PED_COMBAT_ATTRIBUTES(g, 46, TRUE);
                        natives::SET_PED_ACCURACY(g, 38);
                        if (i == 0 && secondaryVehicle != 0) {
                            natives::SET_PED_INTO_VEHICLE(g, secondaryVehicle, -1);
                        }
                        Blip b = natives::ADD_BLIP_FOR_ENTITY(g);
                        natives::SET_BLIP_SPRITE(b, 1);
                        natives::SET_BLIP_COLOUR(b, 1);
                        targets.push_back(g);
                        targetBlips.push_back(b);
                    }
                }
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(gh);
            }
            SetObjectiveBlip(vanPos, 67, 2, "Gruppe 6 Armored Van", true);
            natives::Notify("~g~" + activeName + "~s~\nIntercept the ~g~Gruppe 6 Armored Van~s~, clear the guards & loot the rear doors!");
        }
        else if (actId == "sea_race") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("seashark", spot->startPos, spot->startHeading, true);
            routePoints = {
                {-1790.0f, -1350.0f, 0.5f},
                {-2050.0f, -1100.0f, 0.5f},
                {-2260.0f, -640.0f,  0.5f},
                {-2510.0f, -180.0f,  0.5f},
                {-2950.0f,  150.0f,  0.5f},
                {-3280.0f,  580.0f,  0.5f}
            };
            SetObjectiveBlip(routePoints[0], 1, 3, "Sea Race Buoy", false);
            natives::Notify("~b~" + activeName + "~s~\nRace your Seashark through all ~b~6 Pacific Ocean buoys~s~!");
        }
        else if (actId == "stunt_plane") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("stunt", spot->startPos, spot->startHeading, true);
            routePoints = {
                {1380.0f, 3150.0f, 125.0f},
                {850.0f,  3450.0f, 160.0f},
                {420.0f,  3920.0f, 155.0f},
                {960.0f,  4280.0f, 140.0f},
                {1650.0f, 4120.0f, 145.0f},
                {1890.0f, 3550.0f, 110.0f}
            };
            SetObjectiveBlip(routePoints[0], 251, 46, "Aerial Stunt Ring", false);
            natives::Notify("~y~" + activeName + "~s~\nTake off in the Mallard and fly through all ~y~6 aerial rings~s~!");
        }
        else if (actId == "wildlife_photo") {
            SafeTeleport(spot->startPos, spot->startHeading);
            static const char* kPhotoAnimals[3] = {"a_c_deer", "a_c_boar", "a_c_coyote"};
            static const Vector3 kPhotoPos[3] = {
                {-520.0f, 5365.0f, 70.0f},
                {-465.0f, 5420.0f, 65.0f},
                {-595.0f, 5460.0f, 58.0f}
            };
            ScopedBlockingWork guard;
            for (int i = 0; i < 3; ++i) {
                Hash ah = Joaat(kPhotoAnimals[i]);
                if (!natives::LoadModel(ah, 2000)) continue;
                float gz = kPhotoPos[i].z;
                natives::GET_GROUND_Z_FOR_3D_COORD(kPhotoPos[i].x, kPhotoPos[i].y, kPhotoPos[i].z + 35.0f, &gz, FALSE);
                Ped a = natives::CREATE_PED(28, ah, kPhotoPos[i].x, kPhotoPos[i].y, gz + 0.5f, static_cast<float>(i * 120), FALSE, TRUE);
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(ah);
                if (natives::DOES_ENTITY_EXIST(a)) {
                    natives::SET_ENTITY_AS_MISSION_ENTITY(a, TRUE, TRUE);
                    natives::TASK_WANDER_STANDARD(a, 10.0f, 10);
                    Blip b = natives::ADD_BLIP_FOR_ENTITY(a);
                    natives::SET_BLIP_SPRITE(b, 184);
                    natives::SET_BLIP_COLOUR(b, 2);
                    targets.push_back(a);
                    targetBlips.push_back(b);
                }
            }
            natives::Notify("~g~" + activeName + "~s~\nGet close to all ~g~3 wild animals~s~ and press ~y~E~s~ to photograph them!");
        }
        else if (actId == "rampage" || actId == "gang_attack") {
            SafeTeleport(spot->startPos, spot->startHeading);
            EnsureRelGroup();
            int count = (actId == "rampage") ? 8 : 7;
            const char* modelName = (actId == "rampage") ? "a_m_m_hillbilly_01" : "g_m_y_ballaeast_01";
            if (actId == "rampage") {
                natives::GIVE_WEAPON_TO_PED(natives::PLAYER_PED_ID(), Joaat("WEAPON_COMBATMG"), 300, FALSE, TRUE);
            }
            ScopedBlockingWork guard;
            Hash eh = Joaat(modelName);
            if (natives::LoadModel(eh, 2500)) {
                for (int i = 0; i < count; ++i) {
                    float ang = (6.28318f / static_cast<float>(count)) * i;
                    float rad = 18.0f + (i % 3) * 6.0f;
                    float ex = spot->startPos.x + std::cos(ang) * rad;
                    float ey = spot->startPos.y + std::sin(ang) * rad;
                    float gz = spot->startPos.z;
                    natives::GET_GROUND_Z_FOR_3D_COORD(ex, ey, spot->startPos.z + 20.0f, &gz, FALSE);
                    Ped e = natives::CREATE_PED(26, eh, ex, ey, gz + 0.5f, ang * 57.3f, FALSE, TRUE);
                    if (natives::DOES_ENTITY_EXIST(e)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
                        natives::SET_PED_RELATIONSHIP_GROUP_HASH(e, enemyRelGroup);
                        natives::GIVE_WEAPON_TO_PED(e, Joaat(i % 2 == 0 ? "WEAPON_SMG" : "WEAPON_PUMPSHOTGUN"), 200, FALSE, TRUE);
                        natives::SET_PED_COMBAT_ATTRIBUTES(e, 46, TRUE);
                        natives::SET_PED_ACCURACY(e, 36);
                        natives::TASK_COMBAT_PED(e, natives::PLAYER_PED_ID(), 0, 16);
                        Blip b = natives::ADD_BLIP_FOR_ENTITY(e);
                        natives::SET_BLIP_SPRITE(b, 1);
                        natives::SET_BLIP_COLOUR(b, 1);
                        targets.push_back(e);
                        targetBlips.push_back(b);
                    }
                }
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(eh);
            }
            natives::Notify("~r~" + activeName + "~s~\nEliminate all ~r~" + std::to_string(count) + " hostiles~s~ to clear the area!");
        }
        else if (actId == "drug_shootout") {
            SafeTeleport(spot->startPos, spot->startHeading);
            EnsureRelGroup();
            dropoffPos = {-1158.0f, 4942.0f, 222.2f};
            ScopedBlockingWork guard;
            Hash ch = Joaat("g_m_y_mexgoon_01");
            if (natives::LoadModel(ch, 2500)) {
                for (int i = 0; i < 5; ++i) {
                    float ang = i * 1.25f;
                    Ped e = natives::CREATE_PED(26, ch, dropoffPos.x + std::cos(ang) * 9.0f,
                                                dropoffPos.y + std::sin(ang) * 9.0f, dropoffPos.z + 0.5f, 0.0f, FALSE, TRUE);
                    if (natives::DOES_ENTITY_EXIST(e)) {
                        natives::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
                        natives::SET_PED_RELATIONSHIP_GROUP_HASH(e, enemyRelGroup);
                        natives::GIVE_WEAPON_TO_PED(e, Joaat("WEAPON_ASSAULTRIFLE"), 200, FALSE, TRUE);
                        natives::SET_PED_COMBAT_ATTRIBUTES(e, 46, TRUE);
                        natives::SET_PED_ACCURACY(e, 38);
                        Blip b = natives::ADD_BLIP_FOR_ENTITY(e);
                        natives::SET_BLIP_SPRITE(b, 1);
                        natives::SET_BLIP_COLOUR(b, 1);
                        targets.push_back(e);
                        targetBlips.push_back(b);
                    }
                }
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(ch);
            }
            SetObjectiveBlip(dropoffPos, 500, 2, "Cartel Cash Briefcase", false);
            natives::Notify("~g~" + activeName + "~s~\nClear the surviving cartel crew and grab the ~g~cash briefcase~s~!");
        }
        else if (actId == "arms_airdrop") {
            SafeTeleport(spot->startPos, spot->startHeading);
            activityVehicle = SpawnActivityVeh("cuban800", spot->startPos, spot->startHeading, true);
            routePoints = {
                {1920.0f, 5150.0f, 120.0f},
                {1220.0f, 4880.0f, 130.0f},
                {850.0f,  4260.0f, 120.0f},
                {1680.0f, 4520.0f, 115.0f}
            };
            SetObjectiveBlip(routePoints[0], 307, 5, "Cargo Drop Zone", false);
            natives::Notify("~y~" + activeName + "~s~\nFly Oscar's Cuban 800 over all ~y~4 Blaine County drop zones~s~!");
        }

        return true;
    }

    void CompleteCurrent(SessionHost& host, int64_t score = 100) {
        int elapsedSec = std::max(1, static_cast<int>((natives::GET_GAME_TIMER() - startedAtMs) / 1000));
        std::string doneId = activeId;
        std::string doneName = activeName;
        std::string doneScript = activeScript;

        int64_t prevRp = host.profile.rp;
        int prevRank = host.profile.rank;

        BackendTxResult res = BackendClient::Instance().CompleteActivity(host.profile.playerId, doneId, score, elapsedSec);
        if (res.approved) {
            host.profile.bank = res.bank;
            host.profile.cash = res.cash;
            host.profile.rp   = res.rp;
            host.profile.rank = res.rank;
            host.profile.totalEarned += res.finalAmount;
            ProfileStore::Save(host.profile);

            MissionPassedOverlay::Instance().Show(
                "ACTIVITY PASSED", doneName,
                res.finalAmount, res.finalRp > 0 ? res.finalRp : expectedRp,
                prevRp, res.rp, prevRank, res.rank,
                res.curRankRp, res.nextRankRp, elapsedSec);
        } else {
            natives::Notify("~y~" + doneName + " finished~s~\n(Backend settlement error: " + res.error + ")");
        }
        BackendClient::Instance().Script(doneScript, "COMPLETE_SP_ACTIVITY", "OK",
                                         "time=" + std::to_string(elapsedSec) + "s");
        Cleanup();
        SyncFromBackend(true, host.profile.playerId);
    }

    void TickWorldMarkers(SessionHost& host, bool worldActive, bool inInterior, bool uiOpen) {
        if (!worldActive) {
            if (worldBlipsBuilt) ClearWorldBlips();
            return;
        }
        if (!worldBlipsBuilt) RefreshWorldBlips(true);
        SyncFromBackend(false, host.profile.playerId);
        if (active || inInterior || uiOpen) return;

        Vector3 ppos = natives::GET_ENTITY_COORDS(natives::PLAYER_PED_ID(), TRUE);
        for (const auto& spot : Spots()) {
            if (!IsEnabledOnServer(spot.id)) continue;
            float dx = ppos.x - spot.startPos.x;
            float dy = ppos.y - spot.startPos.y;
            float d2 = std::sqrt(dx * dx + dy * dy);
            if (d2 > 42.0f) continue;

            float gz = spot.startPos.z;
            if (!natives::GET_GROUND_Z_FOR_3D_COORD(spot.startPos.x, spot.startPos.y, spot.startPos.z + 2.0f, &gz, FALSE)) {
                gz = spot.startPos.z;
            }
            natives::DRAW_MARKER(1, spot.startPos.x, spot.startPos.y, gz - 0.15f,
                                 0, 0, 0, 0, 0, 0, 2.0f, 2.0f, 1.0f,
                                 255, 195, 45, 145, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (d2 < 3.5f) {
                char help[180];
                std::snprintf(help, sizeof(help),
                              "Press ~INPUT_CONTEXT~ to start ~y~%s~s~ (~g~$%lld~s~).",
                              spot.defaultName.c_str(),
                              static_cast<long long>(GetServerPayout(spot.id)));
                natives::ShowHelp(help);
                if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                    StartActivity(host, spot.id);
                    return;
                }
            }
        }
    }

    void Tick(SessionHost& host, bool worldActive, bool inInterior, bool uiOpen) {
        TickWorldMarkers(host, worldActive, inInterior, uiOpen);
        if (!active) return;

        if (!worldActive) {
            Cleanup();
            return;
        }

        Ped player = natives::PLAYER_PED_ID();
        if (natives::IS_ENTITY_DEAD(player)) {
            natives::Notify("~r~" + activeName + " Failed~s~ (You died).");
            Cleanup();
            return;
        }

        Vector3 ppos = natives::GET_ENTITY_COORDS(player, TRUE);

        // --- 1. COMBAT / HUNTING ACTIVITIES (Hunting, Bail Bond, Rampage, Gang Attack) ---
        if (activeId == "hunting" || activeId == "bail_bond" || activeId == "rampage" || activeId == "gang_attack") {
            int alive = 0;
            for (size_t i = 0; i < targets.size(); ++i) {
                if (natives::DOES_ENTITY_EXIST(targets[i]) && !natives::IS_ENTITY_DEAD(targets[i])) {
                    alive++;
                    if (activeId != "hunting" && natives::Distance3D(ppos, natives::GET_ENTITY_COORDS(targets[i], TRUE)) < 65.0f) {
                        natives::TaskCombatIfNotInCombat(targets[i], player);
                    }
                } else if (i < targetBlips.size() && natives::DOES_BLIP_EXIST(targetBlips[i])) {
                    natives::REMOVE_BLIP(&targetBlips[i]);
                    targetBlips[i] = 0;
                    natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                }
            }
            if (alive == 0) {
                CompleteCurrent(host, static_cast<int64_t>(targets.size()) * 100);
            }
            return;
        }

        // --- 1B. WILDLIFE PHOTOGRAPHY (approach each live animal & press E to snap photo!) ---
        if (activeId == "wildlife_photo") {
            int remaining = 0;
            for (size_t i = 0; i < targets.size(); ++i) {
                if (i >= targetBlips.size() || !natives::DOES_BLIP_EXIST(targetBlips[i])) continue;
                if (!natives::DOES_ENTITY_EXIST(targets[i]) || natives::IS_ENTITY_DEAD(targets[i])) {
                    natives::REMOVE_BLIP(&targetBlips[i]);
                    targetBlips[i] = 0;
                    continue;
                }
                remaining++;
                Vector3 apos = natives::GET_ENTITY_COORDS(targets[i], TRUE);
                if (natives::Distance3D(ppos, apos) < 22.0f) {
                    natives::ShowHelp("Press ~INPUT_CONTEXT~ to ~g~photograph wildlife~s~ for the LS Tourist Board!");
                    if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                        natives::REMOVE_BLIP(&targetBlips[i]);
                        targetBlips[i] = 0;
                        natives::PLAY_SOUND_FRONTEND(-1, "Camera_Shoot", "Phone_Soundset_Franklin", TRUE);
                        natives::Notify("~g~Wildlife Photo Captured!~s~ (" + std::to_string(remaining - 1) + " remaining)");
                        remaining--;
                        break;
                    }
                }
            }
            if (remaining <= 0) {
                CompleteCurrent(host, 300);
            }
            return;
        }

        // --- 1C. CHILIAD DRUG DEAL SHOOTOUT (clear crew & grab briefcase) ---
        if (activeId == "drug_shootout") {
            int alive = 0;
            for (size_t i = 0; i < targets.size(); ++i) {
                if (natives::DOES_ENTITY_EXIST(targets[i]) && !natives::IS_ENTITY_DEAD(targets[i])) {
                    alive++;
                    if (natives::Distance3D(ppos, natives::GET_ENTITY_COORDS(targets[i], TRUE)) < 55.0f) {
                        natives::TaskCombatIfNotInCombat(targets[i], player);
                    }
                } else if (i < targetBlips.size() && natives::DOES_BLIP_EXIST(targetBlips[i])) {
                    natives::REMOVE_BLIP(&targetBlips[i]);
                    targetBlips[i] = 0;
                }
            }
            natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 0.8f, 0, 0, 0, 0, 0, 0,
                                 2.2f, 2.2f, 1.2f, 70, 235, 110, 180, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (alive == 0 && natives::Distance3D(ppos, dropoffPos) < 3.5f) {
                natives::ShowHelp("Press ~INPUT_CONTEXT~ to grab the ~g~Cartel Cash Briefcase~s~!");
                if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                    CompleteCurrent(host, 500);
                }
            }
            return;
        }

        // --- 2. CHECKPOINT ACTIVITIES (Triathlon, Street Race, Off-Road, Sea Race, Stunt Plane, Air Drop, Submarine) ---
        if (activeId == "triathlon" || activeId == "street_race" ||
            activeId == "offroad_race" || activeId == "submarine_waste" ||
            activeId == "sea_race" || activeId == "stunt_plane" || activeId == "arms_airdrop") {
            if (checkpointIdx >= static_cast<int>(routePoints.size())) {
                CompleteCurrent(host, static_cast<int64_t>(routePoints.size()) * 100);
                return;
            }
            const Vector3& cp = routePoints[checkpointIdx];
            bool isAir = (activeId == "stunt_plane" || activeId == "arms_airdrop");
            int r = 255, g = 215, b = 40;
            if (activeId == "submarine_waste") { r = 60; g = 240; b = 95; }
            else if (activeId == "triathlon" || activeId == "sea_race") { r = 60; g = 185; b = 255; }

            float markerSize = isAir ? 18.0f : 7.5f;
            natives::DRAW_MARKER(isAir ? 6 : 1, cp.x, cp.y, cp.z - (isAir ? 0.0f : 1.0f),
                                 0, 0, 0, 0, 0, 0, markerSize, markerSize, isAir ? markerSize : 4.5f,
                                 r, g, b, 155, FALSE, isAir ? TRUE : FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            natives::DRAW_MARKER(2, cp.x, cp.y, cp.z + 2.5f,
                                 0, 0, 0, 0, 0, 0, 1.8f, 1.8f, 1.8f,
                                 r, g, b, 210, TRUE, TRUE, 2, FALSE, nullptr, nullptr, FALSE);

            float hitRadius = isAir ? 26.0f : ((activeId == "submarine_waste" || activeId == "sea_race") ? 12.0f : 8.5f);
            if (natives::Distance3D(ppos, cp) < hitRadius) {
                natives::PLAY_SOUND_FRONTEND(-1, "CHECKPOINT_NORMAL", "HUD_MINI_GAME_SOUNDSET", TRUE);
                // Triathlon stage transition: spawn bike at checkpoint 2!
                if (activeId == "triathlon" && checkpointIdx == 2) {
                    activityVehicle = SpawnActivityVeh("tribike3", cp, 330.0f, true);
                    natives::Notify("~b~Triathlon Stage 2:~s~ ~y~Cycling!~s~ Pedal up Vespucci Beach!");
                } else if (activeId == "triathlon" && checkpointIdx == 5) {
                    natives::Notify("~b~Triathlon Final Stage:~s~ ~g~Sprint to the finish line!~s~");
                }
                checkpointIdx++;
                if (checkpointIdx >= static_cast<int>(routePoints.size())) {
                    CompleteCurrent(host, static_cast<int64_t>(routePoints.size()) * 100);
                } else {
                    bool gps = (activeId == "street_race");
                    SetObjectiveBlip(routePoints[checkpointIdx], 1, (activeId == "submarine_waste") ? 25 : 5,
                                     activeName + " (" + std::to_string(checkpointIdx + 1) + "/" + std::to_string(routePoints.size()) + ")", gps);
                }
            }
            return;
        }

        // --- 3. RANCHO IMPOUND TOW TRUCK ---
        if (activeId == "towing") {
            if (!towedAttached) {
                if (secondaryVehicle == 0 || !natives::DOES_ENTITY_EXIST(secondaryVehicle)) {
                    Cleanup();
                    return;
                }
                Vector3 vpos = natives::GET_ENTITY_COORDS(secondaryVehicle, TRUE);
                natives::DRAW_MARKER(2, vpos.x, vpos.y, vpos.z + 2.2f, 0, 0, 0, 0, 0, 0, 1.2f, 1.2f, 1.2f,
                                     255, 180, 40, 210, TRUE, TRUE, 2, FALSE, nullptr, nullptr, FALSE);
                if (natives::Distance3D(ppos, vpos) < 10.5f && natives::IS_PED_IN_ANY_VEHICLE(player, FALSE) &&
                    (activityVehicle == 0 || natives::GET_VEHICLE_PED_IS_IN(player, FALSE) == activityVehicle)) {
                    natives::ShowHelp("Press ~INPUT_CONTEXT~ to ~y~hook vehicle~s~ to your Tow Truck.");
                    if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                        Vehicle cur = natives::GET_VEHICLE_PED_IS_IN(player, FALSE);
                        natives::ATTACH_VEHICLE_TO_TOW_TRUCK(cur, secondaryVehicle, FALSE, 0.0f, 0.0f, 0.0f);
                        towedAttached = true;
                        SetObjectiveBlip(dropoffPos, 68, 2, "Rancho Impound Lot", true);
                        natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                        natives::Notify("~y~Vehicle Hooked!~s~ Haul it back to the ~g~Rancho Impound Lot~s~.");
                    }
                }
            } else {
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 0.8f, 0, 0, 0, 0, 0, 0,
                                     5.5f, 5.5f, 1.5f, 70, 230, 110, 165, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                if (natives::Distance3D(ppos, dropoffPos) < 7.5f) {
                    if (secondaryVehicle != 0 && natives::DOES_ENTITY_EXIST(secondaryVehicle)) {
                        Vehicle tow = activityVehicle != 0 ? activityVehicle : natives::GET_VEHICLE_PED_IS_IN(player, FALSE);
                        if (tow != 0 && natives::DOES_ENTITY_EXIST(tow)) {
                            natives::DETACH_VEHICLE_FROM_TOW_TRUCK(tow, secondaryVehicle);
                        }
                    }
                    CompleteCurrent(host, 100);
                }
            }
            return;
        }

        // --- 4. DOWNTOWN CAB CO. TAXI FARES ---
        if (activeId == "taxi") {
            if (!passengerBoarded) {
                if (targets.empty() || !natives::DOES_ENTITY_EXIST(targets[0])) {
                    Cleanup();
                    return;
                }
                Ped fare = targets[0];
                Vector3 fpos = natives::GET_ENTITY_COORDS(fare, TRUE);
                natives::DRAW_MARKER(2, fpos.x, fpos.y, fpos.z + 1.8f, 0, 0, 0, 0, 0, 0, 0.9f, 0.9f, 0.9f,
                                     255, 220, 40, 220, TRUE, TRUE, 2, FALSE, nullptr, nullptr, FALSE);
                if (natives::Distance3D(ppos, fpos) < 12.0f && natives::IS_PED_IN_ANY_VEHICLE(player, FALSE)) {
                    Vehicle cab = natives::GET_VEHICLE_PED_IS_IN(player, FALSE);
                    natives::SET_PED_INTO_VEHICLE(fare, cab, 2);
                    passengerBoarded = true;
                    SetObjectiveBlip(dropoffPos, 198, 5, "Passenger Drop-Off (LSIA)", true);
                    natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                    natives::Notify("~y~Passenger On Board!~s~ Drive them to ~y~LSIA Terminal~s~.");
                }
            } else {
                natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 0.8f, 0, 0, 0, 0, 0, 0,
                                     6.0f, 6.0f, 1.8f, 255, 215, 50, 170, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                if (natives::Distance3D(ppos, dropoffPos) < 8.0f) {
                    if (!targets.empty() && natives::DOES_ENTITY_EXIST(targets[0]) && activityVehicle != 0) {
                        natives::TASK_LEAVE_VEHICLE(targets[0], activityVehicle, 0);
                    }
                    CompleteCurrent(host, 100);
                }
            }
            return;
        }

        // --- 5. DOM'S EXTREME BASE JUMP ---
        if (activeId == "base_jump") {
            natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 0.5f, 0, 0, 0, 0, 0, 0,
                                 16.0f, 16.0f, 4.0f, 70, 190, 255, 160, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (natives::Distance3D(ppos, dropoffPos) < 18.0f) {
                CompleteCurrent(host, 100);
            }
            return;
        }

        // --- 6. GRUPPE 6 ARMORED SECURITY VAN AMBUSH ---
        if (activeId == "armored_truck") {
            int alive = 0;
            for (size_t i = 0; i < targets.size(); ++i) {
                if (natives::DOES_ENTITY_EXIST(targets[i]) && !natives::IS_ENTITY_DEAD(targets[i])) {
                    alive++;
                    if (natives::Distance3D(ppos, natives::GET_ENTITY_COORDS(targets[i], TRUE)) < 45.0f) {
                        natives::TaskCombatIfNotInCombat(targets[i], player);
                    }
                } else if (i < targetBlips.size() && natives::DOES_BLIP_EXIST(targetBlips[i])) {
                    natives::REMOVE_BLIP(&targetBlips[i]);
                    targetBlips[i] = 0;
                }
            }
            if (secondaryVehicle != 0 && natives::DOES_ENTITY_EXIST(secondaryVehicle)) {
                Vector3 rear = natives::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(secondaryVehicle, 0.0f, -4.0f, 0.0f);
                if (alive == 0) {
                    natives::DRAW_MARKER(1, rear.x, rear.y, rear.z - 0.8f, 0, 0, 0, 0, 0, 0,
                                         2.4f, 2.4f, 1.2f, 65, 235, 110, 185, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                    if (natives::Distance3D(ppos, rear) < 3.5f) {
                        natives::ShowHelp("Press ~INPUT_CONTEXT~ to ~g~crack the armored van doors~s~ and grab the cash!");
                        if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                            CompleteCurrent(host, 100);
                        }
                    }
                }
            }
        }
    }
};

} // namespace lso
