#pragma once

#include "contracts.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <string>

namespace lso {

// Authentic GTA Online Phone Contacts & Services (legitimate GTAO pricing & interactions!)
class ContactServices {
public:
    static void PlayRingAndAnswer() {
        // Real character voice & Remote_Answered are handled by NativeIFruitPhone + PhoneDialogueEngine
    }

    static void CallLesterRemoveWanted(SessionHost& host) {
        int stars = natives::GET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID());
        if (stars <= 0) {
            natives::Notify("~b~Lester:~s~ You don't have heat on you right now. Call me when you need me.");
            return;
        }
        int64_t fee = stars * 200; // Authentic GTA Online Lester pricing ($200/star)
        if (!host.SpendFunds(fee)) {
            natives::Notify("~b~Lester:~s~ I need $" + std::to_string(fee) + " to scrub the LSPD dispatch.");
            return;
        }
        PlayRingAndAnswer();
        natives::SET_PLAYER_WANTED_LEVEL(natives::PLAYER_ID(), 0, FALSE);
        natives::SET_PLAYER_WANTED_LEVEL_NOW(natives::PLAYER_ID(), FALSE);
        natives::Notify("~b~Lester:~s~ Leave it with me... LSPD called off (~r~-$" + std::to_string(fee) + "~s~).");
    }

    static void CallMorsMutual(SessionHost& host, WorldState& world) {
        if (!world.personalVehicleDestroyed) {
            natives::Notify("~b~Mors Mutual Insurance:~s~ None of your insured vehicles need replacement right now.");
            return;
        }
        const int64_t deductible = 1000;
        if (!host.SpendFunds(deductible)) {
            natives::Notify("~b~Mors Mutual Insurance:~s~ Need $" + std::to_string(deductible) + " deductible.");
            return;
        }
        PlayRingAndAnswer();
        world.personalVehicleDestroyed = false;
        natives::Notify("~b~Mors Mutual Insurance:~s~ Claim processed (~r~-$1,000~s~)! Call your Mechanic to deliver your ride.");
    }

    static void CallMerryweatherAmmo(SessionHost& host, WorldState& world) {
        const int64_t cost = 1000;
        if (!host.SpendFunds(cost)) {
            natives::Notify("~y~Merryweather:~s~ Ammo drop requires $1,000.");
            return;
        }
        PlayRingAndAnswer();
        world.GiveStarterLoadout(natives::PLAYER_PED_ID());
        natives::Notify("~y~Merryweather:~s~ Ammo resupply delivered (~r~-$1,000~s~).");
    }

    static void CallMerryweatherArmor(SessionHost& host) {
        const int64_t cost = 1500;
        if (!host.SpendFunds(cost)) {
            natives::Notify("~y~Merryweather:~s~ Tactical vest & medkit drop requires $1,500.");
            return;
        }
        PlayRingAndAnswer();
        Ped p = natives::PLAYER_PED_ID();
        natives::SET_ENTITY_HEALTH(p, natives::GET_PED_MAX_HEALTH(p));
        natives::SET_PED_ARMOUR(p, 100);
        natives::Notify("~y~Merryweather:~s~ Heavy armor & medkit delivered (~r~-$1,500~s~).");
    }

    static void CallTonyPrinceStatus(SessionHost& host, ContractManager& contracts, WorldState& world) {
        PlayRingAndAnswer();
        int ownedCount = 0;
        int64_t totalSafe = 0;
        float totalStock = 0.0f;
        std::string needsSetupId;

        for (const auto& def : PropertyCatalog()) {
            if (def.businessType != "nightclub") continue;
            auto* b = host.profile.FindBusiness(def.id);
            if (!b || !b->owned) continue;
            ownedCount++;
            totalSafe += b->safeCash;
            totalStock += b->stock;
            if (!b->setupComplete && needsSetupId.empty()) needsSetupId = def.id;
        }
        if (ownedCount == 0) {
            natives::Notify("~p~Tony Prince:~s~ Buy a Nightclub on Maze Bank Foreclosures—we'll build an empire!");
            return;
        }
        if (!needsSetupId.empty()) {
            if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
            contracts.StartBusinessSetup(host, needsSetupId);
            return;
        }
        int avgStock = static_cast<int>(totalStock / ownedCount);
        natives::Notify("~p~Tony Prince:~s~ " + std::to_string(ownedCount) + " Nightclub(s) buzzing! Total Safe: ~g~$" +
                        std::to_string(totalSafe) + "~s~, Avg Warehouse: ~b~" + std::to_string(avgStock) + "%~s~.");
    }

    static void CallAgent14Status(SessionHost& host, ContractManager& contracts, WorldState& world, bool requestJob) {
        PlayRingAndAnswer();
        int ownedCount = 0;
        float totalSupplies = 0.0f;
        float totalStock = 0.0f;
        std::string needsSetupId;

        for (const auto& def : PropertyCatalog()) {
            if (def.businessType != "bunker") continue;
            auto* b = host.profile.FindBusiness(def.id);
            if (!b || !b->owned) continue;
            ownedCount++;
            totalSupplies += b->supplies;
            totalStock += b->stock;
            if (!b->setupComplete && needsSetupId.empty()) needsSetupId = def.id;
        }
        if (!needsSetupId.empty()) {
            if (!world.currentInteriorPropId.empty()) world.ExitPropertyInterior();
            contracts.StartBusinessSetup(host, needsSetupId);
            return;
        }
        if (requestJob) {
            contracts.StartAgent14Arms();
            return;
        }
        if (ownedCount == 0) {
            natives::Notify("~b~Agent 14:~s~ Pick up a Bunker on Maze Bank Foreclosures to start manufacturing arms.");
            return;
        }
        natives::Notify("~b~Agent 14:~s~ " + std::to_string(ownedCount) + " Bunker(s) active — Avg Supplies ~y~" +
                        std::to_string(static_cast<int>(totalSupplies / ownedCount)) + "%~s~, Stock ~g~" +
                        std::to_string(static_cast<int>(totalStock / ownedCount)) + "%~s~.");
    }
};

} // namespace lso
