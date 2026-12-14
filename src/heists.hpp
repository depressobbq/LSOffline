#pragma once

#include "backend_client.hpp"
#include "mission_passed.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include <cmath>
#include <string>
#include <vector>

namespace lso {

struct HeistScenarioMeta {
    std::string id;
    std::string scriptName;
    Vector3 targetPos;
    Vector3 escapeDropPos;
    const char* prepVehicle;
    const char* finaleVehicle;
    int guardCount;
    const char* targetLabel;
};

// Server-Authoritative Heist Scaffolding Engine (`data/config/heists.ini` + `lso_backend`)
// Supports Prep checklist tracking, setup fee enforcement, Finale unlock gating,
// playable Prep & Finale scaffolding, and full GTAO Heist Passed / RP transition screens.
class HeistManager {
public:
    bool active = false;
    bool isFinale = false;
    std::string activeHeistId;
    std::string activeTitle;
    std::string activeScript;
    int activePrepIdx = -1;
    int stage = 0; // 0 = reach & clear target / steal asset, 1 = deliver/escape to safehouse drop
    DWORD startedAtMs = 0;
    int64_t expectedPayout = 0;
    int64_t expectedRp = 0;

    Vector3 targetPos{};
    Vector3 dropoffPos{};
    Vehicle heistVehicle = 0;
    Blip objectiveBlip = 0;
    std::vector<Ped> guards;
    std::vector<Blip> guardBlips;
    Hash guardRelGroup = 0;
    bool relGroupInit = false;

    std::vector<BackendHeistInfo> catalog;
    bool requirePreps = true;
    DWORD lastSyncMs = 0;

    static const HeistScenarioMeta& MetaFor(const std::string& hid) {
        static const std::vector<HeistScenarioMeta> kMetas = {
            {"fleeca",           "heist_ctrl_rural.c",      {-2961.0f, 482.5f, 15.6f},  {724.0f, -970.0f, 24.1f},   "kuruma2",  "kuruma2",  5, "Fleeca Bank Western Highway"},
            {"jewel_store",      "heist_ctrl_jewel.c",      {-630.43f, -238.44f, 38.21f}, {724.0f, -970.0f, 24.1f},   "sanchez2", "lectro",   6, "Vangelico Fine Jewelry"},
            {"prison_break",     "fm_mission_controller.c", {1846.0f, 2586.0f, 45.6f},  {1725.0f, 3295.0f, 41.2f},  "velum",    "kuruma2",  7, "Bolingbroke Penitentiary"},
            {"pacific_standard", "heist_ctrl_finale.c",     {232.0f,  214.0f,  106.2f}, {-1586.0f, 5175.0f, 19.6f}, "lectro",   "lectro",   8, "Pacific Standard Public Deposit"},
            {"casino_heist",     "gb_casino_heist.c",       {926.0f,   47.0f,   81.1f}, {724.0f, -970.0f, 24.1f},   "stockade", "insurgent",8, "Diamond Casino Vault Access"},
            {"cayo_perico",      "heist_island_planning.c", {1208.0f, -3114.0f,  5.5f}, {-1599.0f, 5202.0f, 3.8f},  "insurgent","kuruma2",  8, "El Rubio's Logistics Compound"},
        };
        for (const auto& m : kMetas) {
            if (m.id == hid) return m;
        }
        return kMetas[0];
    }

    bool IsActive() const { return active; }

    void EnsureRelGroup() {
        if (relGroupInit) return;
        natives::ADD_RELATIONSHIP_GROUP("LSO_HEIST_SEC", &guardRelGroup);
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, guardRelGroup, Joaat("PLAYER"));
        natives::SET_RELATIONSHIP_BETWEEN_GROUPS(5, Joaat("PLAYER"), guardRelGroup);
        relGroupInit = true;
    }

    void SyncFromBackend(const std::string& playerId, bool force = false) {
        DWORD now = natives::GET_GAME_TIMER();
        if (!force && now - lastSyncMs < 5000) return;
        lastSyncMs = now;
        BackendClient::Instance().QueryHeists(playerId, catalog, requirePreps);
    }

    void Cleanup() {
        if (natives::DOES_BLIP_EXIST(objectiveBlip)) {
            natives::REMOVE_BLIP(&objectiveBlip);
            objectiveBlip = 0;
        }
        for (Blip& b : guardBlips) {
            if (natives::DOES_BLIP_EXIST(b)) natives::REMOVE_BLIP(&b);
        }
        guardBlips.clear();
        for (Ped& p : guards) {
            if (natives::DOES_ENTITY_EXIST(p)) natives::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
        guards.clear();
        if (heistVehicle != 0 && natives::DOES_ENTITY_EXIST(heistVehicle)) {
            natives::SET_VEHICLE_AS_NO_LONGER_NEEDED(&heistVehicle);
            heistVehicle = 0;
        }
        active = false;
        isFinale = false;
        activeHeistId.clear();
        activeTitle.clear();
        activeScript.clear();
        activePrepIdx = -1;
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

    bool isReconPrep = false;
    bool isVehStealPrep = false;

    static bool ContainsCI(const std::string& hay, const char* needle) {
        std::string h = hay, n = needle;
        for (char& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return h.find(n) != std::string::npos;
    }

    void SpawnHeistScene(const HeistScenarioMeta& meta, bool finaleMode) {
        ScopedBlockingWork guard;
        EnsureRelGroup();

        if (!finaleMode && isReconPrep) {
            // Recon / Scope Out prep: zero hostile guards, peaceful observation
            return;
        }

        // Spawn heist vehicle near the target site
        Hash vh = Joaat(finaleMode ? meta.finaleVehicle : meta.prepVehicle);
        if (!natives::IS_MODEL_IN_CDIMAGE(vh)) vh = Joaat("kuruma2");
        if (natives::LoadModel(vh, 3000)) {
            natives::CLEAR_AREA_OF_VEHICLES(targetPos.x, targetPos.y, targetPos.z, 10.0f, FALSE, FALSE, FALSE, FALSE, FALSE);
            Vector3 vehPos = {targetPos.x + 6.0f, targetPos.y + 4.0f, targetPos.z};
            Vector3 roadNode = vehPos;
            float roadH = 0.0f;
            if (natives::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION(
                    targetPos.x, targetPos.y, targetPos.z, 1.0f, 0.0f, 0.0f, 1, &roadNode, &roadH, 1, 3.0f, 0.0f)) {
                vehPos = roadNode;
            }
            float gz = vehPos.z;
            if (natives::GET_GROUND_Z_FOR_3D_COORD(vehPos.x, vehPos.y, vehPos.z + 10.0f, &gz, FALSE)) vehPos.z = gz + 0.4f;
            heistVehicle = natives::CREATE_VEHICLE(vh, vehPos.x, vehPos.y, vehPos.z, roadH, FALSE, TRUE);
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(vh);
            if (heistVehicle != 0 && natives::DOES_ENTITY_EXIST(heistVehicle)) {
                natives::SET_ENTITY_AS_MISSION_ENTITY(heistVehicle, TRUE, TRUE);
                natives::ProtectMpVehicle(heistVehicle);
                natives::SET_VEHICLE_ON_GROUND_PROPERLY(heistVehicle);
            }
        }

        if (!finaleMode && isVehStealPrep) {
            // Vehicle steal prep: parked target vehicle with no instant street shootout
            return;
        }

        // Spawn armed heist security guards (only for combat preps & finales)
        Hash gh = Joaat(finaleMode ? "s_m_y_swat_01" : "s_m_m_security_01");
        if (!natives::IS_MODEL_IN_CDIMAGE(gh)) gh = Joaat("g_m_m_armboss_01");
        if (natives::LoadModel(gh, 2500)) {
            int count = finaleMode ? meta.guardCount : std::max(3, meta.guardCount - 3);
            for (int i = 0; i < count; ++i) {
                float ang = (6.28318f / static_cast<float>(count)) * i;
                float gx = targetPos.x + std::cos(ang) * 9.0f;
                float gy = targetPos.y + std::sin(ang) * 9.0f;
                float gz = targetPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(gx, gy, targetPos.z + 18.0f, &gz, FALSE);
                Ped p = natives::CREATE_PED(26, gh, gx, gy, gz + 0.5f, ang * 57.3f, FALSE, TRUE);
                if (natives::DOES_ENTITY_EXIST(p)) {
                    natives::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
                    natives::SET_PED_RELATIONSHIP_GROUP_HASH(p, guardRelGroup);
                    natives::GIVE_WEAPON_TO_PED(p, Joaat(finaleMode ? "WEAPON_CARBINERIFLE" : "WEAPON_SMG"), 240, FALSE, TRUE);
                    natives::SET_PED_COMBAT_ATTRIBUTES(p, 46, TRUE);
                    natives::SET_PED_ACCURACY(p, finaleMode ? 45 : 35);
                    Blip b = natives::ADD_BLIP_FOR_ENTITY(p);
                    natives::SET_BLIP_SPRITE(b, 1);
                    natives::SET_BLIP_COLOUR(b, 1);
                    guards.push_back(p);
                    guardBlips.push_back(b);
                }
            }
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(gh);
        }
    }

    bool StartPrep(SessionHost& host, const std::string& heistId, int prepIdx) {
        if (active) {
            natives::Notify("~y~Finish or cancel your active Heist mission first.");
            return false;
        }
        int64_t pay = 0, rp = 0, setupFee = 0, bankAfter = 0, cashAfter = 0;
        std::string title, err;
        if (!BackendClient::Instance().StartHeistPrep(host.profile.playerId, heistId, prepIdx,
                                                      pay, rp, title, setupFee, bankAfter, cashAfter, err)) {
            natives::Notify("~r~Heist Prep Denied~s~\n" + err);
            return false;
        }
        if (setupFee > 0) {
            host.profile.bank = bankAfter;
            host.profile.cash = cashAfter;
            ProfileStore::Save(host.profile);
            natives::Notify("~y~Heist Setup Fee Paid:~s~ -$" + std::to_string(setupFee));
        }

        const auto& meta = MetaFor(heistId);
        Cleanup();
        active = true;
        isFinale = false;
        activeHeistId = heistId;
        activePrepIdx = prepIdx;
        activeTitle = "Heist Prep: " + title;
        activeScript = meta.scriptName;
        expectedPayout = pay;
        expectedRp = rp;
        startedAtMs = natives::GET_GAME_TIMER();
        stage = 0;
        isReconPrep = ContainsCI(title, "Scope") || ContainsCI(title, "Recon") ||
                      ContainsCI(title, "Schedule") || ContainsCI(title, "Intel") ||
                      ContainsCI(title, "Disguise");
        isVehStealPrep = !isReconPrep && (ContainsCI(title, "Kuruma") || ContainsCI(title, "Bike") ||
                                          ContainsCI(title, "Velum") || ContainsCI(title, "Bus"));

        // Keep Fleeca Scope Out right at the Fleeca Bank entrance without random street offset
        Vector3 rawTarget = isReconPrep
            ? meta.targetPos
            : Vector3{meta.targetPos.x + prepIdx * 45.0f, meta.targetPos.y - prepIdx * 35.0f, meta.targetPos.z};
        Vector3 roadTarget = rawTarget;
        float roadH = 0.0f;
        if (natives::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION(
                rawTarget.x, rawTarget.y, rawTarget.z, 1.0f, 0.0f, 0.0f, 1, &roadTarget, &roadH, 1, 3.0f, 0.0f)) {
            rawTarget = roadTarget;
        }
        float tgz = rawTarget.z;
        if (natives::GET_GROUND_Z_FOR_3D_COORD(rawTarget.x, rawTarget.y, rawTarget.z + 15.0f, &tgz, FALSE)) {
            rawTarget.z = tgz;
        }
        targetPos = rawTarget;
        dropoffPos = meta.escapeDropPos;

        SetObjectiveBlip(targetPos, 500, 5, activeTitle);
        BackendClient::Instance().Script(activeScript, "HEIST_PREP_LAUNCH", "OK", title);
        BackendClient::Instance().State("MISSION", activeTitle);
        if (isReconPrep) {
            natives::Notify("~y~" + activeTitle + "~s~\nDrive to the ~y~target site~s~ peacefully to scope it out, then return to the safehouse.");
        } else if (isVehStealPrep) {
            natives::Notify("~y~" + activeTitle + "~s~\nLocate the ~y~target vehicle~s~ and bring it back to the safehouse.");
        } else {
            natives::Notify("~y~" + activeTitle + "~s~\nHead to the ~y~target site~s~ & secure the heist equipment!");
        }
        return true;
    }

    bool StartFinale(SessionHost& host, const std::string& heistId) {
        if (active) {
            natives::Notify("~y~Finish or cancel your active Heist mission first.");
            return false;
        }
        int64_t pay = 0, rp = 0;
        std::string title, err;
        if (!BackendClient::Instance().StartHeistFinale(host.profile.playerId, heistId, pay, rp, title, err)) {
            natives::Notify("~r~Heist Finale Locked~s~\n" + err);
            return false;
        }

        const auto& meta = MetaFor(heistId);
        Cleanup();
        active = true;
        isFinale = true;
        activeHeistId = heistId;
        activePrepIdx = -1;
        activeTitle = title + " — FINALE";
        activeScript = meta.scriptName;
        expectedPayout = pay;
        expectedRp = rp;
        startedAtMs = natives::GET_GAME_TIMER();
        stage = 0;

        targetPos = meta.targetPos;
        dropoffPos = meta.escapeDropPos;

        SetObjectiveBlip(targetPos, 500, 2, std::string(meta.targetLabel) + " (Heist Finale)");
        BackendClient::Instance().Script(activeScript, "HEIST_FINALE_LAUNCH", "OK", title);
        BackendClient::Instance().State("MISSION", activeTitle);
        natives::Notify("~g~" + activeTitle + "~s~\nAssault ~y~" + std::string(meta.targetLabel) +
                        "~s~, breach the vault & escape to the buyer drop-off!");
        return true;
    }

    bool sceneSpawned = false;

    void Tick(SessionHost& host, bool worldActive) {
        if (!active) {
            sceneSpawned = false;
            return;
        }
        if (!worldActive) {
            Cleanup();
            sceneSpawned = false;
            return;
        }

        Ped player = natives::PLAYER_PED_ID();
        if (natives::IS_ENTITY_DEAD(player)) {
            natives::Notify("~r~" + activeTitle + " Failed~s~ (You died).");
            Cleanup();
            sceneSpawned = false;
            return;
        }

        Vector3 ppos = natives::GET_ENTITY_COORDS(player, TRUE);

        // Stage 0: Approach site (spawn guards + heist vehicle once within 110m so streaming is clean!), clear & grab asset
        if (stage == 0) {
            float dist = natives::Distance3D(ppos, targetPos);
            if (!sceneSpawned && dist < 115.0f) {
                sceneSpawned = true;
                SpawnHeistScene(MetaFor(activeHeistId), isFinale);
            }
            if (sceneSpawned) {
                if (!isFinale && isReconPrep && natives::GET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID()) > 0) {
                    natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
                    natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
                }
                int alive = 0;
                for (size_t i = 0; i < guards.size(); ++i) {
                    if (natives::DOES_ENTITY_EXIST(guards[i]) && !natives::IS_ENTITY_DEAD(guards[i])) {
                        alive++;
                        if (natives::Distance3D(ppos, natives::GET_ENTITY_COORDS(guards[i], TRUE)) < 25.0f) {
                            natives::TaskCombatIfNotInCombat(guards[i], player);
                        }
                    } else if (i < guardBlips.size() && natives::DOES_BLIP_EXIST(guardBlips[i])) {
                        natives::REMOVE_BLIP(&guardBlips[i]);
                        guardBlips[i] = 0;
                    }
                }
                float gz = targetPos.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(targetPos.x, targetPos.y, targetPos.z + 10.0f, &gz, FALSE);
                natives::DRAW_MARKER(1, targetPos.x, targetPos.y, gz - 0.15f, 0, 0, 0, 0, 0, 0,
                                     3.2f, 3.2f, 1.4f, 65, 235, 120, 175, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                float dx = ppos.x - targetPos.x;
                float dy = ppos.y - targetPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(ppos.z - targetPos.z);

                if (!isFinale && isVehStealPrep && heistVehicle != 0 && natives::DOES_ENTITY_EXIST(heistVehicle) &&
                    natives::IS_PED_IN_ANY_VEHICLE(player, FALSE) &&
                    natives::GET_VEHICLE_PED_IS_IN(player, FALSE) == heistVehicle) {
                    stage = 1;
                    SetObjectiveBlip(dropoffPos, 500, 2, "Heist Planning Safehouse");
                    natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                    natives::Notify("~y~Vehicle Secured!~s~ Deliver it back to the ~g~safehouse drop-off~s~!");
                    return;
                }

                bool canInteract = isFinale ? (alive == 0) : true;
                if (canInteract && dist2D < 5.0f && dz < 6.0f) {
                    natives::ShowHelp(isFinale
                                      ? "Press ~INPUT_CONTEXT~ to ~g~breach the vault & secure the take~s~!"
                                      : (isReconPrep
                                          ? "Press ~INPUT_CONTEXT~ to ~y~scope out the target~s~!"
                                          : "Press ~INPUT_CONTEXT~ to ~y~secure the heist equipment~s~!"));
                    if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                        stage = 1;
                        SetObjectiveBlip(dropoffPos, 500, 2, isFinale ? "Heist Buyer Drop-Off" : "Heist Planning Safehouse");
                        natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                        natives::Notify(isFinale
                                        ? "~g~Take Secured!~s~ Escape in the getaway vehicle to the ~g~buyer drop-off~s~!"
                                        : "~y~Objective Complete!~s~ Return to the ~g~safehouse drop-off~s~!");
                    }
                }
            }
            return;
        }

        // Stage 1: Deliver to drop-off & settle authoritatively with lso_backend + GTAO Mission/Heist Passed Screen!
        if (stage == 1) {
            natives::DRAW_MARKER(1, dropoffPos.x, dropoffPos.y, dropoffPos.z - 0.8f, 0, 0, 0, 0, 0, 0,
                                 5.5f, 5.5f, 1.8f, 70, 240, 115, 175, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
            if (natives::Distance3D(ppos, dropoffPos) < 7.5f) {
                int elapsedSec = std::max(1, static_cast<int>((natives::GET_GAME_TIMER() - startedAtMs) / 1000));
                int64_t prevRp = host.profile.rp;
                int prevRank = host.profile.rank;

                BackendTxResult res = isFinale
                    ? BackendClient::Instance().CompleteHeistFinale(host.profile.playerId, activeHeistId, elapsedSec)
                    : BackendClient::Instance().CompleteHeistPrep(host.profile.playerId, activeHeistId, activePrepIdx, elapsedSec);

                std::string finishedTitle = activeTitle;
                bool wasFinale = isFinale;
                if (res.approved) {
                    host.profile.bank = res.bank;
                    host.profile.cash = res.cash;
                    host.profile.rp   = res.rp;
                    host.profile.rank = res.rank;
                    host.profile.totalEarned += res.finalAmount;
                    ProfileStore::Save(host.profile);

                    MissionPassedOverlay::Instance().Show(
                        wasFinale ? "HEIST PASSED" : "HEIST PREP PASSED",
                        finishedTitle,
                        res.finalAmount, res.finalRp > 0 ? res.finalRp : expectedRp,
                        prevRp, res.rp, prevRank, res.rank,
                        res.curRankRp, res.nextRankRp, elapsedSec);
                } else {
                    natives::Notify("~r~Heist Settlement Error:~s~ " + res.error);
                }

                Cleanup();
                sceneSpawned = false;
                SyncFromBackend(host.profile.playerId, true);
            }
        }
    }
};

} // namespace lso
