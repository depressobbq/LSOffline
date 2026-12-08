#pragma once

#include "backend_client.hpp"
#include "menu.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace lso {

struct WebVehicleEntry {
    Hash modelHash = 0;
    std::string displayName;
    std::string makeName;
    std::string makeSprite; // lowercased manufacturer badge in MPCarHUD..MPCarHUD4
    std::string className;
    int vehClass = 0;
    int64_t price = 0;
    std::string site; // "legendary", "ssasa", "warstock"
};

struct WebPaintColor {
    const char* name;
    int primary;
    int secondary;
    int r, g, b;
};

// In-Game Eyefind.info Web Browser hooked directly into the 3D iFruit Phone's `appinternet` script.
// Uses authentic Rockstar in-game assets (ShopUI_Title_* banners, CommonMenu sprites, MPCarHUD
// manufacturer logos, live vehicle handling stats, WEB_NAVIGATION_SOUNDS_PHONE audio).
// Zero Shark Cards, zero Rockstar Store links, zero ROS calls, UNLIMITED MULTI-OWNERSHIP!
class InGameWebBrowser {
public:
    bool open = false;
    bool catalogBuilt = false;
    bool texturesRequested = false;
    int activeSiteIdx = 0; // 0=Legendary, 1=SSASA, 2=Warstock, 3=Foreclosures, 4=Dynasty8Exec, 5=Dynasty8RE
    int selectedRow = 0;
    int paintIdx = 0;
    int foreclosureFilterIdx = 0; // 0=All, 1=Nightclubs, 2=Bunkers, 3=MC Drug Houses, 4=Hangars & Ops
    DWORD openedAtMs = 0;
    DWORD closedAtMs = 0;
    DWORD lastRepeatMs = 0;
    double priceMultiplier = 1.0;

    std::vector<WebVehicleEntry> legendaryCars;
    std::vector<WebVehicleEntry> ssasaCars;
    std::vector<WebVehicleEntry> warstockVehicles;

    static const std::vector<WebPaintColor>& PaintPalette() {
        static const std::vector<WebPaintColor> kPaints = {
            {"Obsidian Black",   0,   0,  35,  38,  45},
            {"Ice White",      111, 111, 235, 240, 248},
            {"Torino Red",      28,  28, 215,  45,  45},
            {"Ultra Blue",      70,  70,  45, 135, 235},
            {"Race Yellow",     89,  89, 240, 200,  35},
            {"Lime Green",      92,  92,  75, 205,  70},
            {"Hot Pink",       135, 135, 235,  65, 165},
            {"Sunrise Orange",  36,  36, 240, 120,  35},
            {"Brushed Gold",   158, 158, 205, 175,  75}
        };
        return kPaints;
    }

    void RequestWebAssets() {
        if (texturesRequested) return;
        texturesRequested = true;
        static const char* kTxdList[] = {
            "CommonMenu",
            "MPCarHUD",
            "MPCarHUD2",
            "MPCarHUD3",
            "MPCarHUD4",
            "ShopUI_Title_Luxury_Autos",
            "ShopUI_Title_Premium_Deluxe_Motorsport",
            "ShopUI_Title_GR_GunMod",
            "ShopUI_Title_TheMusicLocker",
            "ShopUI_Title_ClubhouseMod",
            "ShopUI_Title_SM_Hangar",
            "ShopUI_Title_Salvage_Yard",
            "ShopUI_Title_BottomDollarBailEnforcement",
            "ShopUI_Title_ArenaWar",
            "ShopUI_Title_Exec_VechUpgrade",
            "ShopUI_Title_Darnell_Bros",
            "shopui_title_freakshop",
            "ShopUI_Title_Casino",
            "ShopUI_Title_Carmod"
        };
        for (const char* txd : kTxdList) {
            natives::REQUEST_STREAMED_TEXTURE_DICT(txd, TRUE);
        }
    }

    static std::string ToLowerStr(std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    static std::string FormatMoney(int64_t val) {
        std::string s = std::to_string(val < 0 ? -val : val);
        std::string out;
        int c = 0;
        for (int i = static_cast<int>(s.size()) - 1; i >= 0; --i) {
            if (c > 0 && c % 3 == 0) out.push_back(',');
            out.push_back(s[i]);
            c++;
        }
        std::reverse(out.begin(), out.end());
        return (val < 0 ? "-$" : "$") + out;
    }

    static const char* VehicleClassName(int cls) {
        switch (cls) {
            case 0:  return "Compacts";
            case 1:  return "Sedans";
            case 2:  return "SUVs";
            case 3:  return "Coupes";
            case 4:  return "Muscle";
            case 5:  return "Sports Classics";
            case 6:  return "Sports";
            case 7:  return "Super";
            case 8:  return "Motorcycles";
            case 9:  return "Off-Road";
            case 10: return "Industrial";
            case 11: return "Utility";
            case 12: return "Vans";
            case 14: return "Boats";
            case 15: return "Helicopters";
            case 16: return "Planes";
            case 17: return "Service";
            case 18: return "Emergency";
            case 19: return "Military";
            case 20: return "Commercial";
            case 22: return "Open Wheel";
            default: return "Special";
        }
    }

    static std::string ResolveVehicleDisplayName(Hash model, const std::string& fallback = "") {
        const char* raw = natives::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(model);
        if (raw && raw[0] && std::string(raw) != "CARNOTFOUND") {
            if (natives::DOES_TEXT_LABEL_EXIST(raw)) {
                const char* loc = natives::GET_LABEL_TEXT(raw);
                if (loc && loc[0] && std::string(loc) != "NULL") {
                    return std::string(loc);
                }
            }
            return std::string(raw);
        }
        return fallback.empty() ? ("Vehicle 0x" + std::to_string(model)) : fallback;
    }

    static void ResolveMakeInfo(Hash model, std::string& makeDisplayOut, std::string& makeSpriteOut) {
        makeDisplayOut.clear();
        makeSpriteOut.clear();
        const char* rawMake = natives::GET_MAKE_NAME_FROM_VEHICLE_MODEL(model);
        if (!rawMake || !rawMake[0] || std::string(rawMake) == "CARNOTFOUND") return;

        makeSpriteOut = ToLowerStr(rawMake);
        if (natives::DOES_TEXT_LABEL_EXIST(rawMake)) {
            const char* loc = natives::GET_LABEL_TEXT(rawMake);
            if (loc && loc[0] && std::string(loc) != "NULL") {
                makeDisplayOut = loc;
                return;
            }
        }
        makeDisplayOut = rawMake;
    }

    static int64_t EstimateDlcVehiclePrice(int cls, Hash model) {
        int64_t base = 450000;
        int64_t spread = 600000;
        switch (cls) {
            case 7:  base = 1650000; spread = 1450000; break;
            case 22: base = 2750000; spread = 850000;  break;
            case 6:  base = 885000;  spread = 1150000; break;
            case 5:  base = 750000;  spread = 950000;  break;
            case 4:  base = 525000;  spread = 900000;  break;
            case 2:  base = 420000;  spread = 850000;  break;
            case 8:  base = 185000;  spread = 650000;  break;
            case 9:  base = 460000;  spread = 780000;  break;
            case 1:  base = 310000;  spread = 650000;  break;
            case 3:  base = 340000;  spread = 680000;  break;
            case 0:  base = 195000;  spread = 450000;  break;
            case 12: base = 240000;  spread = 500000;  break;
            default: base = 650000;  spread = 850000;  break;
        }
        uint32_t bucket = (model % 37);
        int64_t raw = base + (spread * static_cast<int64_t>(bucket)) / 36;
        return (raw / 5000) * 5000;
    }

    void EnsureCatalogBuilt() {
        if (catalogBuilt) return;
        catalogBuilt = true;

        auto makeEntry = [&](Hash h, const std::string& fallbackName, int64_t price, const std::string& site) {
            int cls = natives::GET_VEHICLE_CLASS_FROM_NAME(h);
            WebVehicleEntry e;
            e.modelHash = h;
            e.displayName = ResolveVehicleDisplayName(h, fallbackName);
            ResolveMakeInfo(h, e.makeName, e.makeSprite);
            e.className = VehicleClassName(cls);
            e.vehClass = cls;
            e.price = price;
            e.site = site;
            return e;
        };

        // 1. Curated Warstock Cache & Carry GTAO Special / Armored / Weaponized / Aircraft fleet
        struct WarstockDef { const char* model; const char* fallbackName; int64_t price; };
        static const WarstockDef kWarstock[] = {
            {"kuruma2",     "Karin Kuruma (Armored)",       525000},
            {"nightshark",  "HVY Nightshark",              1245000},
            {"insurgent",   "HVY Insurgent Pick-Up",       1795500},
            {"insurgent2",  "HVY Insurgent",                897750},
            {"oppressor",   "Pegassi Oppressor",           2750000},
            {"oppressor2",  "Pegassi Oppressor Mk II",     6000000},
            {"deluxo",      "Imponte Deluxo",              4721500},
            {"toreador",    "Pegassi Toreador",            4250000},
            {"scramjet",    "Declasse Scramjet",           4000000},
            {"vigilante",   "Grotti Vigilante",            3750000},
            {"buzzard",     "Nagasaki Buzzard Attack",     1750000},
            {"seasparrow2", "Sparrow Helicopter",          1815000},
            {"akula",       "Buckingham Akula Stealth",    3704050},
            {"hydra",       "Mammoth Hydra VTOL",          3990000},
            {"raiju",       "Mammoth F-160 Raiju",         6855000},
            {"pbus2",       "Festival Bus (Party Bus)",    1842050},
            {"brickade2",   "MTL Brickade 6x6",            1450000},
            {"terbyte",     "Benefactor Terrorbyte",       1375000},
            {"apc",         "HVY APC",                     3092250},
            {"khanjali",    "TM-02 Khanjali Tank",         3850350},
            {"halftrack",   "Bravado Half-Track",          2254350},
            {"phantom2",    "JoBuilt Phantom Wedge",       2553600},
            {"barrage",     "HVY Barrage",                 2121350},
            {"menacer",     "HVY Menacer",                 1775000}
        };

        std::unordered_set<Hash> seenHashes;
        for (const auto& w : kWarstock) {
            Hash h = Joaat(w.model);
            if (!natives::IS_MODEL_IN_CDIMAGE(h) || !natives::IS_MODEL_A_VEHICLE(h)) continue;
            seenHashes.insert(h);
            warstockVehicles.push_back(makeEntry(h, w.fallbackName, w.price, "warstock"));
        }

        // 2. Featured classics on Legendary & Southern S.A.
        struct ClassicDef { const char* model; const char* fallback; int64_t price; const char* site; };
        static const ClassicDef kClassics[] = {
            {"adder",     "Truffade Adder",           1000000, "legendary"},
            {"zentorno",  "Pegassi Zentorno",          725000, "legendary"},
            {"t20",       "Progen T20",               2200000, "legendary"},
            {"krieger",   "Benefactor Krieger",       2875000, "legendary"},
            {"emerus",    "Progen Emerus",            2750000, "legendary"},
            {"ignus",     "Pegassi Ignus",            2765000, "legendary"},
            {"italirsx",  "Grotti Itali RSX",         3465000, "legendary"},
            {"pariah",    "Ocelot Pariah",            1420000, "legendary"},
            {"elegy2",    "Annis Elegy RH8",            95000, "legendary"},
            {"sultanrs",  "Karin Sultan RS",           795000, "ssasa"},
            {"gauntlet4", "Bravado Gauntlet Hellfire", 745000, "ssasa"},
            {"buffalo4",  "Bravado Buffalo STX",      2150000, "ssasa"},
            {"bati",      "Pegassi Bati 801",           15000, "ssasa"},
            {"hakuchou2", "Shitzu Hakuchou Drag",      976000, "ssasa"},
            {"kamacho",   "Canis Kamacho",             345000, "ssasa"}
        };
        for (const auto& c : kClassics) {
            Hash h = Joaat(c.model);
            if (!natives::IS_MODEL_IN_CDIMAGE(h) || !natives::IS_MODEL_A_VEHICLE(h)) continue;
            if (!seenHashes.insert(h).second) continue;
            auto e = makeEntry(h, c.fallback, c.price, c.site);
            if (std::string(c.site) == "legendary") legendaryCars.push_back(e);
            else ssasaCars.push_back(e);
        }

        // 3. Dynamically enumerate ALL installed GTAO DLC vehicles via GET_NUM_DLC_VEHICLES!
        int numDlc = natives::GET_NUM_DLC_VEHICLES();
        for (int i = 0; i < numDlc; ++i) {
            Hash h = natives::GET_DLC_VEHICLE_MODEL(i);
            if (h == 0 || seenHashes.count(h)) continue;
            if (!natives::IS_MODEL_IN_CDIMAGE(h) || !natives::IS_MODEL_A_VEHICLE(h)) continue;

            int cls = natives::GET_VEHICLE_CLASS_FROM_NAME(h);
            if (cls == 10 || cls == 11 || cls == 13 || cls == 14 || cls == 15 ||
                cls == 16 || cls == 17 || cls == 18 || cls == 19 || cls == 20 || cls == 21) {
                continue;
            }
            const char* raw = natives::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(h);
            if (!raw || !raw[0] || std::string(raw) == "CARNOTFOUND") continue;

            seenHashes.insert(h);
            int64_t price = EstimateDlcVehiclePrice(cls, h);
            if (cls == 7 || cls == 6 || cls == 5 || cls == 22) {
                legendaryCars.push_back(makeEntry(h, raw, price, "legendary"));
            } else {
                ssasaCars.push_back(makeEntry(h, raw, price, "ssasa"));
            }
        }

        if (legendaryCars.size() > 9) {
            std::sort(legendaryCars.begin() + 9, legendaryCars.end(),
                      [](const WebVehicleEntry& a, const WebVehicleEntry& b) { return a.displayName < b.displayName; });
        }
        if (ssasaCars.size() > 6) {
            std::sort(ssasaCars.begin() + 6, ssasaCars.end(),
                      [](const WebVehicleEntry& a, const WebVehicleEntry& b) { return a.displayName < b.displayName; });
        }

        Log("Eyefind Web Catalog built: Legendary=%zu, SSASA=%zu, Warstock=%zu (total DLC scanned=%d)",
            legendaryCars.size(), ssasaCars.size(), warstockVehicles.size(), numDlc);
    }

    void Open(int siteIdx = 0) {
        RequestWebAssets();
        EnsureCatalogBuilt();
        activeSiteIdx = std::max(0, std::min(5, siteIdx));
        selectedRow = 0;
        open = true;
        openedAtMs = natives::GET_GAME_TIMER();

        auto& inp = InputState::Instance();
        inp.browserOpen.store(true);
        inp.ClearNavKeys();

        std::string multStr = BackendClient::Instance().QueryTunable("WEB_PRICE_MULTIPLIER", "1.0");
        double parsed = std::strtod(multStr.c_str(), nullptr);
        priceMultiplier = (parsed > 0.0 && parsed <= 10.0) ? parsed : 1.0;

        natives::PLAY_SOUND_FRONTEND(-1, "Click_Generic", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
        BackendClient::Instance().Emit("WEB", "appinternet.c", "OPEN_EYEFIND", "OK",
                                       "site=" + std::to_string(activeSiteIdx) + " mult=" + multStr);
    }

    void Close() {
        if (!open) return;
        open = false;
        closedAtMs = natives::GET_GAME_TIMER();

        auto& inp = InputState::Instance();
        inp.browserOpen.store(false);
        inp.ClearNavKeys();

        natives::PLAY_SOUND_FRONTEND(-1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        BackendClient::Instance().Emit("WEB", "appinternet.c", "CLOSE_EYEFIND", "OK", "");
    }

    static void DrawText2D(const std::string& text, float x, float y, float scale,
                           int r, int g, int b, int a, int font = 0,
                           bool center = false, bool rightJustify = false, float wrapEnd = 0.96f) {
        natives::SET_TEXT_FONT(font);
        natives::SET_TEXT_SCALE(scale, scale);
        natives::SET_TEXT_COLOUR(r, g, b, a);
        natives::SET_TEXT_CENTRE(center ? TRUE : FALSE);
        natives::SET_TEXT_RIGHT_JUSTIFY(rightJustify ? TRUE : FALSE);
        if (rightJustify) natives::SET_TEXT_WRAP(0.0f, wrapEnd);
        natives::SET_TEXT_DROP_SHADOW();
        natives::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        natives::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text.c_str());
        natives::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
    }

    static void DrawBannerAsset(const char* txd, const char* tex, float x, float y, float w, float h,
                                int fbR, int fbG, int fbB) {
        if (txd && tex && natives::HAS_STREAMED_TEXTURE_DICT_LOADED(txd)) {
            natives::DRAW_SPRITE(txd, tex, x, y, w, h, 0.0f, 255, 255, 255, 255);
        } else {
            natives::DRAW_RECT(x, y, w, h, fbR, fbG, fbB, 235);
        }
    }

    static void DrawStatBar(const char* label, float ratio, float x, float y, float w,
                            int r, int g, int b) {
        ratio = std::max(0.04f, std::min(1.0f, ratio));
        DrawText2D(label, x - w * 0.5f, y - 0.011f, 0.24f, 210, 218, 230, 255, 0, false, false);
        float barX = x + 0.045f;
        float barW = w - 0.095f;
        natives::DRAW_RECT(barX, y, barW, 0.009f, 32, 38, 52, 235);
        float fillW = barW * ratio;
        natives::DRAW_RECT(barX - (barW - fillW) * 0.5f, y, fillW, 0.009f, r, g, b, 245);
    }

    static std::pair<const char*, const char*> BannerForSiteAndProperty(int siteIdx, const PropertyDef* prop) {
        if (siteIdx == 0) return {"ShopUI_Title_Luxury_Autos", "shopui_title_luxury_autos"};
        if (siteIdx == 1) return {"ShopUI_Title_Premium_Deluxe_Motorsport", "shopui_title_premium_deluxe_motorsport"};
        if (siteIdx == 2) return {"ShopUI_Title_GR_GunMod", "shopui_title_gr_gunmod"};
        if (prop) {
            if (prop->businessType == "nightclub") return {"ShopUI_Title_TheMusicLocker", "shopui_title_themusiclocker"};
            if (prop->businessType == "bunker")    return {"ShopUI_Title_GR_GunMod", "shopui_title_gr_gunmod"};
            if (prop->businessType.rfind("mc_", 0) == 0) return {"ShopUI_Title_ClubhouseMod", "shopui_title_clubhousemod"};
            if (prop->businessType == "hangar")    return {"ShopUI_Title_SM_Hangar", "shopui_title_sm_hangar"};
            if (prop->businessType == "salvage")   return {"ShopUI_Title_Salvage_Yard", "shopui_title_salvage_yard"};
            if (prop->businessType == "bail")      return {"ShopUI_Title_BottomDollarBailEnforcement", "shopui_title_bottomdollarbailenforcement"};
            if (prop->businessType == "arcade" || prop->businessType == "facility") return {"ShopUI_Title_ArenaWar", "shopui_title_arenawar"};
            if (prop->businessType == "office" || prop->businessType == "agency")   return {"ShopUI_Title_Exec_VechUpgrade", "shopui_title_exec_vechupgrade"};
            if (prop->businessType == "garment")   return {"ShopUI_Title_Darnell_Bros", "shopui_title_darnell_bros"};
            if (prop->businessType == "freakshop") return {"shopui_title_freakshop", "shopui_title_freakshop"};
            if (prop->id.find("casino") != std::string::npos) return {"ShopUI_Title_Casino", "shopui_title_casino"};
            return {"ShopUI_Title_Carmod", "shopui_title_carmod"};
        }
        if (siteIdx == 3) return {"ShopUI_Title_ClubhouseMod", "shopui_title_clubhousemod"};
        if (siteIdx == 4) return {"ShopUI_Title_Exec_VechUpgrade", "shopui_title_exec_vechupgrade"};
        return {"ShopUI_Title_Casino", "shopui_title_casino"};
    }

    static const char* FindManufacturerTxd(const std::string& makeSprite) {
        if (makeSprite.empty()) return nullptr;
        // Exact am_luxury_showroom.c L8617 MPCarHUD / MPCarHUD2 / MPCarHUD3 / MPCarHUD4 mapping
        if (makeSprite == "lcc" || makeSprite == "grotti_2" || makeSprite == "progen" || makeSprite == "rune") {
            return natives::HAS_STREAMED_TEXTURE_DICT_LOADED("MPCarHUD2") ? "MPCarHUD2" : nullptr;
        }
        if (makeSprite == "vysser") {
            return natives::HAS_STREAMED_TEXTURE_DICT_LOADED("MPCarHUD3") ? "MPCarHUD3" : nullptr;
        }
        if (makeSprite == "maxwell") {
            return natives::HAS_STREAMED_TEXTURE_DICT_LOADED("MPCarHUD4") ? "MPCarHUD4" : nullptr;
        }
        static const std::unordered_set<std::string> kBaseBrands = {
            "albany", "annis", "benefactor", "bf", "bollokan", "bravado", "brute", "buckingham",
            "canis", "chariot", "cheval", "classique", "coil", "declasse", "dewbauchee", "dinka",
            "dundreary", "emperor", "enus", "fathom", "gallivanter", "grotti", "hijak", "hvy",
            "imponte", "invetero", "jobuilt", "karin", "lampadati", "maibatsu", "mammoth", "mtl",
            "nagasaki", "obey", "ocelot", "overflod", "pegassi", "pfister", "principe", "schyster",
            "shitzu", "stanley", "truffade", "ubermacht", "vapid", "vulcar", "weeny", "western", "zirconium"
        };
        if (kBaseBrands.count(makeSprite) && natives::HAS_STREAMED_TEXTURE_DICT_LOADED("MPCarHUD")) {
            return "MPCarHUD";
        }
        return nullptr;
    }

    std::vector<const PropertyDef*> BuildPropertyRows(const std::string& siteKey) const {
        std::vector<const PropertyDef*> out;
        for (const auto& def : PropertyCatalog()) {
            if (def.website != siteKey) continue;
            if (siteKey == "foreclosures") {
                if (foreclosureFilterIdx == 1 && def.businessType != "nightclub") continue;
                if (foreclosureFilterIdx == 2 && def.businessType != "bunker") continue;
                if (foreclosureFilterIdx == 3 && def.businessType.rfind("mc_", 0) != 0) continue;
                if (foreclosureFilterIdx == 4 &&
                    (def.businessType == "nightclub" || def.businessType == "bunker" || def.businessType.rfind("mc_", 0) == 0)) {
                    continue;
                }
            }
            out.push_back(&def);
        }
        return out;
    }

    int64_t ScaledPrice(int64_t basePrice) const {
        return std::max<int64_t>(0, static_cast<int64_t>(std::llround(basePrice * priceMultiplier)));
    }

    void Tick(SessionHost& host, WorldState& world, bool menuOpen) {
        if (!world.active) {
            if (open) Close();
            return;
        }

        // Pre-stream Rockstar web textures quietly once in Los Santos Offline so artwork appears instantaneously!
        RequestWebAssets();

        DWORD now = natives::GET_GAME_TIMER();

        // Intercept the 3D iFruit Phone's native Internet icon (`appinternet`) cleanly!
        if (!open && !menuOpen && (now - closedAtMs) > 650) {
            if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("appinternet")) > 0) {
                natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("appinternet");
                Ped ped = natives::PLAYER_PED_ID();
                natives::TASK_USE_MOBILE_PHONE(ped, FALSE);
                natives::DESTROY_MOBILE_PHONE();
                BackendClient::Instance().RosStub("appinternet.c", "Blocked SP browser & Shark Card links -> LSO Eyefind");
                Open(0);
            }
        }

        if (!open) return;

        if (natives::GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Joaat("appinternet")) > 0) {
            natives::TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME("appinternet");
        }

        // Disable conflicting gameplay controls (including LB=37, RB=44, LT=207, RT=208, Frontend LB/RB=205/206)
        static const int kBlockControls[] = {
            1, 2, 19, 21, 22, 23, 24, 25, 27, 30, 31, 32, 33, 34, 35, 37, 38, 44, 45,
            51, 59, 60, 68, 69, 71, 72, 74, 75, 80, 85, 86, 99, 100, 140, 141, 142,
            172, 173, 174, 175, 176, 177, 199, 200, 201, 202, 205, 206, 207, 208
        };
        for (int c : kBlockControls) {
            natives::DISABLE_CONTROL_ACTION(0, c, TRUE);
            natives::DISABLE_CONTROL_ACTION(2, c, TRUE);
        }

        auto& inp = InputState::Instance();
        bool usingGamepad = (natives::IS_USING_KEYBOARD_AND_MOUSE(2) == FALSE);

        // Unified Keyboard + Controller navigation (fixes LB/RB in non-pause gameplay!)
        bool navUp    = inp.Consume(inp.keyUp)    || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 172) != FALSE);
        bool navDown  = inp.Consume(inp.keyDown)  || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 173) != FALSE);
        bool navLeft  = inp.Consume(inp.keyLeft)  || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 174) != FALSE);
        bool navRight = inp.Consume(inp.keyRight) || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 175) != FALSE);
        bool accept   = inp.Consume(inp.keyEnter) || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE) ||
                        (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 201) != FALSE);
        bool cancel   = inp.Consume(inp.keyBack)  || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 177) != FALSE) ||
                        (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 202) != FALSE);

        bool tabPrev = inp.Consume(inp.keyTabPrev);
        bool tabNext = inp.Consume(inp.keyTabNext);
        if (usingGamepad) {
            // On Xbox/DualSense outside Pause Menu: LB = control 37 (and 205), RB = control 44 (and 206)!
            tabPrev |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 37) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 37) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 205) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 207) != FALSE);
            tabNext |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 44) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 44) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 206) != FALSE) ||
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 208) != FALSE);
        } else {
            tabPrev |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 44) != FALSE) || // Q
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 205) != FALSE);
            tabNext |= (natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 38) != FALSE) || // E
                       (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 206) != FALSE);
        }

        if ((now - lastRepeatMs) >= 115) {
            if (natives::IS_DISABLED_CONTROL_PRESSED(2, 172)) { navUp = true; lastRepeatMs = now; }
            else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 173)) { navDown = true; lastRepeatMs = now; }
        }
        if (navUp || navDown) lastRepeatMs = now;

        if ((now - openedAtMs) < 260) {
            accept = false;
            cancel = false;
            tabPrev = false;
            tabNext = false;
        }

        if (cancel) {
            Close();
            return;
        }

        if (tabPrev) {
            activeSiteIdx = (activeSiteIdx + 5) % 6;
            selectedRow = 0;
            natives::PLAY_SOUND_FRONTEND(-1, "Click_Generic", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
        }
        if (tabNext) {
            activeSiteIdx = (activeSiteIdx + 1) % 6;
            selectedRow = 0;
            natives::PLAY_SOUND_FRONTEND(-1, "Click_Generic", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
        }

        bool isVehicleSite = (activeSiteIdx <= 2);
        const auto& paints = PaintPalette();
        static const char* kForeclosureFilters[] = {"All (34)", "Nightclubs (10)", "Bunkers (6)", "MC Drug Houses (12)", "Hangars & Ops (6)"};

        if (navLeft || navRight) {
            int dir = navRight ? +1 : -1;
            if (isVehicleSite) {
                paintIdx = (paintIdx + dir + static_cast<int>(paints.size())) % static_cast<int>(paints.size());
                natives::PLAY_SOUND_FRONTEND(-1, "Click_Generic", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
            } else if (activeSiteIdx == 3) {
                foreclosureFilterIdx = (foreclosureFilterIdx + dir + 5) % 5;
                selectedRow = 0;
                natives::PLAY_SOUND_FRONTEND(-1, "Click_Generic", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
            }
        }

        const std::vector<WebVehicleEntry>* vehList = nullptr;
        std::vector<const PropertyDef*> propList;
        if (activeSiteIdx == 0) vehList = &legendaryCars;
        else if (activeSiteIdx == 1) vehList = &ssasaCars;
        else if (activeSiteIdx == 2) vehList = &warstockVehicles;
        else if (activeSiteIdx == 3) propList = BuildPropertyRows("foreclosures");
        else if (activeSiteIdx == 4) propList = BuildPropertyRows("dynasty8exec");
        else propList = BuildPropertyRows("dynasty8re");

        int rowCount = isVehicleSite ? static_cast<int>(vehList->size()) : static_cast<int>(propList.size());
        if (rowCount > 0) {
            if (navUp) {
                selectedRow = (selectedRow - 1 + rowCount) % rowCount;
                natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            }
            if (navDown) {
                selectedRow = (selectedRow + 1) % rowCount;
                natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            }
            if (selectedRow >= rowCount) selectedRow = rowCount - 1;
            if (selectedRow < 0) selectedRow = 0;
        }

        static const char* kSiteTitles[] = {
            "LEGENDARY MOTORSPORT",
            "SOUTHERN SAN ANDREAS SUPER AUTOS",
            "WARSTOCK CACHE & CARRY",
            "MAZE BANK FORECLOSURES",
            "DYNASTY 8 EXECUTIVE",
            "DYNASTY 8 REAL ESTATE"
        };
        static const char* kSiteUrls[] = {
            "www.legendarymotorsport.net",
            "www.southernsanandreassuperautos.com",
            "www.warstock-cache-and-carry.com",
            "www.foreclosures.maze-bank.com",
            "www.dynasty8executiverealty.com",
            "www.dynasty8realestate.com"
        };
        static const char* kTabLabels[] = {
            "Legendary", "Southern S.A.", "Warstock", "Foreclosures", "Dynasty 8 Exec", "Dynasty 8 RE"
        };
        static const int kSiteAccent[6][3] = {
            {185,  32,  42},
            {215, 115,  25},
            { 95, 110,  55},
            {185,  25,  38},
            { 35, 130,  90},
            { 40, 125, 185}
        };

        // Purchase / Set GPS action
        if (accept && rowCount > 0) {
            if (isVehicleSite) {
                const auto& v = (*vehList)[selectedRow];
                int64_t finalPrice = ScaledPrice(v.price);
                std::string denyReason;
                if (!BackendClient::Instance().AuthorizePurchase("VEHICLE", v.displayName, v.price,
                                                                 host.TotalFunds(), finalPrice, denyReason)) {
                    natives::PLAY_SOUND_FRONTEND(-1, "Click_Fail", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
                    natives::Notify("~r~Purchase Declined:~s~ " + denyReason);
                } else {
                    const auto& paint = paints[paintIdx];
                    natives::PLAY_SOUND_FRONTEND(-1, "Click_Special", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
                    host.BuyVehicleByHash(v.modelHash, v.displayName, finalPrice,
                                          paint.primary, paint.secondary, kSiteTitles[activeSiteIdx]);
                }
            } else {
                const PropertyDef* def = propList[selectedRow];
                if (host.profile.OwnsProperty(def->id)) {
                    world.SetGpsRouteToProperty(*def);
                    natives::PLAY_SOUND_FRONTEND(-1, "WAYPOINT_SET", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
                } else {
                    int64_t finalPrice = ScaledPrice(def->price);
                    std::string denyReason;
                    if (!BackendClient::Instance().AuthorizePurchase("PROPERTY", def->id, def->price,
                                                                     host.TotalFunds(), finalPrice, denyReason)) {
                        natives::PLAY_SOUND_FRONTEND(-1, "Click_Fail", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
                        natives::Notify("~r~Purchase Declined:~s~ " + denyReason);
                    } else {
                        int64_t savedDiff = def->price - finalPrice;
                        if (savedDiff > 0) host.profile.bank += savedDiff;
                        if (host.BuyProperty(def->id)) {
                            natives::PLAY_SOUND_FRONTEND(-1, "Click_Special", "WEB_NAVIGATION_SOUNDS_PHONE", TRUE);
                            BackendClient::Instance().Emit("WEB", "appinternet.c", "BUY_PROPERTY", "OK",
                                                           def->id + " (" + def->name + ") $" + std::to_string(finalPrice));
                            world.RefreshPropertyBlips(host.profile);
                        } else if (savedDiff > 0) {
                            host.profile.bank -= savedDiff;
                        }
                    }
                }
            }
        }

        // --- RENDER AUTHENTIC ROCKSTAR-ASSET EYEFIND.INFO BROWSER ---
        bool hasCommon = (natives::HAS_STREAMED_TEXTURE_DICT_LOADED("CommonMenu") != FALSE);
        const int ar = kSiteAccent[activeSiteIdx][0];
        const int ag = kSiteAccent[activeSiteIdx][1];
        const int ab = kSiteAccent[activeSiteIdx][2];

        // Backdrop scrim & native CommonMenu gradient browser window
        natives::DRAW_RECT(0.50f, 0.50f, 1.00f, 1.00f, 4, 6, 10, 175);
        if (hasCommon) {
            natives::DRAW_SPRITE("CommonMenu", "Gradient_Bgd", 0.50f, 0.50f, 0.86f, 0.85f, 0.0f, 16, 20, 30, 248);
        } else {
            natives::DRAW_RECT(0.50f, 0.50f, 0.86f, 0.85f, 14, 17, 24, 248);
        }

        // Eyefind Top Address Bar using CommonMenu interaction_bgd
        if (hasCommon) {
            natives::DRAW_SPRITE("CommonMenu", "interaction_bgd", 0.50f, 0.102f, 0.86f, 0.052f, 0.0f, 28, 105, 185, 250);
        } else {
            natives::DRAW_RECT(0.50f, 0.102f, 0.86f, 0.052f, 22, 92, 165, 250);
        }
        DrawText2D("EYEFIND.INFO", 0.085f, 0.087f, 0.44f, 255, 255, 255, 255, 1, false, false);
        natives::DRAW_RECT(0.455f, 0.102f, 0.41f, 0.030f, 10, 18, 30, 235);
        DrawText2D(kSiteUrls[activeSiteIdx], 0.260f, 0.091f, 0.27f, 195, 225, 255, 255, 0, false, false);
        DrawText2D("MAZE BANK  " + FormatMoney(host.profile.bank), 0.915f, 0.089f, 0.34f, 120, 245, 145, 255, 7, false, true, 0.915f);

        // 6 Website Tabs with clear [LB] / [RB] (or [Q] / [E]) prompts on the edges
        const float tabAreaW = 0.86f;
        const float tabW = tabAreaW / 6.0f;
        for (int t = 0; t < 6; ++t) {
            float tx = 0.07f + tabW * (t + 0.5f);
            bool activeTab = (t == activeSiteIdx);
            if (activeTab && hasCommon) {
                natives::DRAW_SPRITE("CommonMenu", "interaction_bgd", tx, 0.148f, tabW - 0.003f, 0.038f, 0.0f, ar, ag, ab, 250);
            } else if (activeTab) {
                natives::DRAW_RECT(tx, 0.148f, tabW - 0.003f, 0.038f, ar, ag, ab, 250);
            } else {
                natives::DRAW_RECT(tx, 0.148f, tabW - 0.003f, 0.038f, 22, 26, 36, 240);
            }
            DrawText2D(kTabLabels[t], tx, 0.137f, 0.27f,
                       activeTab ? 255 : 180, activeTab ? 255 : 190, activeTab ? 255 : 208, 255,
                       0, true, false);
        }

        // Site Sub-Banner
        natives::DRAW_RECT(0.50f, 0.190f, 0.86f, 0.042f, ar / 2, ag / 2, ab / 2, 240);
        DrawText2D(kSiteTitles[activeSiteIdx], 0.085f, 0.175f, 0.42f, 255, 255, 255, 255, 1, false, false);
        if (activeSiteIdx == 3) {
            DrawText2D("< Filter: " + std::string(kForeclosureFilters[foreclosureFilterIdx]) + " >   [UNLIMITED MULTI-OWNERSHIP]",
                       0.915f, 0.180f, 0.27f, 130, 245, 165, 255, 0, false, true, 0.915f);
        } else if (!isVehicleSite) {
            DrawText2D("UNLIMITED MULTI-OWNERSHIP  |  OWN EVERY PROPERTY SIMULTANEOUSLY",
                       0.915f, 0.180f, 0.26f, 130, 245, 165, 255, 0, false, true, 0.915f);
        } else {
            DrawText2D("ALL INSTALLED GTAO DLC VEHICLES  |  DELIVERS TO PERSONAL GARAGE",
                       0.915f, 0.180f, 0.26f, 215, 225, 240, 255, 0, false, true, 0.915f);
        }

        // --- TWO-COLUMN LAYOUT: LEFT = SCROLLABLE CATALOG, RIGHT = ROCKSTAR ARTWORK & SPECS ---
        const float leftX = 0.305f;
        const float leftW = 0.455f;
        const int maxVisible = 14;
        int startIdx = (selectedRow >= maxVisible) ? (selectedRow - maxVisible + 1) : 0;
        int endIdx = std::min(rowCount, startIdx + maxVisible);

        const float listTop = 0.222f;
        const float rowH = 0.044f;

        for (int i = startIdx; i < endIdx; ++i) {
            float ry = listTop + (i - startIdx) * rowH + rowH * 0.5f;
            bool isSel = (i == selectedRow);
            if (isSel && hasCommon) {
                natives::DRAW_SPRITE("CommonMenu", "Gradient_Nav", leftX, ry, leftW, rowH - 0.003f, 0.0f, 238, 244, 252, 248);
            } else if (isSel) {
                natives::DRAW_RECT(leftX, ry, leftW, rowH - 0.003f, 235, 242, 252, 245);
            } else if (hasCommon) {
                natives::DRAW_SPRITE("CommonMenu", "Gradient_Bgd", leftX, ry, leftW, rowH - 0.003f, 0.0f, 18, 22, 32, 232);
            } else {
                natives::DRAW_RECT(leftX, ry, leftW, rowH - 0.003f, 20, 24, 34, 230);
            }

            int tr = isSel ? 15 : 238;
            int tg = isSel ? 20 : 240;
            int tb = isSel ? 28 : 246;

            if (isVehicleSite) {
                const auto& v = (*vehList)[i];
                int64_t p = ScaledPrice(v.price);
                bool canAfford = (host.TotalFunds() >= p);
                if (hasCommon) {
                    natives::DRAW_SPRITE("CommonMenu", "shop_garage_icon_a", 0.092f, ry, 0.018f, 0.028f, 0.0f,
                                         isSel ? ar : 195, isSel ? ag : 205, isSel ? ab : 220, 240);
                }
                DrawText2D(v.displayName, 0.106f, ry - 0.013f, 0.31f, tr, tg, tb, 255, 0, false, false);
                DrawText2D(FormatMoney(p), 0.522f, ry - 0.013f, 0.32f,
                           canAfford ? (isSel ? 20 : 115) : 225,
                           canAfford ? (isSel ? 130 : 235) : 75,
                           canAfford ? (isSel ? 55 : 135) : 75,
                           255, 7, false, true, 0.522f);
            } else {
                const PropertyDef* def = propList[i];
                bool owned = host.profile.OwnsProperty(def->id);
                int64_t p = ScaledPrice(def->price);
                bool canAfford = (host.TotalFunds() >= p);

                if (owned && hasCommon) {
                    natives::DRAW_SPRITE("CommonMenu", "shop_tick_icon", 0.092f, ry, 0.018f, 0.028f, 0.0f,
                                         45, 220, 120, 255);
                }
                DrawText2D(def->name, owned ? 0.106f : 0.088f, ry - 0.013f, 0.30f, tr, tg, tb, 255, 0, false, false);
                std::string rightStr;
                int rr = 115, rg = 235, rb = 135;
                if (owned) {
                    auto* b = host.profile.FindBusiness(def->id);
                    if (def->isBusiness && b && !b->setupComplete) {
                        rightStr = "OWNED · SETUP";
                        rr = isSel ? 175 : 245; rg = isSel ? 115 : 205; rb = isSel ? 10 : 55;
                    } else {
                        rightStr = "OWNED [GPS]";
                        rr = isSel ? 20 : 110; rg = isSel ? 125 : 235; rb = isSel ? 185 : 255;
                    }
                } else {
                    rightStr = FormatMoney(p);
                    if (!canAfford) { rr = 225; rg = 75; rb = 75; }
                    else if (isSel) { rr = 20; rg = 130; rb = 55; }
                }
                DrawText2D(rightStr, 0.522f, ry - 0.013f, 0.29f, rr, rg, rb, 255, 0, false, true, 0.522f);
            }
        }

        // --- RIGHT COLUMN: AUTHENTIC ROCKSTAR ARTWORK CARD, BRAND BADGE & ENGINE SPECS ---
        const float cardX = 0.735f;
        const float cardW = 0.375f;
        natives::DRAW_RECT(cardX, 0.530f, cardW, 0.616f, 18, 22, 32, 235);

        if (rowCount > 0) {
            const PropertyDef* selProp = (!isVehicleSite) ? propList[selectedRow] : nullptr;
            auto banner = BannerForSiteAndProperty(activeSiteIdx, selProp);
            // Authentic Rockstar ShopUI_Title_* artwork banner (16:4 / 2:1 widescreen hero image)
            DrawBannerAsset(banner.first, banner.second, cardX, 0.305f, cardW - 0.016f, 0.155f, ar, ag, ab);

            if (isVehicleSite) {
                const auto& v = (*vehList)[selectedRow];
                int64_t p = ScaledPrice(v.price);

                // Authentic Rockstar Manufacturer Badge from MPCarHUD (when available)
                if (const char* makeTxd = FindManufacturerTxd(v.makeSprite)) {
                    natives::DRAW_SPRITE(makeTxd, v.makeSprite.c_str(), cardX - cardW * 0.38f, 0.425f,
                                         0.048f, 0.075f, 0.0f, 255, 255, 255, 255);
                }

                std::string fullTitle = v.makeName.empty() ? v.displayName : (v.makeName + " " + v.displayName);
                DrawText2D(fullTitle, cardX - cardW * 0.25f, 0.398f, 0.38f, 255, 255, 255, 255, 1, false, false);
                int seats = natives::GET_VEHICLE_MODEL_NUMBER_OF_SEATS(v.modelHash);
                DrawText2D(v.className + "   ·   " + std::to_string(std::max(1, seats)) + " Seat(s)",
                           cardX - cardW * 0.25f, 0.432f, 0.27f, 175, 195, 220, 255, 0, false, false);

                // Real Engine Handling Stats from GTA V Vehicle Model Natives!
                float topSpeed = natives::GET_VEHICLE_MODEL_ESTIMATED_MAX_SPEED(v.modelHash) / 56.0f;
                float accel    = natives::GET_VEHICLE_MODEL_ACCELERATION(v.modelHash) / 1.15f;
                float braking  = natives::GET_VEHICLE_MODEL_MAX_BRAKING(v.modelHash) / 1.25f;
                float traction = natives::GET_VEHICLE_MODEL_MAX_TRACTION(v.modelHash) / 3.0f;

                DrawStatBar("TOP SPEED",    topSpeed, cardX, 0.492f, cardW - 0.036f, 75, 195, 255);
                DrawStatBar("ACCELERATION", accel,    cardX, 0.528f, cardW - 0.036f, 115, 235, 135);
                DrawStatBar("BRAKING",      braking,  cardX, 0.564f, cardW - 0.036f, 245, 185, 65);
                DrawStatBar("TRACTION",     traction, cardX, 0.600f, cardW - 0.036f, 215, 125, 245);

                // 9-Swatch Paint Selector Bar
                DrawText2D("SELECT PAINT  (< Left / Right >):  " + std::string(paints[paintIdx].name),
                           cardX - cardW * 0.45f, 0.642f, 0.26f, 220, 226, 238, 255, 0, false, false);
                float swW = (cardW - 0.040f) / static_cast<float>(paints.size());
                for (size_t pi = 0; pi < paints.size(); ++pi) {
                    float sx = (cardX - (cardW - 0.040f) * 0.5f) + swW * (pi + 0.5f);
                    if (static_cast<int>(pi) == paintIdx) {
                        natives::DRAW_RECT(sx, 0.692f, swW - 0.002f, 0.038f, 255, 255, 255, 255);
                    }
                    natives::DRAW_RECT(sx, 0.692f, swW - 0.007f, 0.030f, paints[pi].r, paints[pi].g, paints[pi].b, 255);
                }

                // Order CTA Button
                bool canAfford = (host.TotalFunds() >= p);
                natives::DRAW_RECT(cardX, 0.775f, cardW - 0.040f, 0.062f,
                                   canAfford ? ar : 75, canAfford ? ag : 32, canAfford ? ab : 36, 245);
                DrawText2D(canAfford ? ("ORDER NOW  ·  " + FormatMoney(p)) : ("INSUFFICIENT FUNDS  ·  " + FormatMoney(p)),
                           cardX, 0.758f, 0.37f, 255, 255, 255, 255, 1, true, false);
            } else if (selProp) {
                bool owned = host.profile.OwnsProperty(selProp->id);
                int64_t p = ScaledPrice(selProp->price);
                bool canAfford = (host.TotalFunds() >= p);

                DrawText2D(selProp->name, cardX - cardW * 0.45f, 0.402f, 0.39f, 255, 255, 255, 255, 1, false, false);
                DrawText2D("Category: " + selProp->category + "   ·   Multi-Ownership Unlocked",
                           cardX - cardW * 0.45f, 0.438f, 0.27f, 130, 235, 175, 255, 0, false, false);

                std::string roleReq = "None (Open Access)";
                if (selProp->isBusiness) {
                    if (selProp->businessType == "office" || selProp->businessType == "agency" || selProp->businessType == "garment") {
                        roleReq = "SecuroServ CEO";
                    } else if (selProp->businessType.rfind("mc_", 0) == 0) {
                        roleReq = "Motorcycle Club President";
                    } else {
                        roleReq = "CEO or MC President";
                    }
                }
                DrawText2D("Boss Role Required:  " + roleReq,
                           cardX - cardW * 0.45f, 0.482f, 0.28f, 165, 210, 255, 255, 0, false, false);

                if (selProp->isBusiness) {
                    DrawText2D("Max Warehouse / Stock Value:  " + FormatMoney(selProp->maxStockValue),
                               cardX - cardW * 0.45f, 0.520f, 0.28f, 225, 230, 240, 255, 0, false, false);
                    if (selProp->passiveSafePerMin > 0) {
                        DrawText2D("Passive Safe Income:  " + FormatMoney(selProp->passiveSafePerMin) + " / min",
                                   cardX - cardW * 0.45f, 0.556f, 0.28f, 125, 240, 145, 255, 0, false, false);
                    }
                    if (owned) {
                        if (auto* b = host.profile.FindBusiness(selProp->id)) {
                            std::string st = b->setupComplete
                                ? ("OPERATIONAL  ·  Supplies " + std::to_string(static_cast<int>(b->supplies)) +
                                   "%  ·  Stock " + std::to_string(static_cast<int>(b->stock)) +
                                   "%  ·  Safe " + FormatMoney(b->safeCash))
                                : "NEEDS SETUP MISSION (Walk inside to business terminal)";
                            DrawText2D(st, cardX - cardW * 0.45f, 0.602f, 0.26f, 245, 215, 95, 255, 0, false, false);
                        }
                    }
                } else {
                    DrawText2D("Includes walkable interior & personal spawn point.",
                               cardX - cardW * 0.45f, 0.520f, 0.27f, 215, 220, 232, 255, 0, false, false);
                }

                natives::DRAW_RECT(cardX, 0.775f, cardW - 0.040f, 0.062f,
                                   owned ? 35 : (canAfford ? ar : 75),
                                   owned ? 135 : (canAfford ? ag : 32),
                                   owned ? 195 : (canAfford ? ab : 36), 245);
                std::string btnTxt = owned
                    ? "OWNED  ·  PRESS TO SET GPS ROUTE"
                    : (canAfford ? ("BUY PROPERTY  ·  " + FormatMoney(p)) : ("INSUFFICIENT FUNDS  ·  " + FormatMoney(p)));
                DrawText2D(btnTxt, cardX, 0.758f, 0.35f, 255, 255, 255, 255, 1, true, false);
            }
        }

        // Bottom Status & Controls Bar
        natives::DRAW_RECT(0.50f, 0.892f, 0.86f, 0.048f, 10, 12, 18, 248);
        std::string countStr = "Item " + std::to_string(rowCount > 0 ? (selectedRow + 1) : 0) +
                               " / " + std::to_string(rowCount) +
                               "   |   Garage: " + std::to_string(host.profile.garage.size()) +
                               "   |   Properties: " + std::to_string(host.profile.ownedProperties.size());
        DrawText2D(countStr, 0.085f, 0.880f, 0.27f, 165, 205, 245, 255, 0, false, false);

        std::string hint = usingGamepad
            ? "LB/RB (or LT/RT): Switch Site   D-Pad: Browse/Color   A: Buy / GPS   B: Close"
            : "Q/E (or Tab): Switch Site   Arrows: Browse/Color   Enter: Buy / GPS   Backspace: Close";
        DrawText2D(hint, 0.915f, 0.880f, 0.26f, 210, 215, 225, 255, 0, false, true, 0.915f);
    }
};

} // namespace lso
