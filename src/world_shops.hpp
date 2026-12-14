#pragma once

#include "natives.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace lso {

class WorldShops {
public:
    bool open = false;
    std::string activeShopType;
    std::string activeShopLabel;
    int selected = 0;

    // Clothing browser state (dynamically queries all installed + modded drawables/textures!)
    int clothSlotIdx = 0;
    int previewDrawable = 0;
    int previewTexture = 0;

    // Customs paint preview state
    int paintColorIdx = 0;

    std::vector<Blip> shopBlips;
    bool blipsBuilt = false;

    struct ShopEntry {
        std::string label;
        std::string rightTag;
        int64_t price = 0;
        std::string action; // repair, insure, eng, brk, trans, arm, turbo, paint1, paint2, cloth_slot, heal, armor, weapon
        int value = 0;
        std::string extra;
    };

    void ClearBlips() {
        for (Blip& b : shopBlips) {
            if (natives::DOES_BLIP_EXIST(b)) natives::REMOVE_BLIP(&b);
        }
        shopBlips.clear();
        blipsBuilt = false;
    }

    void EnsureBlips() {
        if (blipsBuilt) return;
        const auto& rows = WorldDataCache::Instance().shops;
        if (rows.empty()) return;
        for (const auto& s : rows) {
            if (s.kind != "shop") continue;
            Blip b = natives::ADD_BLIP_FOR_COORD(s.x, s.y, s.z);
            natives::SET_BLIP_SPRITE(b, s.sprite > 0 ? s.sprite : 52);
            natives::SET_BLIP_COLOUR(b, s.color);
            natives::SET_BLIP_AS_SHORT_RANGE(b, TRUE);
            natives::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.label.c_str());
            natives::END_TEXT_COMMAND_SET_BLIP_NAME(b);
            shopBlips.push_back(b);
        }
        blipsBuilt = true;
    }

    static const struct ClothSlot { const char* name; int compId; int price; } kClothSlots[7];

    static void SyncGarageVehFromEntity(SessionHost& host, WorldState& world, Vehicle veh) {
        if (world.activePersonalGarageIdx < 0 ||
            world.activePersonalGarageIdx >= static_cast<int>(host.profile.garage.size())) return;
        auto& gv = host.profile.garage[world.activePersonalGarageIdx];
        natives::GET_VEHICLE_COLOURS(veh, &gv.primaryColor, &gv.secondaryColor);
        gv.engineMod = natives::GET_VEHICLE_MOD(veh, 11);
        gv.brakesMod = natives::GET_VEHICLE_MOD(veh, 12);
        gv.transMod  = natives::GET_VEHICLE_MOD(veh, 13);
        gv.armorMod  = natives::GET_VEHICLE_MOD(veh, 16);
        gv.turbo     = (natives::IS_TOGGLE_MOD_ON(veh, 18) != FALSE);
        host.dirty = true;
        host.SaveNow();
    }

    void BuildItems(SessionHost& host, WorldState& world, std::vector<ShopEntry>& out) const {
        out.clear();
        Ped ped = natives::PLAYER_PED_ID();

        if (activeShopType == "customs") {
            bool inVeh = (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) != FALSE);
            if (!inVeh) {
                out.push_back({"Drive a vehicle inside to customize", "-", 0, "none", 0, ""});
                return;
            }
            bool isInsured = (world.activePersonalGarageIdx >= 0 &&
                              world.activePersonalGarageIdx < static_cast<int>(host.profile.garage.size()) &&
                              host.profile.garage[world.activePersonalGarageIdx].insured);
            out.push_back({"Repair Vehicle", "$250", 250, "repair", 0, ""});
            out.push_back({isInsured ? "Full Coverage Insurance (Active)" : "Buy Full Coverage & Save to Garage",
                           isInsured ? "INSURED" : "$2,500", isInsured ? 0 : 2500, "insure", 0, ""});
            out.push_back({"EMS Engine Upgrade (Max)", "$5,000", 5000, "eng", 3, ""});
            out.push_back({"Race Brakes Upgrade", "$3,500", 3500, "brk", 2, ""});
            out.push_back({"Race Transmission", "$4,000", 4000, "trans", 2, ""});
            out.push_back({"Armor Upgrade 100%", "$7,500", 7500, "arm", 4, ""});
            out.push_back({"Turbo Tuning", "$10,000", 10000, "turbo", 1, ""});
            out.push_back({"Primary Respray < Color #" + std::to_string(paintColorIdx) + " >", "$500", 500, "paint1", paintColorIdx, ""});
            out.push_back({"Secondary Respray < Color #" + std::to_string(paintColorIdx) + " >", "$500", 500, "paint2", paintColorIdx, ""});
        } else if (activeShopType == "clothing") {
            const auto& cs = kClothSlots[clothSlotIdx];
            int maxDraw = std::max(1, natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, cs.compId));
            int maxTex  = std::max(1, natives::GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(ped, cs.compId, previewDrawable));
            out.push_back({"Category: < " + std::string(cs.name) + " >", "SLOT", 0, "cloth_slot", 0, ""});
            out.push_back({"Style: < #" + std::to_string(previewDrawable) + " / " + std::to_string(maxDraw - 1) + " >",
                           "$" + std::to_string(cs.price), cs.price, "cloth_buy", 0, ""});
            out.push_back({"Color/Texture: < #" + std::to_string(previewTexture) + " / " + std::to_string(maxTex - 1) + " >",
                           "PREVIEW", 0, "cloth_tex", 0, ""});
        }

        // Append all backend-configured & modded items for this shopType from data/shops.tsv
        for (const auto& r : WorldDataCache::Instance().shops) {
            if (r.kind != "item" || r.shopType != activeShopType) continue;
            ShopEntry se;
            se.label = r.label;
            se.rightTag = "$" + std::to_string(r.price);
            se.price = r.price;
            se.action = "backend_item";
            se.extra = r.extra;
            out.push_back(std::move(se));
        }
    }

    void ApplyBackendItem(SessionHost& host, const ShopEntry& e) {
        if (e.price > 0 && !host.SpendFunds(e.price, e.label)) {
            natives::Notify("~r~Not enough funds~s~ for " + e.label + ".");
            return;
        }
        Ped ped = natives::PLAYER_PED_ID();
        if (e.extra.rfind("heal:", 0) == 0) {
            int pct = std::atoi(e.extra.substr(5).c_str());
            int maxHp = natives::GET_PED_MAX_HEALTH(ped);
            int curHp = natives::GET_ENTITY_HEALTH(ped);
            int addHp = (maxHp * std::clamp(pct, 10, 100)) / 100;
            natives::SET_ENTITY_HEALTH(ped, std::min(maxHp, curHp + addHp));
            natives::PLAY_SOUND_FRONTEND(-1, "PICK_UP", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~g~" + e.label + "~s~ consumed!");
        } else if (e.extra.rfind("armor:", 0) == 0) {
            int amt = std::clamp(std::atoi(e.extra.substr(6).c_str()), 0, 100);
            natives::SET_PED_ARMOUR(ped, amt);
            natives::PLAY_SOUND_FRONTEND(-1, "WEAPON_PURCHASE", "HUD_AMMO_SHOP_SOUNDSET", TRUE);
            natives::Notify("~b~" + e.label + "~s~ equipped!");
        } else if (e.extra.rfind("weapon:", 0) == 0) {
            std::string wName = e.extra.substr(7);
            natives::GIVE_WEAPON_TO_PED(ped, Joaat(wName.c_str()), 240, FALSE, TRUE);
            natives::PLAY_SOUND_FRONTEND(-1, "WEAPON_PURCHASE", "HUD_AMMO_SHOP_SOUNDSET", TRUE);
            natives::Notify("~y~" + e.label + "~s~ purchased!");
        }
    }

    void ExecuteEntry(SessionHost& host, WorldState& world, const ShopEntry& e) {
        Ped ped = natives::PLAYER_PED_ID();
        if (e.action == "none" || e.action == "cloth_slot" || e.action == "cloth_tex") return;
        if (e.action == "backend_item") { ApplyBackendItem(host, e); return; }

        if (e.action == "cloth_buy") {
            const auto& cs = kClothSlots[clothSlotIdx];
            if (!host.SpendFunds(e.price, std::string("Clothing: ") + cs.name)) {
                natives::Notify("~r~Not enough funds~s~.");
                return;
            }
            natives::SET_PED_COMPONENT_VARIATION(ped, cs.compId, previewDrawable, previewTexture, 0);
            host.profile.appearance.compDrawable[cs.compId] = previewDrawable;
            host.profile.appearance.compTexture[cs.compId]  = previewTexture;
            host.dirty = true;
            host.SaveNow();
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~g~Purchased & Equipped:~s~ " + std::string(cs.name) + " #" + std::to_string(previewDrawable));
            return;
        }

        if (!natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE)) return;
        Vehicle veh = natives::GET_VEHICLE_PED_IS_IN(ped, FALSE);

        if (e.action == "insure") {
            if (e.price == 0) {
                natives::Notify("~b~Mors Mutual:~s~ This vehicle is already insured.");
                return;
            }
            if (!host.SpendFunds(e.price, "Full Coverage Insurance")) {
                natives::Notify("~r~Not enough funds~s~ ($2,500 needed).");
                return;
            }
            if (world.activePersonalGarageIdx < 0 ||
                world.activePersonalGarageIdx >= static_cast<int>(host.profile.garage.size())) {
                world.SaveCurrentVehicleToGarage(host, true);
            } else {
                host.profile.garage[world.activePersonalGarageIdx].insured = true;
                SyncGarageVehFromEntity(host, world, veh);
            }
            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            natives::Notify("~b~Mors Mutual Insurance:~s~ Vehicle is now ~g~INSURED~s~ & tracked!");
            return;
        }

        if (e.price > 0 && !host.SpendFunds(e.price, e.label)) {
            natives::Notify("~r~Not enough funds~s~ for " + e.label + ".");
            return;
        }
        natives::SET_VEHICLE_MOD_KIT(veh, 0);
        if (e.action == "repair") {
            natives::SET_VEHICLE_FIXED(veh);
        } else if (e.action == "eng") {
            natives::SET_VEHICLE_MOD(veh, 11, e.value, FALSE);
        } else if (e.action == "brk") {
            natives::SET_VEHICLE_MOD(veh, 12, e.value, FALSE);
        } else if (e.action == "trans") {
            natives::SET_VEHICLE_MOD(veh, 13, e.value, FALSE);
        } else if (e.action == "arm") {
            natives::SET_VEHICLE_MOD(veh, 16, e.value, FALSE);
        } else if (e.action == "turbo") {
            natives::TOGGLE_VEHICLE_MOD(veh, 18, TRUE);
        } else if (e.action == "paint1") {
            int p1 = 0, p2 = 0;
            natives::GET_VEHICLE_COLOURS(veh, &p1, &p2);
            natives::SET_VEHICLE_COLOURS(veh, paintColorIdx, p2);
        } else if (e.action == "paint2") {
            int p1 = 0, p2 = 0;
            natives::GET_VEHICLE_COLOURS(veh, &p1, &p2);
            natives::SET_VEHICLE_COLOURS(veh, p1, paintColorIdx);
        }
        SyncGarageVehFromEntity(host, world, veh);
        natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        natives::Notify("~g~Installed:~s~ " + e.label);
    }

    void Tick(SessionHost& host, WorldState& world, bool otherMenuOpen) {
        if (!world.active) {
            if (blipsBuilt) ClearBlips();
            open = false;
            return;
        }
        EnsureBlips();

        if (!open) {
            if (otherMenuOpen || natives::IS_PAUSE_MENU_ACTIVE() || !world.currentInteriorPropId.empty()) return;
            Ped ped = natives::PLAYER_PED_ID();
            Vector3 pPos = natives::GET_ENTITY_COORDS(ped, TRUE);
            bool inVeh = (natives::IS_PED_IN_ANY_VEHICLE(ped, FALSE) != FALSE);

            for (const auto& s : WorldDataCache::Instance().shops) {
                if (s.kind != "shop") continue;
                float dx = pPos.x - s.x;
                float dy = pPos.y - s.y;
                float dist2D = std::sqrt(dx * dx + dy * dy);
                float dz = std::fabs(pPos.z - s.z);
                if (dist2D > 40.0f || dz > 10.0f) continue;

                float gz = s.z;
                natives::GET_GROUND_Z_FOR_3D_COORD(s.x, s.y, s.z + 3.0f, &gz, FALSE);
                bool isCustoms = (s.shopType == "customs");
                natives::DRAW_MARKER(1, s.x, s.y, gz - 0.15f, 0,0,0, 0,0,0,
                                     isCustoms ? 3.5f : 1.6f, isCustoms ? 3.5f : 1.6f, 0.9f,
                                     isCustoms ? 90 : 50, isCustoms ? 175 : 220, isCustoms ? 255 : 110, 175,
                                     FALSE, FALSE, 2, FALSE, nullptr, nullptr, FALSE);
                if (dist2D < s.radius && dz < 4.5f) {
                    if (isCustoms && !inVeh) {
                        natives::ShowHelp("Drive a vehicle into ~b~" + s.label + "~s~ to customize or insure it.");
                    } else {
                        natives::ShowHelp("Press ~INPUT_CONTEXT~ to browse ~b~" + s.label + "~s~.");
                        if (natives::IS_CONTROL_JUST_PRESSED(0, 51)) {
                            open = true;
                            activeShopType = s.shopType;
                            activeShopLabel = s.label;
                            selected = 0;
                            if (activeShopType == "clothing") {
                                const auto& cs = kClothSlots[clothSlotIdx];
                                previewDrawable = host.profile.appearance.compDrawable[cs.compId];
                                previewTexture  = host.profile.appearance.compTexture[cs.compId];
                            }
                            natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                            break;
                        }
                    }
                }
            }
            return;
        }

        // Shop overlay open -> handle navigation & render
        natives::DISABLE_CONTROL_ACTION(0, 200, TRUE); // Pause
        std::vector<ShopEntry> entries;
        BuildItems(host, world, entries);
        if (entries.empty()) { open = false; return; }
        selected = std::clamp(selected, 0, static_cast<int>(entries.size()) - 1);

        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 172) || (GetAsyncKeyState(VK_UP) & 0x0001)) {
            selected = (selected - 1 + static_cast<int>(entries.size())) % static_cast<int>(entries.size());
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }
        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 173) || (GetAsyncKeyState(VK_DOWN) & 0x0001)) {
            selected = (selected + 1) % static_cast<int>(entries.size());
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }
        int lr = 0;
        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 174) || (GetAsyncKeyState(VK_LEFT) & 0x0001)) lr = -1;
        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 175) || (GetAsyncKeyState(VK_RIGHT) & 0x0001)) lr = 1;

        if (lr != 0) {
            const auto& cur = entries[selected];
            if (cur.action == "paint1" || cur.action == "paint2") {
                paintColorIdx = (paintColorIdx + lr + 160) % 160;
            } else if (cur.action == "cloth_slot") {
                clothSlotIdx = (clothSlotIdx + lr + 7) % 7;
                const auto& cs = kClothSlots[clothSlotIdx];
                previewDrawable = host.profile.appearance.compDrawable[cs.compId];
                previewTexture  = host.profile.appearance.compTexture[cs.compId];
            } else if (cur.action == "cloth_buy") {
                Ped ped = natives::PLAYER_PED_ID();
                const auto& cs = kClothSlots[clothSlotIdx];
                int maxDraw = std::max(1, natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, cs.compId));
                previewDrawable = (previewDrawable + lr + maxDraw) % maxDraw;
                previewTexture = 0;
                natives::SET_PED_COMPONENT_VARIATION(ped, cs.compId, previewDrawable, previewTexture, 0);
            } else if (cur.action == "cloth_tex") {
                Ped ped = natives::PLAYER_PED_ID();
                const auto& cs = kClothSlots[clothSlotIdx];
                int maxTex = std::max(1, natives::GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(ped, cs.compId, previewDrawable));
                previewTexture = (previewTexture + lr + maxTex) % maxTex;
                natives::SET_PED_COMPONENT_VARIATION(ped, cs.compId, previewDrawable, previewTexture, 0);
            }
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }

        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) || (GetAsyncKeyState(VK_RETURN) & 0x0001)) {
            ExecuteEntry(host, world, entries[selected]);
        }
        if (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 177) || (GetAsyncKeyState(VK_BACK) & 0x0001) || (GetAsyncKeyState(VK_ESCAPE) & 0x0001)) {
            if (activeShopType == "clothing") {
                // Restore saved outfit if player backs out without buying
                Ped ped = natives::PLAYER_PED_ID();
                for (int c = 0; c < 12; ++c) {
                    natives::SET_PED_COMPONENT_VARIATION(ped, c, host.profile.appearance.compDrawable[c], host.profile.appearance.compTexture[c], 0);
                }
            }
            open = false;
            natives::PLAY_SOUND_FRONTEND(-1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            return;
        }

        // Draw crisp HUD menu
        const float x = 0.16f, w = 0.28f;
        natives::DRAW_RECT(x, 0.12f, w, 0.055f, 16, 22, 34, 240);
        natives::DRAW_RECT(x, 0.094f, w, 0.004f, 65, 185, 255, 255);
        natives::SET_TEXT_FONT(4);
        natives::SET_TEXT_SCALE(0.42f, 0.42f);
        natives::SET_TEXT_COLOUR(255, 255, 255, 255);
        natives::SET_TEXT_CENTRE(TRUE);
        natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(activeShopLabel.c_str());
        natives::END_TEXT_COMMAND_DISPLAY_TEXT(x, 0.104f);

        int maxVis = std::min(10, static_cast<int>(entries.size()));
        int start = std::max(0, std::min(selected - maxVis / 2, static_cast<int>(entries.size()) - maxVis));
        for (int i = 0; i < maxVis; ++i) {
            int idx = start + i;
            bool sel = (idx == selected);
            float ry = 0.168f + i * 0.036f;
            natives::DRAW_RECT(x, ry, w, 0.034f, sel ? 55 : 14, sel ? 135 : 18, sel ? 225 : 26, sel ? 235 : 210);

            natives::SET_TEXT_FONT(4);
            natives::SET_TEXT_SCALE(0.32f, 0.32f);
            natives::SET_TEXT_COLOUR(245, 248, 255, 255);
            natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(entries[idx].label.c_str());
            natives::END_TEXT_COMMAND_DISPLAY_TEXT(x - w * 0.46f, ry - 0.011f);

            natives::SET_TEXT_FONT(4);
            natives::SET_TEXT_SCALE(0.30f, 0.30f);
            natives::SET_TEXT_COLOUR(120, 235, 145, 255);
            natives::SET_TEXT_RIGHT_JUSTIFY(TRUE);
            natives::SET_TEXT_WRAP(0.0f, x + w * 0.46f);
            natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
            natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(entries[idx].rightTag.c_str());
            natives::END_TEXT_COMMAND_DISPLAY_TEXT(x + w * 0.46f, ry - 0.011f);
        }
    }
};

inline const WorldShops::ClothSlot WorldShops::kClothSlots[7] = {
    {"Tops / Jackets", 11, 250},
    {"Undershirts",    8,  100},
    {"Pants / Shorts", 4,  175},
    {"Shoes",          6,  150},
    {"Accessories",    7,  120},
    {"Masks",          1,  200},
    {"Bags / Parachute", 5, 180},
};

} // namespace lso
