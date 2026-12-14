#pragma once

#include "backend_client.hpp"
#include "cutscene_runner.hpp"
#include "interior_runners.hpp"
#include "ipl_registry.hpp"
#include "natives.hpp"
#include "profile.hpp"
#include "script_loader.hpp"
#include "session_host.hpp"
#include <string>
#include <vector>

namespace lso {

class WorldState {
public:
    bool active = false;
    bool mpMapLoaded = false;
    Hash savedStoryModel = 0;
    Vector3 savedStoryPos;
    float savedStoryHeading = 0.0f;

    // Currently occupied Online property interior (empty = outdoors in Los Santos)
    std::string currentInteriorPropId;
    Interior pinnedInteriorId = 0;
    DWORD lastDoorTransitionMs = 0;
    DWORD postRespawnGuardUntilMs = 0;

    Vehicle activePersonalVehicle = 0;
    Blip personalVehicleBlip = 0;
    bool personalVehicleDestroyed = false;
    int activePersonalGarageIdx = -1;
    mutable DWORD wheelHoldStartMs = 0;
    bool openBusinessDeskRequested = false;
    std::string startBusinessSetupPropId;
    Blip gpsBlip = 0;
    std::vector<Blip> propertyBlips;
    InteriorRunners runners;
    std::vector<std::pair<Vehicle, size_t>> garageDisplayCars;

    void ClearGarageDisplayCars() {
        for (auto& kv : garageDisplayCars) {
            Vehicle v = kv.first;
            if (v != 0 && natives::DOES_ENTITY_EXIST(v)) {
                natives::DELETE_VEHICLE(&v);
            }
        }
        garageDisplayCars.clear();
    }

    void SpawnGarageDisplayCars(const PlayerProfile& profile) {
        ClearGarageDisplayCars();
        static const struct { float x, y, z, h; } kBays[10] = {
            {223.4f, -978.0f, -99.0f, 270.0f},
            {223.4f, -982.5f, -99.0f, 270.0f},
            {223.4f, -987.0f, -99.0f, 270.0f},
            {223.4f, -991.5f, -99.0f, 270.0f},
            {223.4f, -996.0f, -99.0f, 270.0f},
            {233.4f, -978.0f, -99.0f,  90.0f},
            {233.4f, -982.5f, -99.0f,  90.0f},
            {233.4f, -987.0f, -99.0f,  90.0f},
            {233.4f, -991.5f, -99.0f,  90.0f},
            {233.4f, -996.0f, -99.0f,  90.0f},
        };
        size_t count = std::min<size_t>(profile.garage.size(), 10);
        for (size_t i = 0; i < count; ++i) {
            const auto& gv = profile.garage[i];
            Hash model = natives::IS_MODEL_IN_CDIMAGE(gv.modelHash) ? gv.modelHash : Joaat("elegy2");
            if (!natives::LoadModel(model, 1500)) continue;
            Vehicle v = natives::CREATE_VEHICLE(model, kBays[i].x, kBays[i].y, kBays[i].z, kBays[i].h, FALSE, FALSE);
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(model);
            if (natives::DOES_ENTITY_EXIST(v)) {
                natives::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
                natives::SET_VEHICLE_ON_GROUND_PROPERLY(v);
                natives::SET_VEHICLE_COLOURS(v, gv.primaryColor, gv.secondaryColor);
                natives::SET_VEHICLE_NUMBER_PLATE_TEXT(v, gv.plate.c_str());
                natives::SET_VEHICLE_MOD_KIT(v, 0);
                if (gv.engineMod >= 0) natives::SET_VEHICLE_MOD(v, 11, gv.engineMod, FALSE);
                if (gv.brakesMod >= 0) natives::SET_VEHICLE_MOD(v, 12, gv.brakesMod, FALSE);
                if (gv.transMod  >= 0) natives::SET_VEHICLE_MOD(v, 13, gv.transMod, FALSE);
                if (gv.armorMod  >= 0) natives::SET_VEHICLE_MOD(v, 16, gv.armorMod, FALSE);
                natives::TOGGLE_VEHICLE_MOD(v, 18, gv.turbo ? TRUE : FALSE);
                natives::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
                garageDisplayCars.push_back({v, i});
            }
        }
        Log("Spawned %zu owned vehicles in 10-Car Physical Garage.", garageDisplayCars.size());
    }

    void LoadOnlineWorldIPLs() {
        if (mpMapLoaded) return;
        Log("Activating Online DLC map state...");
        // Let GTA V's native MP map switcher manage exterior Online map state cleanly
        // (Do NOT bulk-load all interior MILOs here—stream each interior only when entered!)
        natives::ENABLE_MP_DLC_MAPS(TRUE);
        natives::ON_ENTER_MP();
        OnlineWorldAssets::LoadAllExteriorOnlineIPLs();

        mpMapLoaded = true;
        Log("Online DLC map state & exterior assets active.");
    }

    void RestoreStreamingFocus() {
        Ped ped = natives::PLAYER_PED_ID();
        natives::CLEAR_FOCUS();
        natives::SET_FOCUS_ENTITY(ped);
        Vector3 pos = natives::GET_ENTITY_COORDS(ped, TRUE);
        natives::REQUEST_COLLISION_AT_COORD(pos.x, pos.y, pos.z);
    }

    // Properly loads, pins, and configures interior MLOs BEFORE teleporting the player inside
    // (never calls REFRESH_INTERIOR while standing inside the MLO, preventing RAGE deadlocks!)
    // Uses wall-clock GetTickCount64() timeouts so it is IMPOSSIBLE to hang on a loading screen.
    bool EnterPropertyInterior(const PropertyDef& def, bool isSetupComplete = true, PlayerProfile* profileRef = nullptr) {
        if (!def.hasInterior) return false;
        ScopedBlockingWork blockingGuard;
        bool staged = (!def.isBusiness || isSetupComplete);
        Log("Entering interior: %s (IPL=%s, staged=%d)", def.name.c_str(), def.primaryIpl.c_str(), staged ? 1 : 0);

        LoadOnlineWorldIPLs();

        // 1. Fade screen out (strict 800ms wall-clock cap)
        natives::DO_SCREEN_FADE_OUT(300);
        uint64_t t0 = GetTickCount64();
        while (!natives::IS_SCREEN_FADED_OUT() && (GetTickCount64() - t0) < 800) {
            Wait(0);
        }

        // 2. Clean up any previous interior state BEFORE requesting the new MLO
        runners.ClearInterior();
        ClearGarageDisplayCars();
        if (pinnedInteriorId != 0) {
            natives::UNPIN_INTERIOR(pinnedInteriorId);
            pinnedInteriorId = 0;
        }

        // 3. Stream the interior IPL WHILE player is still safely on the street!
        if (!def.primaryIpl.empty()) {
            natives::REQUEST_IPL(def.primaryIpl.c_str());
            uint64_t iplStart = GetTickCount64();
            while (!natives::IS_IPL_ACTIVE(def.primaryIpl.c_str()) && (GetTickCount64() - iplStart) < 1200) {
                Wait(10);
            }
        }

        // 4. Pin & configure interior entity sets BEFORE teleporting player inside
        // Only call REFRESH_INTERIOR when actually toggling entity sets (avoids RAGE rebuild stalls on base MLOs!)
        const auto& activeSets = staged ? def.entitySets : def.unsetupEntitySets;
        bool hasAnySets = !def.unsetupEntitySets.empty() || !def.entitySets.empty();
        Interior intId = natives::GET_INTERIOR_AT_COORDS(def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z);
        bool refreshedPreTeleport = false;
        if (intId != 0 && natives::IS_VALID_INTERIOR(intId)) {
            if (natives::IS_INTERIOR_DISABLED(intId)) {
                natives::DISABLE_INTERIOR(intId, FALSE);
            }
            natives::PIN_INTERIOR_IN_MEMORY(intId);
            natives::CAP_INTERIOR(intId, FALSE);
            if (hasAnySets) {
                for (const auto& s : def.unsetupEntitySets) natives::DISABLE_INTERIOR_PROP(intId, s.c_str());
                for (const auto& s : def.entitySets)        natives::DISABLE_INTERIOR_PROP(intId, s.c_str());
                for (const auto& setName : activeSets)      natives::ENABLE_INTERIOR_PROP(intId, setName.c_str());
                natives::REFRESH_INTERIOR(intId);
            }
            refreshedPreTeleport = true;

            uint64_t intStart = GetTickCount64();
            while (!natives::IS_INTERIOR_READY(intId) && (GetTickCount64() - intStart) < 1500) {
                Wait(20);
            }
            pinnedInteriorId = intId;
            Log("Interior %d ready pre-teleport (staged=%d, entitySets=%zu)", intId, staged ? 1 : 0, activeSets.size());
        }

        // 5. Eject cleanly if in vehicle, teleport ped to interior spawn (NEVER set SET_ENTITY_LOAD_COLLISION_FLAG on ped — avoids synchronous RAGE hang!)
        Ped ped = natives::PLAYER_PED_ID();
        if (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE)) {
            Vehicle v = natives::GET_VEHICLE_PED_IS_IN(ped, FALSE);
            natives::SET_VEHICLE_FORWARD_SPEED(v, 0.0f);
            natives::TASK_LEAVE_VEHICLE(ped, v, 16);
        }
        natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
        natives::FREEZE_ENTITY_POSITION(ped, TRUE);
        natives::REQUEST_COLLISION_AT_COORD(def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z);
        natives::SET_ENTITY_COORDS(ped, def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z,
                                   FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, def.interiorHeading);
        Wait(50);

        // Fallback pin if interior ID only became resolvable after moving into streaming range (skip REFRESH_INTERIOR while inside MLO to avoid RAGE deadlock)
        if (!refreshedPreTeleport) {
            intId = natives::GET_INTERIOR_AT_COORDS(def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z);
            if (intId != 0 && natives::IS_VALID_INTERIOR(intId)) {
                if (natives::IS_INTERIOR_DISABLED(intId)) {
                    natives::DISABLE_INTERIOR(intId, FALSE);
                }
                natives::PIN_INTERIOR_IN_MEMORY(intId);
                natives::CAP_INTERIOR(intId, FALSE);
                if (hasAnySets) {
                    for (const auto& s : def.unsetupEntitySets) natives::DISABLE_INTERIOR_PROP(intId, s.c_str());
                    for (const auto& s : def.entitySets)        natives::DISABLE_INTERIOR_PROP(intId, s.c_str());
                    for (const auto& setName : activeSets)      natives::ENABLE_INTERIOR_PROP(intId, setName.c_str());
                }
                uint64_t intStart = GetTickCount64();
                while (!natives::IS_INTERIOR_READY(intId) && (GetTickCount64() - intStart) < 1500) {
                    Wait(20);
                }
                pinnedInteriorId = intId;
                Log("Interior %d pinned post-teleport (staged=%d, entitySets=%zu)", intId, staged ? 1 : 0, activeSets.size());
            } else {
                Log("WARN: GET_INTERIOR_AT_COORDS returned 0 for %s", def.name.c_str());
            }
        }

        uint64_t colStart = GetTickCount64();
        while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (GetTickCount64() - colStart) < 1500) {
            natives::REQUEST_COLLISION_AT_COORD(def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z);
            Wait(20);
        }

        natives::SET_ENTITY_COORDS(ped, def.interiorSpawnPos.x, def.interiorSpawnPos.y, def.interiorSpawnPos.z,
                                   FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, def.interiorHeading);
        natives::FREEZE_ENTITY_POSITION(ped, FALSE);
        RestoreStreamingFocus();

        // Play the authentic Rockstar mocap intro cutscene once on first visit (when enabled in settings.ini)!
        if (profileRef && OfflineSettings::Instance().enableCutscenes) {
            if (const char* introCut = CutsceneRunner::IntroCutsceneForProperty(def.id)) {
                CutsceneRunner::Play(introCut, *profileRef, true);
                natives::SET_ENTITY_COORDS(natives::PLAYER_PED_ID(), def.interiorSpawnPos.x, def.interiorSpawnPos.y,
                                           def.interiorSpawnPos.z, FALSE, FALSE, FALSE, TRUE);
                natives::SET_ENTITY_HEADING(natives::PLAYER_PED_ID(), def.interiorHeading);
            }
        }

        if (def.isPhysicalGarage && profileRef) {
            SpawnGarageDisplayCars(*profileRef);
        } else {
            runners.ActivateInterior(def, staged);
        }

        currentInteriorPropId = def.id;
        lastDoorTransitionMs = natives::GET_GAME_TIMER();

        const char* rScript = ScriptLoader::RockstarScriptForProperty(def.id);
        BackendClient::Instance().Emit("INTERIOR", rScript, "ENTER_INTERIOR", "OK",
                                       def.name + " staged=" + std::to_string(staged ? 1 : 0) +
                                       " intId=" + std::to_string(pinnedInteriorId));
        BackendClient::Instance().State("INTERIOR", def.name);

        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::DO_SCREEN_FADE_IN(400);
        Log("Interior entry complete: %s", def.name.c_str());
        if (def.isPhysicalGarage) {
            natives::Notify("~b~Entered:~s~ " + def.name + "\nGet into any vehicle and accelerate to drive out.");
        } else if (def.isBusiness && !staged) {
            natives::Notify("~y~" + def.name + " needs setup.~s~\nWalk to the yellow terminal to launch the Setup Mission.");
        } else {
            natives::Notify("~b~Entered:~s~ " + def.name);
        }
        return true;
    }

    bool ExitPropertyInterior(const std::string& fallbackPropId = "") {
        std::string targetId = !currentInteriorPropId.empty() ? currentInteriorPropId : fallbackPropId;
        const PropertyDef* def = FindPropertyDef(targetId);
        if (!def) def = FindPropertyDef("apt_del_perro");
        if (!def) return false;

        ScopedBlockingWork blockingGuard;
        Log("Exiting interior back to street: %s", def->name.c_str());
        natives::DO_SCREEN_FADE_OUT(300);
        uint64_t fadeStart = GetTickCount64();
        while (!natives::IS_SCREEN_FADED_OUT() && (GetTickCount64() - fadeStart) < 800) {
            Wait(0);
        }

        Ped ped = natives::PLAYER_PED_ID();
        natives::FREEZE_ENTITY_POSITION(ped, TRUE);
        natives::CLEAR_FOCUS();
        natives::SET_FOCUS_ENTITY(ped);
        natives::REQUEST_COLLISION_AT_COORD(def->exteriorPos.x, def->exteriorPos.y, def->exteriorPos.z);
        natives::SET_ENTITY_COORDS(ped, def->exteriorPos.x, def->exteriorPos.y, def->exteriorPos.z,
                                   FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, def->exteriorHeading);

        uint64_t colStart = GetTickCount64();
        while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (GetTickCount64() - colStart) < 1500) {
            natives::REQUEST_COLLISION_AT_COORD(def->exteriorPos.x, def->exteriorPos.y, def->exteriorPos.z);
            Wait(20);
        }

        runners.ClearInterior();
        ClearGarageDisplayCars();
        if (pinnedInteriorId != 0) {
            natives::UNPIN_INTERIOR(pinnedInteriorId);
            pinnedInteriorId = 0;
        }
        if (!def->primaryIpl.empty() &&
            def->primaryIpl != "tr_tuner_meetup" &&
            def->primaryIpl != "m24_2_garment_factory" &&
            natives::IS_IPL_ACTIVE(def->primaryIpl.c_str())) {
            natives::REMOVE_IPL(def->primaryIpl.c_str());
        }

        natives::FREEZE_ENTITY_POSITION(ped, FALSE);
        RestoreStreamingFocus();
        currentInteriorPropId.clear();
        lastDoorTransitionMs = natives::GET_GAME_TIMER();

        BackendClient::Instance().Emit("INTERIOR", ScriptLoader::RockstarScriptForProperty(targetId),
                                       "EXIT_INTERIOR", "OK", def->name);
        BackendClient::Instance().State("INTERIOR", "Exterior");

        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::DO_SCREEN_FADE_IN(400);
        return true;
    }

    void SetGpsRouteToProperty(const PropertyDef& def) {
        SetGpsToCoord(def.exteriorPos, def.name, "walk into the blue door corona to enter");
    }

    void SetGpsToCoord(const Vector3& pos, const std::string& label, const std::string& hint = "enter the golden corona to start") {
        if (natives::DOES_BLIP_EXIST(gpsBlip)) {
            natives::REMOVE_BLIP(&gpsBlip);
            gpsBlip = 0;
        }
        gpsBlip = natives::ADD_BLIP_FOR_COORD(pos.x, pos.y, pos.z);
        natives::SET_BLIP_SPRITE(gpsBlip, 1);
        natives::SET_BLIP_COLOUR(gpsBlip, 5);
        natives::SET_BLIP_ROUTE(gpsBlip, TRUE);
        natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(label.c_str());
        natives::END_TEXT_COMMAND_SET_BLIP_NAME(gpsBlip);
        natives::Notify("~b~GPS Set:~s~ " + label + " (" + hint + ").");
    }

    void ApplyAppearance(Ped ped, const Appearance& a) {
        natives::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        natives::SET_PED_HEAD_BLEND_DATA(
            ped,
            a.shapeFirst, a.shapeSecond, 0,
            a.skinFirst, a.skinSecond, 0,
            a.shapeMix, a.skinMix, 0.0f,
            FALSE
        );
        natives::SET_PED_COMPONENT_VARIATION(ped, 2, a.hairDrawable, 0, 0);
        natives::SET_PED_HAIR_COLOR(ped, a.hairColor, a.hairHighlight);
        natives::SET_PED_EYE_COLOR(ped, a.eyeColor);

        for (int i = 0; i < 12; ++i) {
            if (i == 0 || i == 2) continue;
            natives::SET_PED_COMPONENT_VARIATION(ped, i, a.compDrawable[i], a.compTexture[i], 0);
        }
    }

    void GiveStarterLoadout(Ped ped) {
        natives::GIVE_WEAPON_TO_PED(ped, Joaat("WEAPON_PISTOL"), 250, FALSE, FALSE);
        natives::GIVE_WEAPON_TO_PED(ped, Joaat("WEAPON_CARBINERIFLE"), 600, FALSE, FALSE);
        natives::GIVE_WEAPON_TO_PED(ped, Joaat("WEAPON_PUMPSHOTGUN"), 120, FALSE, FALSE);
        natives::GIVE_WEAPON_TO_PED(ped, Joaat("WEAPON_SMG"), 400, FALSE, FALSE);
        natives::SET_PED_ARMOUR(ped, 100);
    }

    bool SwitchToFreemodePed(const Appearance& a) {
        Hash model = a.female ? Joaat("mp_f_freemode_01") : Joaat("mp_m_freemode_01");
        if (!natives::LoadModel(model, 5000)) {
            Log("ERROR: Failed to load freemode model 0x%08X", model);
            return false;
        }
        natives::SET_PLAYER_MODEL(natives::PLAYER_ID(), model);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(model);
        Wait(50);

        Ped ped = natives::PLAYER_PED_ID();
        ApplyAppearance(ped, a);
        GiveStarterLoadout(ped);
        return true;
    }

    bool SnapshotCurrentPedToProfile(PlayerProfile& profile) {
        Ped ped = natives::PLAYER_PED_ID();
        Hash model = natives::GET_ENTITY_MODEL(ped);
        bool isMale = (model == Joaat("mp_m_freemode_01"));
        bool isFemale = (model == Joaat("mp_f_freemode_01"));
        if (!isMale && !isFemale) {
            natives::Notify("~y~Switch to an Online character model first.");
            return false;
        }

        profile.appearance.female = isFemale;
        natives::RawHeadBlendData raw{};
        if (natives::GET_PED_HEAD_BLEND_DATA(ped, &raw)) {
            profile.appearance.shapeFirst = raw.shapeFirst;
            profile.appearance.shapeSecond = raw.shapeSecond;
            profile.appearance.skinFirst = raw.skinFirst;
            profile.appearance.skinSecond = raw.skinSecond;
            profile.appearance.shapeMix = raw.shapeMix;
            profile.appearance.skinMix = raw.skinMix;
        }
        profile.appearance.hairDrawable = natives::GET_PED_DRAWABLE_VARIATION(ped, 2);
        for (int i = 0; i < 12; ++i) {
            profile.appearance.compDrawable[i] = natives::GET_PED_DRAWABLE_VARIATION(ped, i);
            profile.appearance.compTexture[i] = natives::GET_PED_TEXTURE_VARIATION(ped, i);
        }
        ProfileStore::Save(profile);
        natives::Notify("~g~Character appearance saved.");
        return true;
    }

    void RefreshPropertyBlips(const PlayerProfile& profile) {
        ClearPropertyBlips();
        for (const auto& def : PropertyCatalog()) {
            bool owned = profile.OwnsProperty(def.id);
            // Keep minimap crisp just like GTA Online: show blips for owned properties & public hubs
            // (unowned properties are browsed/bought on Eyefind Web Browser or at their exterior door corona).
            if (!owned && !def.isPublicHub) continue;

            Blip b = natives::ADD_BLIP_FOR_COORD(def.exteriorPos.x, def.exteriorPos.y, def.exteriorPos.z);
            int sprite = 40;
            if (def.isPhysicalGarage) sprite = 357;
            else if (def.id == "car_meet") sprite = 777;
            else if (def.businessType == "mc_cocaine") sprite = 501;
            else if (def.businessType == "mc_meth") sprite = 499;
            else if (def.businessType == "mc_weed") sprite = 496;
            else if (def.businessType == "mc_cash") sprite = 500;
            else if (def.businessType == "mc_forgery") sprite = 498;
            else if (def.businessType == "bunker") sprite = 557;
            else if (def.businessType == "nightclub") sprite = 614;
            else if (def.businessType == "office" || def.businessType == "garment") sprite = 475;
            else if (def.businessType == "agency") sprite = 826;
            else if (def.businessType == "hangar") sprite = 569;
            else if (def.businessType == "arcade") sprite = 740;
            else if (def.businessType == "salvage") sprite = 867;
            else if (def.businessType == "bail") sprite = 885;
            else if (def.businessType == "facility") sprite = 590;
            else if (def.businessType == "freakshop") sprite = 840;
            else if (def.id.find("casino") != std::string::npos) sprite = 679;

            bool needsSetup = false;
            if (owned && def.isBusiness) {
                for (const auto& bs : profile.businesses) {
                    if (bs.id == def.id && !bs.setupComplete) { needsSetup = true; break; }
                }
            }

            int color = def.isPublicHub ? 3 : (needsSetup ? 5 : 2);
            natives::SET_BLIP_SPRITE(b, sprite);
            natives::SET_BLIP_COLOUR(b, color);
            natives::SET_BLIP_AS_SHORT_RANGE(b, TRUE);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            std::string label = def.isPublicHub
                ? def.name
                : (needsSetup ? ("[SETUP] " + def.name) : def.name);
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(label.c_str());
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(b);
            propertyBlips.push_back(b);
        }
    }

    void ClearPropertyBlips() {
        for (Blip& b : propertyBlips) {
            if (natives::DOES_BLIP_EXIST(b)) natives::REMOVE_BLIP(&b);
        }
        propertyBlips.clear();
        if (natives::DOES_BLIP_EXIST(gpsBlip)) {
            natives::REMOVE_BLIP(&gpsBlip);
            gpsBlip = 0;
        }
    }

    void TeleportExterior(const Vector3& pos, float heading) {
        if (!currentInteriorPropId.empty()) {
            if (pinnedInteriorId != 0) {
                natives::UNPIN_INTERIOR(pinnedInteriorId);
                pinnedInteriorId = 0;
            }
            currentInteriorPropId.clear();
        }
        Ped ped = natives::PLAYER_PED_ID();
        Entity ent = natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) ? natives::GET_VEHICLE_PED_IS_IN(ped, FALSE) : ped;
        natives::REQUEST_COLLISION_AT_COORD(pos.x, pos.y, pos.z);
        natives::SET_ENTITY_COORDS(ent, pos.x, pos.y, pos.z, FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ent, heading);
    }

    void CleanupPrologueIfActive() {
        Log("Ensuring Prologue scripts & North Yankton IPLs are cleared...");
        natives::STOP_CUTSCENE_IMMEDIATELY();
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("prologue1");
        natives::SET_MISSION_FLAG(FALSE);
        natives::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);

        static const char* kPrologueIpls[] = {
            "prologue01", "prologue01c", "prologue01d", "prologue01e", "prologue01f",
            "prologue01g", "prologue01h", "prologue01i", "prologue01j", "prologue01k", "prologue01z",
            "prologue02", "prologue03", "prologue03b", "prologue03_grv_dug",
            "prologue04", "prologue04b", "prologue05", "prologue05b",
            "prologue06", "prologue06b", "prologue06_int",
            "prologuerd", "prologuerdb", "prologue_DistantLights", "prologue_LODLights",
            "prologue_occl", "prologue_m2_door", "DES_ProTree_start", "DES_ProTree_start_lod"
        };
        for (const char* ipl : kPrologueIpls) {
            if (natives::IS_IPL_ACTIVE(ipl)) {
                natives::REMOVE_IPL(ipl);
            }
        }
        natives::SET_WEATHER_TYPE_NOW_PERSIST("EXTRASUNNY");
        natives::SET_CLOCK_TIME(12, 0, 0);
    }

    bool prologueAutoSkipped = false;

    void AutoSkipPrologueIfRunning() {
        if (prologueAutoSkipped || active) return;
        if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("prologue1")) > 0 ||
            natives::IS_IPL_ACTIVE("prologue01")) {
            prologueAutoSkipped = true;
            Log("Auto-skipping Story Mode Prologue...");
            CleanupPrologueIfActive();
            Ped ped = natives::PLAYER_PED_ID();
            if (natives::DOES_ENTITY_EXIST(ped)) {
                Vector3 p = natives::GET_ENTITY_COORDS(ped, TRUE);
                // If ped is in North Yankton (x > 2500 && y < -3000), move to Los Santos
                if (p.x > 2500.0f && p.y < -3000.0f) {
                    natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
                    natives::REQUEST_COLLISION_AT_COORD(-773.48f, 310.63f, 85.70f);
                    natives::SET_ENTITY_COORDS(ped, -773.48f, 310.63f, 85.70f, FALSE, FALSE, FALSE, TRUE);
                    natives::SET_ENTITY_HEADING(ped, 180.0f);
                }
                natives::FREEZE_ENTITY_POSITION(ped, FALSE);
            }
            natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), TRUE, 0);
            natives::DISPLAY_HUD(TRUE);
            natives::DISPLAY_RADAR(TRUE);
            if (natives::IS_SCREEN_FADED_OUT()) {
                natives::DO_SCREEN_FADE_IN(500);
            }
            natives::Notify("~b~Prologue Skipped~s~\nPress ~y~F7~s~ to enter ~b~Los Santos Offline~s~.");
        }
    }

    void EnterPseudoOnline(SessionHost& host) {
        if (active) return;

        // Require authoritative lso_backend handshake before launching session (when require_backend=1)
        bool connected = host.ConnectToBackend();
        if (!connected && OfflineSettings::Instance().requireBackend) {
            natives::PLAY_SOUND_FRONTEND(-1, "ERROR", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~r~Backend Server Required!~s~\nStart ~y~lso_backend~s~ before entering Los Santos Offline.");
            Log("Blocked entering Los Santos Offline: lso_backend is not running (require_backend=1).");
            return;
        }

        ScopedBlockingWork blockingGuard;
        Log("Entering Los Santos Offline (Authoritative Backend=%d)...", connected ? 1 : 0);

        CleanupPrologueIfActive();
        if (natives::IS_SCREEN_FADED_OUT()) {
            natives::DO_SCREEN_FADE_IN(500);
        }

        Ped origPed = natives::PLAYER_PED_ID();
        natives::CLEAR_PED_TASKS_IMMEDIATELY(origPed);
        natives::FREEZE_ENTITY_POSITION(origPed, FALSE);
        savedStoryModel = natives::GET_ENTITY_MODEL(origPed);
        savedStoryPos = natives::GET_ENTITY_COORDS(origPed, TRUE);
        savedStoryHeading = natives::GET_ENTITY_HEADING(origPed);

        natives::PLAY_SOUND_FRONTEND(-1, "Hit_In", "PLAYER_SWITCH_CUSTOM_SOUNDSET", TRUE);
        natives::SWITCH_OUT_PLAYER(origPed, 0, 1);

        DWORD start = natives::GET_GAME_TIMER();
        while (natives::GET_PLAYER_SWITCH_STATE() != 5 && (natives::GET_GAME_TIMER() - start) < 4500) {
            Wait(0);
        }

        LoadOnlineWorldIPLs();
        SwitchToFreemodePed(host.profile.appearance);

        const PropertyDef* spawnProp = FindPropertyDef(host.profile.spawnPropertyId);
        if (!spawnProp) spawnProp = FindPropertyDef("apt_del_perro");
        if (spawnProp) {
            Ped newPed = natives::PLAYER_PED_ID();
            natives::REQUEST_COLLISION_AT_COORD(spawnProp->exteriorPos.x, spawnProp->exteriorPos.y, spawnProp->exteriorPos.z);
            natives::SET_ENTITY_COORDS(newPed, spawnProp->exteriorPos.x, spawnProp->exteriorPos.y,
                                       spawnProp->exteriorPos.z, FALSE, FALSE, FALSE, TRUE);
            natives::SET_ENTITY_HEADING(newPed, spawnProp->exteriorHeading);
            natives::FREEZE_ENTITY_POSITION(newPed, FALSE);
        }

        natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
        natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);

        natives::SWITCH_IN_PLAYER(natives::PLAYER_PED_ID());
        start = natives::GET_GAME_TIMER();
        while (natives::IS_PLAYER_SWITCH_IN_PROGRESS() && (natives::GET_GAME_TIMER() - start) < 5500) {
            Wait(0);
        }

        natives::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);
        natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), TRUE, 0);
        natives::FREEZE_ENTITY_POSITION(natives::PLAYER_PED_ID(), FALSE);
        RestoreStreamingFocus();

        // Take over death respawn cleanly so mp_m_freemode_01 never triggers Story Mode's infinite hospital loop!
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("vehicle_gen_controller");
        natives::DISABLE_AUTOMATIC_RESPAWN(TRUE);
        natives::IGNORE_NEXT_RESTART(TRUE);
        natives::SET_FADE_OUT_AFTER_DEATH(FALSE);
        natives::SET_FADE_IN_AFTER_DEATH_ARREST(FALSE);

        currentInteriorPropId.clear();
        active = true;
        RefreshPropertyBlips(host.profile);
        ScriptLoader::OnEnterOffline(host.profile);
    }

    void ExitPseudoOnline() {
        if (!active) return;
        ScopedBlockingWork blockingGuard;
        Log("Returning to Story Mode...");

        natives::DISABLE_AUTOMATIC_RESPAWN(FALSE);
        natives::IGNORE_NEXT_RESTART(FALSE);
        natives::SET_FADE_OUT_AFTER_DEATH(TRUE);
        natives::SET_FADE_IN_AFTER_DEATH_ARREST(TRUE);

        runners.ClearInterior();
        runners.ClearExteriorNightclub();
        ClearGarageDisplayCars();
        if (pinnedInteriorId != 0) {
            natives::UNPIN_INTERIOR(pinnedInteriorId);
            pinnedInteriorId = 0;
        }
        currentInteriorPropId.clear();

        Ped curPed = natives::PLAYER_PED_ID();
        natives::SWITCH_OUT_PLAYER(curPed, 0, 1);
        DWORD start = natives::GET_GAME_TIMER();
        while (natives::GET_PLAYER_SWITCH_STATE() != 5 && (natives::GET_GAME_TIMER() - start) < 4000) {
            Wait(0);
        }

        ClearPropertyBlips();
        if (natives::DOES_BLIP_EXIST(personalVehicleBlip)) {
            natives::REMOVE_BLIP(&personalVehicleBlip);
            personalVehicleBlip = 0;
        }

        if (savedStoryModel != 0 && natives::LoadModel(savedStoryModel, 4000)) {
            natives::SET_PLAYER_MODEL(natives::PLAYER_ID(), savedStoryModel);
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(savedStoryModel);
            Wait(50);
        }

        // Restore Story Mode map state so Story Mode autosaves NEVER serialize MP map flags
        natives::ENABLE_MP_DLC_MAPS(FALSE);
        natives::ON_ENTER_SP();
        mpMapLoaded = false;

        Ped restored = natives::PLAYER_PED_ID();
        natives::SET_ENTITY_COORDS(restored, savedStoryPos.x, savedStoryPos.y, savedStoryPos.z, FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(restored, savedStoryHeading);

        natives::SWITCH_IN_PLAYER(restored);
        start = natives::GET_GAME_TIMER();
        while (natives::IS_PLAYER_SWITCH_IN_PROGRESS() && (natives::GET_GAME_TIMER() - start) < 5000) {
            Wait(0);
        }

        active = false;
        ScriptLoader::OnExitOffline();
        natives::Notify("~y~Returned to Story Mode.");
    }

    bool SaveCurrentVehicleToGarage(SessionHost& host, bool isPurchased = false) {
        Ped ped = natives::PLAYER_PED_ID();
        if (!natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE)) {
            natives::Notify("~y~Get inside a vehicle first to save it to your garage.");
            return false;
        }
        Vehicle veh = natives::GET_VEHICLE_PED_IS_IN(ped, FALSE);
        Hash model = natives::GET_ENTITY_MODEL(veh);
        const char* rawName = natives::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(model);

        GarageVehicle gv;
        gv.modelHash = model;
        gv.label = (rawName && rawName[0]) ? std::string(rawName) : ("Vehicle 0x" + std::to_string(model));
        const char* plate = natives::GET_VEHICLE_NUMBER_PLATE_TEXT(veh);
        gv.plate = (plate && plate[0]) ? std::string(plate) : "46EEK572";
        natives::GET_VEHICLE_COLOURS(veh, &gv.primaryColor, &gv.secondaryColor);
        gv.engineMod = natives::GET_VEHICLE_MOD(veh, 11);
        gv.brakesMod = natives::GET_VEHICLE_MOD(veh, 12);
        gv.transMod  = natives::GET_VEHICLE_MOD(veh, 13);
        gv.armorMod  = natives::GET_VEHICLE_MOD(veh, 16);
        gv.turbo     = (natives::IS_TOGGLE_MOD_ON(veh, 18) != FALSE);
        gv.insured   = isPurchased;

        host.profile.garage.push_back(gv);
        activePersonalGarageIdx = static_cast<int>(host.profile.garage.size()) - 1;
        host.dirty = true;
        host.SaveNow();
        natives::Notify(std::string("~g~Saved to Personal Garage:~s~ ") + gv.label + " [" + gv.plate + "]" +
                        (gv.insured ? " ~g~(INSURED)" : "\n~y~UNINSURED:~s~ Insure at LS Customs or Garage Menu!"));
        return true;
    }

    bool DeliverGarageVehicle(const GarageVehicle& gv, bool warpInside = false, int garageIdx = -1) {
        ScopedBlockingWork blockingGuard;
        if (personalVehicleDestroyed) {
            natives::Notify("~y~Mechanic:~s~ Your personal vehicle was destroyed! Call ~b~Mors Mutual Insurance~s~ first.");
            return false;
        }
        if (!currentInteriorPropId.empty()) {
            natives::Notify("~y~Mechanic:~s~ Step outside onto the street first!");
            return false;
        }

        Hash model = gv.modelHash;
        bool fallbackUsed = false;
        if (!natives::IS_MODEL_IN_CDIMAGE(model) || !natives::IS_MODEL_A_VEHICLE(model)) {
            model = Joaat("elegy2");
            fallbackUsed = true;
        }
        if (!natives::LoadModel(model, 5000)) {
            natives::Notify("~r~Mechanic couldn't deliver vehicle (model failed to load).");
            return false;
        }

        if (activePersonalVehicle != 0 && natives::DOES_ENTITY_EXIST(activePersonalVehicle)) {
            natives::SET_ENTITY_AS_MISSION_ENTITY(activePersonalVehicle, TRUE, TRUE);
            natives::DELETE_VEHICLE(&activePersonalVehicle);
            activePersonalVehicle = 0;
        }
        if (natives::DOES_BLIP_EXIST(personalVehicleBlip)) {
            natives::REMOVE_BLIP(&personalVehicleBlip);
            personalVehicleBlip = 0;
        }

        Ped ped = natives::PLAYER_PED_ID();
        Vector3 spawn = natives::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, 0.0f, 6.0f, 0.5f);
        float heading = natives::GET_ENTITY_HEADING(ped);

        natives::CLEAR_AREA_OF_VEHICLES(spawn.x, spawn.y, spawn.z, 4.0f, FALSE, FALSE, FALSE, FALSE, FALSE);
        Vehicle v = natives::CREATE_VEHICLE(model, spawn.x, spawn.y, spawn.z, heading, FALSE, FALSE);
        natives::SET_MODEL_AS_NO_LONGER_NEEDED(model);

        if (!natives::DOES_ENTITY_EXIST(v)) return false;

        natives::SET_ENTITY_AS_MISSION_ENTITY(v, TRUE, TRUE);
        natives::SET_VEHICLE_ON_GROUND_PROPERLY(v);
        natives::SET_VEHICLE_COLOURS(v, gv.primaryColor, gv.secondaryColor);
        natives::SET_VEHICLE_NUMBER_PLATE_TEXT(v, gv.plate.c_str());
        natives::SET_VEHICLE_MOD_KIT(v, 0);
        if (gv.engineMod >= 0) natives::SET_VEHICLE_MOD(v, 11, gv.engineMod, FALSE);
        if (gv.brakesMod >= 0) natives::SET_VEHICLE_MOD(v, 12, gv.brakesMod, FALSE);
        if (gv.transMod  >= 0) natives::SET_VEHICLE_MOD(v, 13, gv.transMod, FALSE);
        if (gv.armorMod  >= 0) natives::SET_VEHICLE_MOD(v, 16, gv.armorMod, FALSE);
        natives::TOGGLE_VEHICLE_MOD(v, 18, gv.turbo ? TRUE : FALSE);
        natives::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);

        activePersonalVehicle = v;
        activePersonalGarageIdx = garageIdx;
        personalVehicleBlip = natives::ADD_BLIP_FOR_COORD(spawn.x, spawn.y, spawn.z);
        natives::SET_BLIP_SPRITE(personalVehicleBlip, 225);
        natives::SET_BLIP_COLOUR(personalVehicleBlip, 3);

        if (warpInside) {
            natives::SET_PED_INTO_VEHICLE(ped, v, -1);
        }

        if (fallbackUsed) {
            natives::Notify("~y~Mechanic:~s~ Couldn't pull that ride out—brought an Elegy RH8 instead.");
        } else {
            natives::Notify("~g~Mechanic:~s~ Delivered ~b~" + gv.label + "~s~ nearby!");
        }
        return true;
    }

    // Clean GTA Online-style hospital respawn for mp_m_freemode_01 (eliminates Story Mode respawn loop!)
    void HandleCustomDeathRespawn(SessionHost& host) {
        ScopedBlockingWork blockingGuard;
        Log("Player died in Pseudo-Online; executing clean hospital respawn...");
        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
        natives::DISABLE_AUTOMATIC_RESPAWN(TRUE);
        natives::IGNORE_NEXT_RESTART(TRUE);
        natives::SET_FADE_OUT_AFTER_DEATH(FALSE);
        natives::SET_FADE_IN_AFTER_DEATH_ARREST(FALSE);
        natives::PLAY_SOUND_FRONTEND(-1, "Bed", "WastedSounds", TRUE);

        // Brief Wasted beat while suppressing respawn_controller EVERY frame (never sleep blindly!)
        DWORD wastedStart = natives::GET_GAME_TIMER();
        while ((natives::GET_GAME_TIMER() - wastedStart) < 1100) {
            natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
            natives::DISABLE_AUTOMATIC_RESPAWN(TRUE);
            natives::IGNORE_NEXT_RESTART(TRUE);
            natives::SET_FADE_OUT_AFTER_DEATH(FALSE);
            if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
            Wait(0);
        }

        natives::DO_SCREEN_FADE_OUT(550);
        DWORD fadeStart = natives::GET_GAME_TIMER();
        while (!natives::IS_SCREEN_FADED_OUT() && (natives::GET_GAME_TIMER() - fadeStart) < 1200) {
            natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
            natives::IGNORE_NEXT_RESTART(TRUE);
            Wait(0);
        }

        // Clean up any active interior pin
        runners.ClearInterior();
        ClearGarageDisplayCars();
        if (pinnedInteriorId != 0) {
            natives::UNPIN_INTERIOR(pinnedInteriorId);
            pinnedInteriorId = 0;
        }
        currentInteriorPropId.clear();

        // Pick closest Los Santos hospital
        static const struct { const char* name; Vector3 pos; float h; } kHospitals[] = {
            {"Pillbox Hill Medical Center", Vector3(297.5f, -584.5f, 43.3f), 70.0f},
            {"Central Los Santos Medical",  Vector3(340.5f, -1396.5f, 32.5f), 50.0f},
            {"Mount Zonah Medical Center",  Vector3(-449.6f, -340.8f, 34.5f), 80.0f},
            {"Sandy Shores Medical Center", Vector3(1839.6f, 3672.9f, 34.3f), 210.0f},
            {"Paleto Bay Medical Center",   Vector3(-247.8f, 6331.2f, 32.4f), 225.0f},
        };
        Vector3 deathPos = natives::GET_ENTITY_COORDS(natives::PLAYER_PED_ID(), FALSE);
        int best = 0;
        float bestDist = 1e9f;
        for (int i = 0; i < 5; ++i) {
            float d = natives::Distance3D(deathPos, kHospitals[i].pos);
            if (d < bestDist) { bestDist = d; best = i; }
        }

        // Authentic $500 hospital fee (configurable via enable_hospital_fee in settings.ini)
        bool chargedFee = false;
        if (OfflineSettings::Instance().enableHospitalFee && host.TotalFunds() >= 500) {
            host.SpendFunds(500);
            chargedFee = true;
        }

        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::STOP_ALL_SCREEN_EFFECTS();
        natives::SET_TIME_SCALE(1.0f);
        natives::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);

        const auto& hosp = kHospitals[best];
        natives::REQUEST_COLLISION_AT_COORD(hosp.pos.x, hosp.pos.y, hosp.pos.z);
        natives::NETWORK_RESURRECT_LOCAL_PLAYER(hosp.pos.x, hosp.pos.y, hosp.pos.z, hosp.h, TRUE, FALSE, FALSE, 0, 0);
        natives::FORCE_GAME_STATE_PLAYING();
        Wait(50);

        Ped ped = natives::PLAYER_PED_ID();
        natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
        natives::SET_ENTITY_HEALTH(ped, natives::GET_PED_MAX_HEALTH(ped));
        natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
        natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
        natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), TRUE, 0);
        natives::FREEZE_ENTITY_POSITION(ped, FALSE);
        natives::DISPLAY_HUD(TRUE);
        natives::DISPLAY_RADAR(TRUE);
        natives::UNLOCK_MINIMAP_POSITION();
        natives::UNLOCK_MINIMAP_ANGLE();
        RestoreStreamingFocus();

        DWORD colStart = natives::GET_GAME_TIMER();
        while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (natives::GET_GAME_TIMER() - colStart) < 2000) {
            natives::REQUEST_COLLISION_AT_COORD(hosp.pos.x, hosp.pos.y, hosp.pos.z);
            Wait(0);
        }

        // Keep Freemode look & gear intact
        ApplyAppearance(ped, host.profile.appearance);
        GiveStarterLoadout(ped);

        natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::DO_SCREEN_FADE_IN(750);
        postRespawnGuardUntilMs = natives::GET_GAME_TIMER() + 4500;
        natives::Notify("~r~WASTED~s~ · Discharged from " + std::string(hosp.name) +
                        (chargedFee ? " (~r~-$500~s~)" : ""));
    }

    // 4th-Slot Character Switch Wheel Integration (Alt / D-Pad Down)
    // Returns +1 to enter Los Santos Offline, -1 to return to Story Mode, 0 otherwise
    int TickCharacterWheel(const SessionHost& host, bool menuOpen) const {
        if (menuOpen || natives::IS_PAUSE_MENU_ACTIVE() || natives::IS_PLAYER_SWITCH_IN_PROGRESS()) {
            wheelHoldStartMs = 0;
            return 0;
        }
        bool wheelHeld = (natives::IS_CONTROL_PRESSED(0, 19) != FALSE) ||
                         (natives::IS_DISABLED_CONTROL_PRESSED(0, 19) != FALSE);
        if (!wheelHeld) {
            wheelHoldStartMs = 0;
            return 0;
        }
        DWORD now = natives::GET_GAME_TIMER();
        if (wheelHoldStartMs == 0) wheelHoldStartMs = now;
        // Never allow native GTA Online multiplayer slot (169) to fire ROS
        natives::DISABLE_CONTROL_ACTION(0, 169, TRUE);
        // Require holding Alt / D-Pad Down (>= 220ms) so a quick tap never sends you online
        if ((now - wheelHoldStartMs) < 220) return 0;

        // Render clean 4th-slot badge at bottom-center of the Character Switch Wheel
        natives::DRAW_RECT(0.50f, 0.875f, 0.30f, 0.056f, 12, 16, 24, 220);
        natives::DRAW_RECT(0.50f, 0.847f, 0.30f, 0.004f, active ? 245 : 65, active ? 180 : 185, active ? 55 : 255, 240);

        natives::SET_TEXT_FONT(4);
        natives::SET_TEXT_SCALE(0.32f, 0.32f);
        natives::SET_TEXT_COLOUR(240, 245, 255, 255);
        natives::SET_TEXT_CENTRE(TRUE);
        natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        std::string line = active
            ? "[1/2/3 or UP] Return to Story Mode (Michael/Trevor/Franklin)"
            : ("[4 or DOWN] " + host.profile.displayName + " (Rank " + std::to_string(host.profile.rank) + ") · Los Santos Offline");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(line.c_str());
        natives::END_TEXT_COMMAND_DISPLAY_TEXT(0.50f, 0.861f);

        if (!active) {
            if ((GetAsyncKeyState('4') & 0x0001) != 0 ||
                natives::IS_CONTROL_JUST_PRESSED(2, 187) != FALSE ||
                natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 187) != FALSE) {
                wheelHoldStartMs = 0;
                return 1;
            }
        } else {
            if ((GetAsyncKeyState('1') & 0x0001) != 0 ||
                (GetAsyncKeyState('2') & 0x0001) != 0 ||
                (GetAsyncKeyState('3') & 0x0001) != 0 ||
                natives::IS_CONTROL_JUST_PRESSED(2, 188) != FALSE ||
                natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 188) != FALSE) {
                wheelHoldStartMs = 0;
                return -1;
            }
        }
        return 0;
    }

    // Per-frame maintenance + physical blue Enter/Exit door coronas!
    void Tick(SessionHost& host, bool menuOpen) {
        if (!active) return;

        // Keep Story Mode respawn_controller & vehicle_gen_controller (Franklin/Michael/Trevor personal cars) suppressed
        if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("respawn_controller")) > 0) {
            natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("respawn_controller");
        }
        if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("vehicle_gen_controller")) > 0) {
            natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("vehicle_gen_controller");
        }
        natives::DISABLE_AUTOMATIC_RESPAWN(TRUE);
        natives::IGNORE_NEXT_RESTART(TRUE);
        natives::SET_FADE_OUT_AFTER_DEATH(FALSE);
        natives::SET_FADE_IN_AFTER_DEATH_ARREST(FALSE);

        if (postRespawnGuardUntilMs != 0) {
            if (natives::GET_GAME_TIMER() < postRespawnGuardUntilMs) {
                if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
                if (natives::IS_SCREEN_FADED_OUT()) natives::DO_SCREEN_FADE_IN(300);
                natives::FORCE_GAME_STATE_PLAYING();
                natives::DISPLAY_HUD(TRUE);
                natives::DISPLAY_RADAR(TRUE);
            } else {
                postRespawnGuardUntilMs = 0;
            }
        }

        if (natives::IS_ENTITY_DEAD(natives::PLAYER_PED_ID())) {
            HandleCustomDeathRespawn(host);
            return;
        }

        // Allow Alt / D-Pad Down Character Switch Wheel to switch back to Story Mode cleanly
        if (natives::IS_CONTROL_PRESSED(0, 19) || natives::IS_DISABLED_CONTROL_PRESSED(0, 19)) {
            natives::DISABLE_CONTROL_ACTION(0, 19, FALSE);
        }

        // If user disabled cops in settings.ini / Preferences, continuously clear any wanted stars!
        if (!OfflineSettings::Instance().enableCops && natives::GET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID()) > 0) {
            natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
            natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
        }

        // Track active Personal Vehicle position & Mors Mutual / Uninsured destruction state
        if (activePersonalVehicle != 0 && natives::DOES_ENTITY_EXIST(activePersonalVehicle)) {
            if (natives::IS_ENTITY_DEAD(activePersonalVehicle) || natives::IS_ENTITY_IN_WATER(activePersonalVehicle)) {
                if (natives::DOES_BLIP_EXIST(personalVehicleBlip)) {
                    natives::REMOVE_BLIP(&personalVehicleBlip);
                    personalVehicleBlip = 0;
                }
                activePersonalVehicle = 0;
                if (activePersonalGarageIdx >= 0 &&
                    activePersonalGarageIdx < static_cast<int>(host.profile.garage.size()) &&
                    !host.profile.garage[activePersonalGarageIdx].insured) {
                    std::string lostName = host.profile.garage[activePersonalGarageIdx].label;
                    host.profile.garage.erase(host.profile.garage.begin() + activePersonalGarageIdx);
                    activePersonalGarageIdx = -1;
                    host.dirty = true;
                    host.SaveNow();
                    natives::Notify("~r~Vehicle Lost Forever!~s~\nYour uninsured ~y~" + lostName + "~s~ was destroyed without Mors Mutual coverage.");
                } else if (!personalVehicleDestroyed) {
                    personalVehicleDestroyed = true;
                    natives::Notify("~r~Your Personal Vehicle has been destroyed!~s~\nCall ~b~Mors Mutual Insurance~s~ from Contacts to claim a replacement.");
                }
            } else if (natives::DOES_BLIP_EXIST(personalVehicleBlip)) {
                Vector3 vp = natives::GET_ENTITY_COORDS(activePersonalVehicle, TRUE);
                natives::SET_BLIP_COORDS(personalVehicleBlip, vp.x, vp.y, vp.z);
            }
        }

        // Tick offline Interior/Exterior Runners (Casino Podium & Lucky Wheel, Nightclub velvet-rope exterior, etc.)
        runners.Tick(host, currentInteriorPropId, active);

        // Physical property Enter/Exit door coronas + Business Management Laptop inside interiors
        Ped ped = natives::PLAYER_PED_ID();
        Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);
        DWORD now = natives::GET_GAME_TIMER();
        bool doorReady = (now - lastDoorTransitionMs) > 1800 && !menuOpen && !natives::IS_PAUSE_MENU_ACTIVE();

        if (!currentInteriorPropId.empty()) {
            // Inside an interior -> draw Exit door corona + Business Terminal corona if it's a business!
            if (const PropertyDef* def = FindPropertyDef(currentInteriorPropId)) {
                Vector3 ex = def->interiorExitPos;
                float exDx = pPos.x - ex.x;
                float exDy = pPos.y - ex.y;
                float exDist2D = std::sqrt(exDx * exDx + exDy * exDy);
                float exDz = std::fabs(pPos.z - ex.z);
                if (exDist2D < 30.0f && exDz < 6.0f) {
                    natives::DRAW_MARKER(1, ex.x, ex.y, ex.z - 1.0f,
                                         0, 0, 0, 0, 0, 0, 1.65f, 1.65f, 0.95f,
                                         45, 165, 255, 185, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                }
                if (exDist2D < 2.6f && exDz < 3.0f && doorReady) {
                    natives::ShowHelp("Press ~INPUT_CONTEXT~ to exit ~b~" + def->name + "~s~ to street.");
                    if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                        ExitPropertyInterior();
                        return;
                    }
                }

                // Walkable 10-Car Garage: getting into any parked car and pressing Accelerate drives straight out!
                if (def->isPhysicalGarage && natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) && doorReady) {
                    Vehicle v = natives::GET_VEHICLE_PED_IS_IN(ped, FALSE);
                    for (const auto& kv : garageDisplayCars) {
                        if (kv.first == v && kv.second < host.profile.garage.size()) {
                            if (natives::IS_CONTROL_PRESSED(0, 71)) { // Accelerate (W / RT)
                                GarageVehicle chosen = host.profile.garage[kv.second];
                                ExitPropertyInterior();
                                DeliverGarageVehicle(chosen, true, static_cast<int>(kv.second));
                                return;
                            }
                            break;
                        }
                    }
                }

                // Business Management Terminal (synced per-MLO laptop/desk coords from lso_backend)
                if (def->isBusiness) {
                    auto* biz = host.profile.FindBusiness(def->id);
                    bool needsSetup = (biz && biz->owned && !biz->setupComplete);
                    Vector3 desk = (def->terminalPos.x != 0.0f || def->terminalPos.y != 0.0f)
                                       ? def->terminalPos
                                       : Vector3(def->interiorSpawnPos.x, def->interiorSpawnPos.y + 3.2f, def->interiorSpawnPos.z);
                    float dDesk = natives::Distance3D(pPos, desk);
                    if (dDesk < 25.0f) {
                        natives::DRAW_MARKER(1, desk.x, desk.y, desk.z - 1.0f,
                                             0, 0, 0, 0, 0, 0, 1.15f, 1.15f, 0.75f,
                                             245, 195, 45, 175, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                    }
                    if (dDesk < 1.8f && doorReady) {
                        std::string reqRole;
                        bool roleOk = !OfflineSettings::Instance().enableBossRoleChecks ||
                                      host.profile.CanOperateBusinessType(def->businessType, reqRole);
                        if (!roleOk) {
                            natives::ShowHelp("Register as ~b~" + reqRole + "~s~ (F6 / Hold View) to access ~y~" + def->name + " Terminal~s~.");
                        } else if (needsSetup) {
                            natives::ShowHelp("Press ~INPUT_CONTEXT~ to launch ~y~" + def->name + " Setup Mission~s~.");
                            if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                                startBusinessSetupPropId = def->id;
                            }
                        } else {
                            natives::ShowHelp("Press ~INPUT_CONTEXT~ to access ~y~" + def->name + " Terminal~s~.");
                            if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                                openBusinessDeskRequested = true;
                            }
                        }
                    }
                }
            }
        } else {
            // Outdoors -> draw Enter door coronas for nearby properties (ground-snapped + 2D distance so EVERY door works!)
            bool inVeh = (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) != FALSE);
            float triggerDist = inVeh ? 7.5f : 4.5f;
            for (const auto& def : PropertyCatalog()) {
                if (!def.hasInterior) continue;
                float dx = pPos.x - def.exteriorPos.x;
                float dy = pPos.y - def.exteriorPos.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - def.exteriorPos.z);

                if (dist2D < 60.0f && dz < 18.0f) {
                    float drawZ = def.exteriorPos.z;
                    float gz = 0.0f;
                    if (natives::GET_GROUND_Z_FOR_3D_COORD(def.exteriorPos.x, def.exteriorPos.y, def.exteriorPos.z + 3.5f, &gz, FALSE)) {
                        drawZ = gz;
                    }
                    bool accessible = def.isPublicHub || host.profile.OwnsProperty(def.id);
                    int r = accessible ? 45 : 240;
                    int g = accessible ? 165 : 200;
                    int b = accessible ? 255 : 50;
                    float markerSize = def.isPhysicalGarage ? 3.2f : 2.1f;
                    // Ground ring corona + floating downward chevron so every property door is unmistakable
                    natives::DRAW_MARKER(1, def.exteriorPos.x, def.exteriorPos.y, drawZ - 0.15f,
                                         0, 0, 0, 0, 0, 0, markerSize, markerSize, 1.15f,
                                         r, g, b, 195, FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                    natives::DRAW_MARKER(2, def.exteriorPos.x, def.exteriorPos.y, drawZ + 1.55f,
                                         0, 0, 0, 180.0f, 0, 0, 0.55f, 0.55f, 0.55f,
                                         r, g, b, 215, TRUE, TRUE, 2, FALSE, nullptr, nullptr, FALSE);

                    float doorTrigger = def.isPhysicalGarage ? (inVeh ? 9.5f : 6.0f) : triggerDist;
                    if (dist2D < doorTrigger && std::fabs(pPos.z - drawZ) < 6.5f && doorReady) {
                        if (def.isPublicHub || host.profile.OwnsProperty(def.id)) {
                            auto* biz = host.profile.FindBusiness(def.id);
                            bool setupDone = (!def.isBusiness || (biz && biz->setupComplete));
                            if (def.isPhysicalGarage && inVeh) {
                                natives::ShowHelp("Press ~INPUT_CONTEXT~ to drive into ~b~" + def.name + "~s~ (stores vehicle).");
                            } else {
                                natives::ShowHelp("Press ~INPUT_CONTEXT~ to enter ~b~" + def.name + "~s~.");
                            }
                            if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                                if (natives::DOES_BLIP_EXIST(gpsBlip)) {
                                    natives::REMOVE_BLIP(&gpsBlip);
                                    gpsBlip = 0;
                                }
                                if (def.isPhysicalGarage && inVeh) {
                                    SaveCurrentVehicleToGarage(host, false);
                                }
                                EnterPropertyInterior(def, setupDone, &host.profile);
                                break;
                            }
                        } else {
                            natives::ShowHelp("Press ~INPUT_CONTEXT~ to buy ~g~" + def.name + "~s~ ($" +
                                              std::to_string(def.price) + ").");
                            if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                                if (host.BuyProperty(def.id)) {
                                    RefreshPropertyBlips(host.profile);
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
};

} // namespace lso
