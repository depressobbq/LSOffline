#pragma once

#include "natives.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

namespace lso {

// Pure C++ port of sruckstar's "All MP Vehicles in SP" (TrafficMP + ParkedMP)
// 100% ASYNC / NON-BLOCKING: never stalls the script fiber with synchronous Wait() loops,
// strictly caps active DLC vehicles so RAGE's streaming pool never drops to low-poly LODs,
// and always releases requested models via SET_MODEL_AS_NO_LONGER_NEEDED.
class MpWorldVehicles {
public:
    struct TrafficSlot {
        Vehicle veh = 0;
        Ped driver = 0;
    };

    struct ParkingSpot {
        Vector3 pos;
        float heading;
        bool richOnly;
        Vehicle activeVeh = 0;
    };

    struct PendingModelReq {
        bool active = false;
        Hash model = 0;
        DWORD startedAtMs = 0;
        Vector3 pos;
        float heading = 0.0f;
        bool isHighway = false;
        int spotIndex = -1; // >=0 for parked car, -1 for traffic car
    };

    static constexpr int kMaxTrafficSlots = 3;
    static constexpr int kMaxParkedCars = 4;
    static constexpr float kTrafficSpawnDist = 145.0f;
    static constexpr float kTrafficDespawnDist = 300.0f;
    static constexpr DWORD kTrafficSpawnCooldownMs = 6000;
    static constexpr DWORD kAsyncModelTimeoutMs = 2500;

    static constexpr float kParkedSpawnRadius = 155.0f;
    static constexpr float kParkedMinDist = 35.0f;
    static constexpr float kParkedDespawnRadius = 220.0f;

    bool cacheBuilt = false;
    std::array<std::vector<Hash>, 14> classBuckets; // Classes 0..13 (street vehicles only)
    std::vector<Hash> allStreetDlc;
    std::vector<TrafficSlot> traffic;
    std::vector<ParkingSpot> parkingSpots;
    PendingModelReq pendingReq;

    DWORD nextTrafficAttemptMs = 0;
    DWORD nextParkingScanMs = 0;
    std::mt19937 rng{0x4C534F26};

    static bool IsRichZone(const char* zone) {
        if (!zone) return false;
        static const char* kRich[] = {
            "RICHM", "RGLEN", "ROCKF", "VINE", "DTVINE", "WVINE",
            "CHIL", "PBLUFF", "GOLF", "MORN", "OBSERV", "DELPE"
        };
        for (const char* z : kRich) {
            if (std::strcmp(zone, z) == 0) return true;
        }
        return false;
    }

    static bool IsBlockedTrafficZone(const char* zone) {
        if (!zone) return false;
        return std::strcmp(zone, "AIRP") == 0 ||
               std::strcmp(zone, "ARMYB") == 0 ||
               std::strcmp(zone, "JAIL") == 0;
    }

    void InitParkingSpots() {
        if (!parkingSpots.empty()) return;
        static const struct { float x, y, z, h; bool rich; } kSpots[] = {
            {-762.86f,  -38.19f,  37.68f, 145.0f, true},
            {-552.67f,  309.15f,  82.19f, 180.0f, true},
            {-1297.20f, 252.49f,  61.81f, 270.0f, true},
            {-1405.12f,  81.98f,  52.09f, 294.0f, true},
            {-1299.92f, -228.46f, 59.65f, 341.0f, true},
            {-1528.73f, -427.00f, 35.01f, 358.0f, true},
            {-1420.27f, -655.53f, 28.17f,  35.0f, true},
            {-1873.60f, -343.93f, 48.26f, 138.0f, true},
            {-1114.10f, 479.20f,  81.16f,  66.0f, true},
            {-504.32f,  424.21f,  96.28f, 169.0f, true},
            {-160.88f,  275.33f,  92.95f,  66.0f, true},
            { 443.54f,  253.19f, 102.21f, 331.0f, true},
            { 541.71f,   97.22f,  95.95f, 205.0f, true},
            { 626.40f,   27.50f,  87.90f, 338.0f, true},
            { 627.88f,  196.44f,  96.67f, 166.0f, true},
            { 642.10f,  587.99f, 128.42f, 147.0f, true},
            { 895.50f,   18.40f,  78.76f,  58.0f, true},
            { 910.20f,  -15.60f,  78.76f,  58.0f, true},
            { 243.14f, -861.01f,  28.94f, 270.0f, false},
            {-340.16f, -876.79f,  30.90f, 245.0f, false},
            { 388.38f, -215.69f,  56.76f,   1.8f, false},
            { 127.56f,   15.10f,  68.00f, 340.0f, false},
            { 452.70f,-1020.14f,  28.37f, 341.0f, false},
            { 486.35f, -948.22f,  26.64f,  88.0f, false},
            {-187.14f, -175.85f,  42.62f, 352.0f, false},
            { 714.03f, -981.63f,  23.54f,  58.0f, false},
            {1136.15f, -773.99f,  56.63f, 151.0f, false},
            {1147.65f, -985.05f,  45.48f,  14.9f, false},
            {-1334.63f,-1008.97f,  6.86f,  71.0f, true},
            {-1235.38f,-1647.45f,  3.51f, 254.0f, true},
            {-1051.57f, -867.25f,  5.12f,  26.5f, false},
            { 375.76f,-1612.06f,  29.29f,  27.9f, false},
            { 246.84f,-1162.08f,  28.16f,  60.0f, false},
            {-71.37f, -1339.44f,  29.25f,  60.5f, false},
            { 120.87f,-1709.28f,  28.58f, 321.0f, false},
            { 792.56f,-1862.28f,  28.52f,  35.3f, false},
            { 934.14f,-1812.94f,  29.81f, 149.8f, false},
            {1156.74f,-1474.25f,  33.97f,  30.1f, false},
            {-464.92f,-1718.74f,  18.66f, 329.2f, false},
            {-936.27f,-2692.02f,  16.11f, 298.6f, false},
            {-3139.04f,1086.71f,  20.23f, 341.6f, false},
            {-1886.25f,2016.57f, 139.95f,   1.7f, true},
            {-1804.77f, 804.13f, 137.51f, 201.5f, true},
            {1205.45f, 2658.35f,  36.82f, 311.2f, false},
            {1867.27f, 3696.30f,  33.60f,  12.1f, false},
            {2002.72f, 3769.42f,  31.18f, 150.1f, false},
            {1697.81f, 6414.36f,  31.73f,  61.3f, false},
            {-449.01f, 6052.35f,  31.34f,  36.6f, false},
        };
        for (const auto& s : kSpots) {
            parkingSpots.push_back({Vector3(s.x, s.y, s.z), s.h, s.rich, 0});
        }
    }

    void BuildDlcVehicleCache() {
        if (cacheBuilt) return;
        cacheBuilt = true;
        InitParkingSpots();

        static const std::unordered_set<Hash> kExcluded = {
            Joaat("oppressor"), Joaat("oppressor2"), Joaat("deluxo"), Joaat("stromberg"),
            Joaat("toreador"), Joaat("scramjet"), Joaat("vigilante"), Joaat("ruiner2"),
            Joaat("ruiner3"), Joaat("khanjali"), Joaat("rhino"), Joaat("apc"),
            Joaat("chernobog"), Joaat("thruster"), Joaat("rcbandito"), Joaat("minitank"),
            Joaat("barrage"), Joaat("menacer"), Joaat("insurgent3"), Joaat("technical3"),
            Joaat("halftrack"), Joaat("tampa3"), Joaat("dune3"), Joaat("dune4"),
            Joaat("dune5"), Joaat("phantom2"), Joaat("boxville5"), Joaat("wastelander"),
            Joaat("voltic2"), Joaat("blazer5"), Joaat("zhaba"), Joaat("formula"),
            Joaat("formula2"), Joaat("openwheel1"), Joaat("openwheel2"),
            Joaat("terbyte"), Joaat("brickade2"), Joaat("trailerlarge"),
            Joaat("pbus2"), Joaat("cerberus"), Joaat("cerberus2"), Joaat("cerberus3"),
            Joaat("monster3"), Joaat("monster4"), Joaat("monster5")
        };

        int total = natives::GET_NUM_DLC_VEHICLES();
        int added = 0;
        for (int i = 0; i < total; ++i) {
            Hash model = natives::GET_DLC_VEHICLE_MODEL(i);
            if (model == 0 || kExcluded.count(model)) continue;
            if (!natives::IS_MODEL_IN_CDIMAGE(model) || !natives::IS_MODEL_A_VEHICLE(model)) continue;

            int vclass = natives::GET_VEHICLE_CLASS_FROM_NAME(model);
            if ((vclass >= 0 && vclass <= 9) || vclass == 12) {
                classBuckets[vclass].push_back(model);
                allStreetDlc.push_back(model);
                added++;
            }
        }
        Log("MP DLC vehicle cache built: %d street-legal DLC models across %d total DLC entries.", added, total);
    }

    Hash PickModelForZone(const char* zone, bool preferRich) {
        bool rich = preferRich || IsRichZone(zone);
        static const int kRichClasses[] = {7, 6, 5, 2};
        static const int kCityClasses[] = {1, 2, 3, 4, 6, 8, 9, 0, 12};

        if (rich) {
            for (int tries = 0; tries < 6; ++tries) {
                int c = kRichClasses[rng() % 4];
                if (!classBuckets[c].empty()) return classBuckets[c][rng() % classBuckets[c].size()];
            }
        } else {
            for (int tries = 0; tries < 6; ++tries) {
                int c = kCityClasses[rng() % 9];
                if (!classBuckets[c].empty()) return classBuckets[c][rng() % classBuckets[c].size()];
            }
        }
        if (!allStreetDlc.empty()) return allStreetDlc[rng() % allStreetDlc.size()];
        return Joaat("elegy2");
    }

    void ApplyRandomDlcStyling(Vehicle v) {
        int c1 = static_cast<int>(rng() % 148);
        int c2 = static_cast<int>(rng() % 148);
        natives::SET_VEHICLE_COLOURS(v, c1, c2);
        natives::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
    }

    void CancelPendingModel() {
        if (pendingReq.active) {
            if (pendingReq.model != 0) {
                natives::SET_MODEL_AS_NO_LONGER_NEEDED(pendingReq.model);
            }
            pendingReq.active = false;
            pendingReq.model = 0;
        }
    }

    void ReleaseTrafficSlot(TrafficSlot& s) {
        if (s.driver != 0 && natives::DOES_ENTITY_EXIST(s.driver)) {
            natives::SET_PED_AS_NO_LONGER_NEEDED(&s.driver);
        }
        if (s.veh != 0 && natives::DOES_ENTITY_EXIST(s.veh)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&s.veh);
        }
        s.driver = 0;
        s.veh = 0;
    }

    void DeleteTrafficSlot(TrafficSlot& s) {
        if (s.driver != 0 && natives::DOES_ENTITY_EXIST(s.driver)) {
            natives::DELETE_PED(&s.driver);
        }
        if (s.veh != 0 && natives::DOES_ENTITY_EXIST(s.veh)) {
            natives::DELETE_VEHICLE(&s.veh);
        }
        s.driver = 0;
        s.veh = 0;
    }

    void CleanupAll() {
        CancelPendingModel();
        for (auto& s : traffic) ReleaseTrafficSlot(s);
        traffic.clear();
        for (auto& p : parkingSpots) {
            if (p.activeVeh != 0 && natives::DOES_ENTITY_EXIST(p.activeVeh)) {
                natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&p.activeVeh);
            }
            p.activeVeh = 0;
        }
    }

    void PollPendingModel(DWORD now) {
        if (!pendingReq.active) return;

        if (!natives::HAS_MODEL_LOADED(pendingReq.model)) {
            if ((now - pendingReq.startedAtMs) >= kAsyncModelTimeoutMs) {
                CancelPendingModel();
            }
            return;
        }

        // Model finished streaming asynchronously — spawn in a single non-blocking frame!
        Hash model = pendingReq.model;
        Vector3 pos = pendingReq.pos;
        float heading = pendingReq.heading;
        bool isHighway = pendingReq.isHighway;
        int spotIndex = pendingReq.spotIndex;
        pendingReq.active = false;
        pendingReq.model = 0;

        if (natives::IS_ANY_VEHICLE_NEAR_POINT(pos.x, pos.y, pos.z, 5.0f)) {
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(model);
            return;
        }

        Vehicle v = natives::CREATE_VEHICLE(model, pos.x, pos.y, pos.z + 0.25f, heading, FALSE, FALSE);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(model);
        if (!natives::DOES_ENTITY_EXIST(v)) return;
        natives::ProtectMpVehicle(v);

        natives::SET_VEHICLE_ON_GROUND_PROPERLY(v);
        ApplyRandomDlcStyling(v);

        if (spotIndex >= 0 && spotIndex < static_cast<int>(parkingSpots.size())) {
            natives::SET_VEHICLE_DOORS_LOCKED(v, 1);
            parkingSpots[spotIndex].activeVeh = v;
        } else {
            natives::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
            Ped driver = natives::CREATE_RANDOM_PED_AS_DRIVER(v, TRUE);
            if (!natives::DOES_ENTITY_EXIST(driver)) {
                natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
                return;
            }
            float cruiseSpeed = isHighway ? 20.0f : 12.0f;
            natives::SET_VEHICLE_FORWARD_SPEED(v, cruiseSpeed * 0.7f);
            natives::TASK_VEHICLE_DRIVE_WANDER(driver, v, cruiseSpeed, 786603);
            traffic.push_back({v, driver});
        }
    }

    void RequestTrafficCarAsync(Ped playerPed, const Vector3& pPos, DWORD now) {
        if (pendingReq.active) return;

        Entity refEnt = natives::IS_PED_IN_ANY_VEHICLE(playerPed, FALSE)
                            ? static_cast<Entity>(natives::GET_VEHICLE_PED_IS_IN(playerPed, FALSE))
                            : static_cast<Entity>(playerPed);
        Vector3 fwd = natives::GET_ENTITY_FORWARD_VECTOR(refEnt);
        float len = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
        if (len < 0.01f) { fwd.x = 0.0f; fwd.y = 1.0f; }
        else { fwd.x /= len; fwd.y /= len; }

        Vector3 search(pPos.x + fwd.x * kTrafficSpawnDist, pPos.y + fwd.y * kTrafficSpawnDist, pPos.z);
        Vector3 desired(search.x + fwd.x * 90.0f, search.y + fwd.y * 90.0f, pPos.z);

        Vector3 nodePos;
        float nodeHeading = 0.0f;
        bool isHighway = false;
        bool found = false;

        constexpr int kBadNodeFlags = 1 | 8 | 32 | 128 | 1024;
        for (int nth = 1; nth <= 5; ++nth) {
            if (!natives::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION(
                    search.x, search.y, search.z, desired.x, desired.y, desired.z,
                    nth, &nodePos, &nodeHeading, 0, 3.0f, 0.0f)) {
                continue;
            }
            float d = natives::Distance3D(pPos, nodePos);
            if (d < 65.0f || d > kTrafficDespawnDist - 50.0f) continue;

            int density = 0, flags = 0;
            natives::GET_VEHICLE_NODE_PROPERTIES(nodePos.x, nodePos.y, nodePos.z, &density, &flags);
            if ((flags & kBadNodeFlags) != 0) continue;

            isHighway = (flags & 64) != 0;
            found = true;
            break;
        }
        if (!found) return;

        const char* zone = natives::GET_NAME_OF_ZONE(nodePos.x, nodePos.y, nodePos.z);
        if (IsBlockedTrafficZone(zone)) return;
        if (natives::IS_ANY_VEHICLE_NEAR_POINT(nodePos.x, nodePos.y, nodePos.z, 7.5f)) return;

        Hash model = PickModelForZone(zone, false);
        natives::REQUEST_MODEL(model);
        pendingReq = {true, model, now, nodePos, nodeHeading, isHighway, -1};
    }

    void TickParkingLots(Ped playerPed, const Vector3& pPos, DWORD now) {
        Vehicle playerVeh = natives::IS_PED_IN_ANY_VEHICLE(playerPed, FALSE)
                                ? natives::GET_VEHICLE_PED_IS_IN(playerPed, FALSE)
                                : 0;

        int activeParkedCount = 0;
        for (auto& spot : parkingSpots) {
            if (spot.activeVeh == 0) continue;
            if (!natives::DOES_ENTITY_EXIST(spot.activeVeh) || natives::IS_ENTITY_DEAD(spot.activeVeh)) {
                spot.activeVeh = 0;
                continue;
            }
            if (playerVeh == spot.activeVeh) {
                natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&spot.activeVeh);
                spot.activeVeh = 0;
                continue;
            }
            if (natives::Distance3D(pPos, spot.pos) > kParkedDespawnRadius) {
                natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&spot.activeVeh);
                spot.activeVeh = 0;
                continue;
            }
            activeParkedCount++;
        }

        if (pendingReq.active || activeParkedCount >= kMaxParkedCars) return;

        for (int idx = 0; idx < static_cast<int>(parkingSpots.size()); ++idx) {
            auto& spot = parkingSpots[idx];
            if (spot.activeVeh != 0) continue;
            float d = natives::Distance3D(pPos, spot.pos);
            if (d <= kParkedSpawnRadius && d >= kParkedMinDist) {
                if (natives::IS_ANY_VEHICLE_NEAR_POINT(spot.pos.x, spot.pos.y, spot.pos.z, 4.5f)) continue;
                const char* zone = natives::GET_NAME_OF_ZONE(spot.pos.x, spot.pos.y, spot.pos.z);
                Hash model = PickModelForZone(zone, spot.richOnly);
                natives::REQUEST_MODEL(model);
                pendingReq = {true, model, now, spot.pos, spot.heading, false, idx};
                return;
            }
        }
    }

    void Tick(bool inOfflineMode, bool inInterior) {
        if (!inOfflineMode || inInterior || natives::IS_PLAYER_SWITCH_IN_PROGRESS() || natives::IS_CUTSCENE_ACTIVE()) {
            CancelPendingModel();
            if (!inOfflineMode) CleanupAll();
            return;
        }

        BuildDlcVehicleCache();
        if (allStreetDlc.empty()) return;

        Ped playerPed = natives::PLAYER_PED_ID();
        if (!natives::DOES_ENTITY_EXIST(playerPed) || natives::IS_ENTITY_DEAD(playerPed)) return;

        Vector3 pPos = natives::GET_ENTITY_COORDS(playerPed, TRUE);
        Vehicle playerVeh = natives::IS_PED_IN_ANY_VEHICLE(playerPed, FALSE)
                                ? natives::GET_VEHICLE_PED_IS_IN(playerPed, FALSE)
                                : 0;
        DWORD now = natives::GET_GAME_TIMER();

        // Complete any async model stream that finished loading
        PollPendingModel(now);

        // Maintain active traffic slots
        for (int i = static_cast<int>(traffic.size()) - 1; i >= 0; --i) {
            auto& s = traffic[i];
            if (s.veh == 0 || !natives::DOES_ENTITY_EXIST(s.veh) || natives::IS_ENTITY_DEAD(s.veh) ||
                playerVeh == s.veh || s.driver == 0 || !natives::DOES_ENTITY_EXIST(s.driver) ||
                natives::IS_ENTITY_DEAD(s.driver)) {
                ReleaseTrafficSlot(s);
                traffic.erase(traffic.begin() + i);
                continue;
            }
            Vector3 vp = natives::GET_ENTITY_COORDS(s.veh, TRUE);
            if (natives::Distance3D(pPos, vp) > kTrafficDespawnDist) {
                ReleaseTrafficSlot(s);
                traffic.erase(traffic.begin() + i);
            }
        }

        if (!pendingReq.active && static_cast<int>(traffic.size()) < kMaxTrafficSlots && now >= nextTrafficAttemptMs) {
            RequestTrafficCarAsync(playerPed, pPos, now);
            nextTrafficAttemptMs = now + kTrafficSpawnCooldownMs;
        }

        if (now >= nextParkingScanMs) {
            TickParkingLots(playerPed, pPos, now);
            nextParkingScanMs = now + 2000;
        }
    }
};

} // namespace lso
