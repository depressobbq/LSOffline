#pragma once

#include "natives.hpp"
#include "session_host.hpp"
#include "settings.hpp"
#include <string>
#include <vector>

namespace lso {

enum class AmbientEventType {
    None,
    GangAttack,       // Red shaded circle + armed gang members
    SmugglerDrop,     // Green crate drop guarded by smugglers
    PriorityExportCar // High-value parked car to deliver to Terminal Docks
};

// Local Offline Living Freemode World Event Scheduler
// Automatically spawns dynamic GTAO-style world events around Los Santos while roaming!
class FreemodeEvents {
public:
    AmbientEventType activeEvent = AmbientEventType::None;
    std::string eventTitle;
    Vector3 eventPos;
    Vector3 dockDropoff = Vector3(1170.1599f, -2973.4897f, 4.902108f);
    float dockRadius = 7.0f;
    int dockBlipSprite = 780;
    int dockBlipColor = 5;
    std::string exportModelName = "turismor";
    int stage = 0; // 0=waiting for player approach, 1=engaged/active, 2=collect/deliver
    int64_t rewardCash = 0;
    int64_t rewardRp = 0;

    DWORD nextEventAtMs = 0;
    DWORD eventExpiresAtMs = 0;

    Blip radiusBlip = 0;
    Blip iconBlip = 0;
    Vehicle exportCar = 0;
    bool exportSpawnAttempted = false;
    std::vector<Ped> enemies;
    Hash gangRelGroup = 0;
    bool relGroupInit = false;

    void EnsureRelGroup() {
        if (relGroupInit) return;
        natives::ADD_RELATIONSHIP_GROUP("LSO_FREEMODE_HOSTILE", &gangRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, gangRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, Joaat("PLAYER"), gangRelGroup);
        relGroupInit = true;
    }

    void Cleanup() {
        if (natives::DOES_BLIP_EXIST(radiusBlip)) { natives::REMOVE_BLIP(&radiusBlip); radiusBlip = 0; }
        if (natives::DOES_BLIP_EXIST(iconBlip))   { natives::REMOVE_BLIP(&iconBlip);   iconBlip = 0; }
        for (Ped& p : enemies) {
            if (natives::DOES_ENTITY_EXIST(p)) natives::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
        enemies.clear();
        if (exportCar != 0 && natives::DOES_ENTITY_EXIST(exportCar)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&exportCar);
            exportCar = 0;
        }
        activeEvent = AmbientEventType::None;
        exportSpawnAttempted = false;
        eventTitle.clear();
        stage = 0;
    }

    void ScheduleNext(DWORD delayMs = 95000) {
        nextEventAtMs = natives::GET_GAME_TIMER() + delayMs;
    }

    void SpawnEventEnemies(const Vector3& center, int count) {
        ScopedBlockingWork blockingGuard;
        EnsureRelGroup();
        Hash m = Joaat("g_m_y_lost_01");
        if (!natives::LoadModel(m, 2500)) return;
        static const float off[6][2] = {{5,2},{-5,3},{3,-5},{-4,-4},{7,-1},{-6,1}};
        Ped player = natives::PLAYER_PED_ID();
        for (int i = 0; i < count && i < 6; ++i) {
            float x = center.x + off[i][0];
            float y = center.y + off[i][1];
            float z = center.z;
            float gz = 0.0f;
            if (natives::GET_GROUND_Z_FOR_3D_COORD(x, y, center.z + 15.0f, &gz, FALSE)) {
                z = gz + 0.25f;
            }
            Ped g = natives::CREATE_PED(26, m, x, y, z, 0.0f, FALSE, FALSE);
            if (natives::DOES_ENTITY_EXIST(g)) {
                natives::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
                natives::SET_PED_RELATIONSHIP_GROUP_HASH(g, gangRelGroup);
                natives::GIVE_WEAPON_TO_PED(g, Joaat("WEAPON_PISTOL"), 200, FALSE, TRUE);
                natives::SET_PED_ACCURACY(g, 30);
                natives::SET_PED_COMBAT_ATTRIBUTES(g, 46, TRUE);
                natives::TASK_COMBAT_PED(g, player, 0, 16);
                enemies.push_back(g);
            }
        }
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
    }

    void SpawnRandomEvent() {
        Cleanup();
        if (!OfflineSettings::Instance().enableFreemodeEvents) return;
        DWORD t = natives::GET_GAME_TIMER();
        bool allowGangs = OfflineSettings::Instance().enableGangWars;
        int roll = allowGangs ? static_cast<int>((t / 17) % 3) : (1 + static_cast<int>((t / 17) % 2));

        if (roll == 0) {
            // Gang Attack (synced from lso_backend data/spawns.tsv)
            auto backendGangs = WorldDataCache::Instance().FindSpawns("freemode", "gang_attack");
            if (!backendGangs.empty()) {
                size_t i = static_cast<size_t>((t / 29)) % backendGangs.size();
                eventTitle = backendGangs[i]->label.empty() ? "Gang Attack" : backendGangs[i]->label;
                eventPos = Vector3(backendGangs[i]->x, backendGangs[i]->y, backendGangs[i]->z);
            } else {
                static const struct { const char* name; Vector3 pos; } kGangs[] = {
                    {"Gang Attack: Grapeseed Farm", Vector3(2446.646f, 4976.477f, 56.537f)},
                    {"Gang Attack: Strawberry Underpass", Vector3(-145.745f, -1167.937f, 24.282f)},
                    {"Gang Attack: Rancho Yard", Vector3(396.811f, -1643.665f, 28.293f)},
                    {"Gang Attack: McKenzie Airfield", Vector3(2137.409f, 4816.817f, 40.196f)},
                };
                int i = static_cast<int>((t / 29) % 4);
                eventTitle = kGangs[i].name;
                eventPos = kGangs[i].pos;
            }
            activeEvent = AmbientEventType::GangAttack;
            rewardCash = 32000;
            rewardRp = 1000;

            radiusBlip = natives::ADD_BLIP_FOR_RADIUS(eventPos.x, eventPos.y, eventPos.z, 55.0f);
            natives::SET_BLIP_COLOUR(radiusBlip, 1);
            natives::SET_BLIP_ALPHA(radiusBlip, 110);

            iconBlip = natives::ADD_BLIP_FOR_COORD(eventPos.x, eventPos.y, eventPos.z);
            natives::SET_BLIP_SPRITE(iconBlip, 310); // Skull
            natives::SET_BLIP_COLOUR(iconBlip, 1);
            natives::SET_BLIP_AS_SHORT_RANGE(iconBlip, FALSE);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(eventTitle.c_str());
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(iconBlip);

            natives::Notify("~r~Freemode Event:~s~ " + eventTitle + " active! Clear the red zone for ~$32,000.");
        } else if (roll == 1) {
            // Smuggler Stash Drop (synced from lso_backend data/spawns.tsv)
            auto backendDrops = WorldDataCache::Instance().FindSpawns("freemode", "smuggler_drop");
            if (!backendDrops.empty()) {
                size_t i = static_cast<size_t>((t / 31)) % backendDrops.size();
                eventTitle = backendDrops[i]->label.empty() ? "Smuggler Stash Drop" : backendDrops[i]->label;
                eventPos = Vector3(backendDrops[i]->x, backendDrops[i]->y, backendDrops[i]->z);
            } else {
                static const Vector3 kDrops[] = {
                    Vector3(-1814.0f, -1211.0f, 13.0f),
                    Vector3(1224.0f, -2981.0f, 5.9f),
                    Vector3(-490.0f, -2179.0f, 9.3f),
                    Vector3(2136.0f, 4780.0f, 40.9f),
                };
                int i = static_cast<int>((t / 31) % 4);
                eventTitle = "Smuggler Stash Drop";
                eventPos = kDrops[i];
            }
            activeEvent = AmbientEventType::SmugglerDrop;
            rewardCash = 45000;
            rewardRp = 1300;

            iconBlip = natives::ADD_BLIP_FOR_COORD(eventPos.x, eventPos.y, eventPos.z);
            natives::SET_BLIP_SPRITE(iconBlip, 478); // Crate
            natives::SET_BLIP_COLOUR(iconBlip, 2);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME("Smuggler Stash Drop");
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(iconBlip);

            natives::Notify("~g~Freemode Event:~s~ A ~g~Smuggler Stash Drop~s~ has appeared on your map! ($45,000)");
        } else {
            // Priority Export Vehicle (synced from lso_backend data/exotic_exports.tsv)
            const auto& ex = WorldDataCache::Instance().exotics;
            if (ex.loaded) {
                dockDropoff = Vector3(ex.dropX, ex.dropY, ex.dropZ);
                dockRadius = ex.radius > 1.0f ? ex.radius : 7.0f;
                dockBlipSprite = ex.blipSprite > 0 ? ex.blipSprite : 780;
                dockBlipColor = ex.blipColor;
            }
            if (ex.loaded && !ex.spawns.empty()) {
                size_t i = static_cast<size_t>((t / 23) % ex.spawns.size());
                eventPos = Vector3(ex.spawns[i].x, ex.spawns[i].y, ex.spawns[i].z);
            } else {
                static const Vector3 kSpots[] = {
                    Vector3(-1297.199f, 252.495f, 61.813f),
                    Vector3(-1114.101f, 479.205f, 81.161f),
                    Vector3(-712.5f, -155.8f, 37.0f),
                };
                eventPos = kSpots[static_cast<int>((t / 23) % 3)];
            }
            if (ex.loaded && !ex.models.empty()) {
                exportModelName = ex.models[static_cast<size_t>((t / 17) % ex.models.size())];
            } else {
                exportModelName = "turismor";
            }

            activeEvent = AmbientEventType::PriorityExportCar;
            eventTitle = "Exotic Export Vehicle";
            rewardCash = 60000;
            rewardRp = 1600;

            iconBlip = natives::ADD_BLIP_FOR_COORD(eventPos.x, eventPos.y, eventPos.z);
            natives::SET_BLIP_SPRITE(iconBlip, 225);
            natives::SET_BLIP_COLOUR(iconBlip, 2);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME("Exotic Export Vehicle");
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(iconBlip);

            natives::Notify("~b~Exotic Export:~s~ High-value target car spotted on radar! Deliver to Terminal Docks for ~g~$60,000~s~.");
        }

        stage = 0;
        eventExpiresAtMs = t + 480000; // 8 minutes before rotating
        Log("Spawned ambient Freemode event: %s", eventTitle.c_str());
    }

    void Tick(SessionHost& host, bool inPseudoOnline, bool inInterior) {
        if (!inPseudoOnline || !OfflineSettings::Instance().enableFreemodeEvents) {
            if (activeEvent != AmbientEventType::None) Cleanup();
            return;
        }
        if (activeEvent == AmbientEventType::GangAttack && !OfflineSettings::Instance().enableGangWars) {
            Cleanup();
            return;
        }

        DWORD now = natives::GET_GAME_TIMER();
        if (nextEventAtMs == 0) {
            // First ambient Freemode event spawns 35s after entering Los Santos Offline!
            ScheduleNext(35000);
            return;
        }

        if (activeEvent == AmbientEventType::None) {
            if (!inInterior && now >= nextEventAtMs) {
                SpawnRandomEvent();
            }
            return;
        }

        if (now > eventExpiresAtMs && stage == 0) {
            natives::Notify("~y~Freemode Event expired:~s~ " + eventTitle);
            Cleanup();
            ScheduleNext(90000);
            return;
        }

        if (inInterior) return;

        Ped ped = natives::PLAYER_PED_ID();
        Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);

        if (activeEvent == AmbientEventType::GangAttack) {
            float dist = natives::Distance3D(pPos, eventPos);
            if (stage == 0 && dist < 55.0f) {
                SpawnEventEnemies(eventPos, 6);
                natives::Notify("~r~Gang Attack triggered!~s~ Eliminate all 6 gang members.");
                stage = 1;
            } else if (stage == 1) {
                int alive = 0;
                for (Ped g : enemies) {
                    if (natives::DOES_ENTITY_EXIST(g) && !natives::IS_ENTITY_DEAD(g)) alive++;
                }
                if (alive == 0) {
                    host.GrantReward(rewardCash, rewardRp, eventTitle + " Cleared", true);
                    natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
                    Cleanup();
                    ScheduleNext(150000);
                }
            }
        } else if (activeEvent == AmbientEventType::SmugglerDrop) {
            float dx = pPos.x - eventPos.x;
            float dy = pPos.y - eventPos.y;
            float dist2D = std::sqrt(dx * dx + dy * dy);
            float dz = std::fabs(pPos.z - eventPos.z);
            if (dist2D < 100.0f) {
                float gz = eventPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(eventPos.x, eventPos.y, eventPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, eventPos.x, eventPos.y, gz - 0.15f, 0,0,0, 0,0,0, 2.6f,2.6f,1.2f, 40,220,90,175, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
            }
            if (stage == 0 && dist2D < 70.0f) {
                SpawnEventEnemies(eventPos, 4);
                stage = 1;
            }
            if (dist2D < 3.5f && dz < 5.0f) {
                host.GrantReward(rewardCash, rewardRp, "Smuggler Stash Collected", false);
                natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
                Cleanup();
                ScheduleNext(150000);
            }
        } else if (activeEvent == AmbientEventType::PriorityExportCar) {
            if (stage == 0) {
                float dist = natives::Distance3D(pPos, eventPos);
                if (dist < 160.0f) {
                    natives::DRAW_MARKER(2, eventPos.x, eventPos.y, eventPos.z + 2.4f, 0,0,0, 180.0f,0,0, 1.2f,1.2f,1.2f, 40,230,90,210, TRUE,TRUE,2,FALSE,nullptr,nullptr,FALSE);
                }
                if (dist < 170.0f && !exportSpawnAttempted && exportCar == 0) {
                    exportSpawnAttempted = true;
                    ScopedBlockingWork blockingGuard;
                    Hash m = Joaat(exportModelName.c_str());
                    if (!natives::IS_MODEL_IN_CDIMAGE(m)) m = Joaat("turismor");
                    if (natives::LoadModel(m, 2500)) {
                        natives::REQUEST_COLLISION_AT_COORD(eventPos.x, eventPos.y, eventPos.z);
                        float cz = eventPos.z;
                        float gz = 0.0f;
                        if (natives::GET_GROUND_Z_FOR_3D_COORD(eventPos.x, eventPos.y, eventPos.z + 10.0f, &gz, FALSE)) cz = gz + 0.35f;
                        exportCar = natives::CREATE_VEHICLE(m, eventPos.x, eventPos.y, cz, 0.0f, FALSE, FALSE);
                        natives::SET_MODEL_AS_NO_LONGER_NEEDED(m);
                        if (natives::DOES_ENTITY_EXIST(exportCar)) {
                            natives::SET_ENTITY_AS_MISSION_ENTITY(exportCar, TRUE, TRUE);
                            natives::ProtectMpVehicle(exportCar);
                            natives::SET_VEHICLE_ON_GROUND_PROPERLY(exportCar);
                            natives::SET_VEHICLE_COLOURS(exportCar, 89, 0);
                            natives::SET_VEHICLE_DOORS_LOCKED(exportCar, 1);
                        }
                    }
                    SpawnEventEnemies(eventPos, 3);
                }
                if (exportCar != 0 && natives::DOES_ENTITY_EXIST(exportCar) &&
                    natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
                    natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == exportCar) {
                    stage = 1;
                    if (natives::DOES_BLIP_EXIST(iconBlip)) natives::REMOVE_BLIP(&iconBlip);
                    iconBlip = natives::ADD_BLIP_FOR_COORD(dockDropoff.x, dockDropoff.y, dockDropoff.z);
                    natives::SET_BLIP_SPRITE(iconBlip, dockBlipSprite);
                    natives::SET_BLIP_COLOUR(iconBlip, dockBlipColor);
                    natives::SET_BLIP_ROUTE(iconBlip, TRUE);
                    natives::Notify("~g~Exotic Export:~s~ Deliver the vehicle to the Terminal Docks!");
                }
            } else if (stage == 1) {
                if (!natives::DOES_ENTITY_EXIST(exportCar) || natives::IS_ENTITY_DEAD(exportCar)) {
                    natives::Notify("~r~Exotic Export vehicle destroyed!");
                    Cleanup();
                    ScheduleNext(120000);
                    return;
                }
                float dx = pPos.x - dockDropoff.x;
                float dy = pPos.y - dockDropoff.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - dockDropoff.z);
                natives::DRAW_MARKER(1, dockDropoff.x, dockDropoff.y, dockDropoff.z - 1.0f, 0,0,0, 0,0,0, 6.0f,6.0f,1.8f, 245,210,50,200, FALSE,FALSE,2,FALSE,nullptr,nullptr,FALSE);
                if (dist2D < dockRadius && dz < 6.0f && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
                    natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) == exportCar) {
                    Vehicle toDelete = exportCar;
                    exportCar = 0;
                    natives::SET_VEHICLE_FORWARD_SPEED(toDelete, 0.0f);
                    natives::TASK_LEAVE_VEHICLE(ped, toDelete, 16);
                    natives::SET_VEHICLE_DOORS_LOCKED(toDelete, 2);
                    natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&toDelete);
                    host.GrantReward(rewardCash, rewardRp, "Exotic Export Delivered", true);
                    natives::PLAY_SOUND_FRONTEND(-1, "Mission_Pass_Notify", "DLC_HEISTS_GENERAL_FRONTEND_SOUNDS", TRUE);
                    Cleanup();
                    ScheduleNext(160000);
                }
            }
        }
    }
};

} // namespace lso
