#pragma once

#include "shv_bridge.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace lso {

struct Appearance {
    bool female = false;
    int shapeFirst = 0;   // Mother (0..45)
    int shapeSecond = 21; // Father (0..45)
    int skinFirst = 0;
    int skinSecond = 21;
    float shapeMix = 0.5f;
    float skinMix = 0.5f;
    int hairDrawable = 2;
    int hairColor = 1;
    int hairHighlight = 1;
    int eyeColor = 2;
    // 12 GTA ped components: 0=Head,1=Mask,2=Hair,3=Torso,4=Legs,5=Bag,6=Shoes,7=Acc,8=Undershirt,9=Armor,10=Decals,11=Top
    std::array<int, 12> compDrawable = {0, 0, 2, 0, 1, 0, 1, 0, 15, 0, 0, 1};
    std::array<int, 12> compTexture  = {0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0};
};

struct GarageVehicle {
    std::string label;
    Hash modelHash = 0;
    std::string plate = "46EEK572";
    int primaryColor = 0;
    int secondaryColor = 0;
    int engineMod = -1;
    int brakesMod = -1;
    int transMod = -1;
    int armorMod = -1;
    bool turbo = false;
    bool insured = true;
};

struct BusinessState {
    std::string id;        // e.g. "bunker_chumash", "nightclub_vinewood"
    bool owned = false;
    float supplies = 0.0f; // 0..100
    float stock = 0.0f;    // 0..100
    int64_t safeCash = 0;  // Passive cash waiting in safe
    int upgradeLevel = 0;  // 0..2
    bool setupComplete = false; // Must complete Business Setup Mission before operating
};

struct PlayerProfile {
    // Local persistent profile identifier
    std::string playerId;
    std::string displayName = "Los Santos Citizen";

    int64_t cash = 25000;
    int64_t bank = 250000;
    int64_t rp = 0;
    int rank = 1;

    std::string spawnPropertyId = "apt_del_perro";
    std::vector<std::string> ownedProperties = {"apt_del_perro"};
    std::vector<BusinessState> businesses;
    std::vector<GarageVehicle> garage;
    std::vector<std::string> seenCutscenes;
    Appearance appearance;

    bool HasSeenCutscene(const std::string& name) const {
        for (const auto& s : seenCutscenes) if (s == name) return true;
        return false;
    }

    void MarkCutsceneSeen(const std::string& name) {
        if (!HasSeenCutscene(name)) seenCutscenes.push_back(name);
    }

    int contractsCompleted = 0;
    int64_t totalEarned = 0;
    bool characterCreated = false;

    // Authentic Boss Registration state ("NONE", "CEO", "MC") — user chooses freely via Interaction Menu!
    std::string orgRole = "NONE";
    std::string ceoName = "SecuroServ Org";
    std::string mcName  = "Lost Angels MC";

    bool IsCeo() const { return orgRole == "CEO"; }
    bool IsMcPresident() const { return orgRole == "MC"; }
    bool IsBoss() const { return IsCeo() || IsMcPresident(); }

    // Authentic GTA Online Boss requirement check per business type:
    //   CEO Offices / Agency / Garment Factory -> CEO required
    //   MC Drug Houses (mc_*)                  -> MC President required
    //   Nightclubs / Bunkers / Hangars / etc.  -> Either CEO or MC President
    bool CanOperateBusinessType(const std::string& bizType, std::string& requiredRoleOut) const {
        if (bizType == "office" || bizType == "agency" || bizType == "garment") {
            if (!IsCeo()) {
                requiredRoleOut = "SecuroServ CEO";
                return false;
            }
            return true;
        }
        if (bizType.rfind("mc_", 0) == 0) {
            if (!IsMcPresident()) {
                requiredRoleOut = "Motorcycle Club President";
                return false;
            }
            return true;
        }
        if (!IsBoss()) {
            requiredRoleOut = "CEO or MC President";
            return false;
        }
        return true;
    }

    // Exact GTA Online cumulative RP thresholds (freemode.c:167278-167594 func_2140)
    static int64_t RpThresholdForRank(int rank) {
        static constexpr int64_t kExact[100] = {
            0,
            0,       800,     2100,    3800,    6100,    9500,    12500,   16000,   19800,   24000,
            28500,   33400,   38700,   44200,   50200,   56400,   63000,   69900,   77100,   84700,
            92500,   100700,  109200,  118000,  127100,  136500,  146200,  156200,  166500,  177100,
            188000,  199200,  210700,  222400,  234500,  246800,  259400,  272300,  285500,  299000,
            312700,  326800,  341000,  355600,  370500,  385600,  401000,  416600,  432600,  448800,
            465200,  482000,  499000,  516300,  533800,  551600,  569600,  588000,  606500,  625400,
            644500,  663800,  683400,  703300,  723400,  743800,  764500,  785400,  806500,  827900,
            849600,  871500,  893600,  916000,  938700,  961600,  984700,  1008100, 1031800, 1055700,
            1079800, 1104200, 1128800, 1153700, 1178800, 1204200, 1229800, 1255600, 1281700, 1308100,
            1334600, 1361400, 1388500, 1415800, 1443300, 1471100, 1499100, 1527300, 1555800
        };
        if (rank <= 1) return 0;
        if (rank > 8000) rank = 8000;
        if (rank < 100) return kExact[rank];
        int64_t v0 = rank - 99;
        int64_t v1 = (v0 * v0 + 1) / 2;
        return 1555800 + v0 * 28500 + v1 * 50;
    }

    static int ComputeRankFromRP(int64_t totalRp) {
        if (totalRp < 800) return 1;
        int lo = 1, hi = 8000;
        while (lo < hi) {
            int mid = lo + (hi - lo + 1) / 2;
            if (RpThresholdForRank(mid) <= totalRp) lo = mid;
            else hi = mid - 1;
        }
        return lo;
    }

    static int MaxHealthForRank(int rank) {
        if (rank >= 99) return 328;
        if (rank >= 79) return 310;
        if (rank >= 59) return 292;
        if (rank >= 39) return 274;
        if (rank >= 19) return 256;
        return 238;
    }

    bool OwnsProperty(const std::string& id) const {
        for (const auto& p : ownedProperties) {
            if (p == id) return true;
        }
        return false;
    }

    BusinessState* FindBusiness(const std::string& id) {
        for (auto& b : businesses) {
            if (b.id == id) return &b;
        }
        return nullptr;
    }
};

// Simple, dependency-free atomic key-value/section serializer for LSO_Data/profile.ini
// (Human-readable, zero external dependencies, atomic rename so crashes never corrupt saves)
class ProfileStore {
public:
    static std::string GeneratePlayerId() {
        std::random_device rd;
        std::mt19937_64 gen(rd() ^ static_cast<uint64_t>(GetTickCount64()));
        std::uniform_int_distribution<uint64_t> dist;
        std::ostringstream oss;
        oss << "lso-" << std::hex << std::setfill('0')
            << std::setw(16) << dist(gen)
            << std::setw(16) << dist(gen);
        return oss.str();
    }

    static std::string ProfilePath() {
        return DataDir() + "\\profile.lso";
    }

    static void InitDefaults(PlayerProfile& p) {
        if (p.playerId.empty()) p.playerId = GeneratePlayerId();
        if (p.ownedProperties.empty()) p.ownedProperties.push_back("apt_del_perro");
        if (p.businesses.empty()) {
            p.businesses.push_back({"bunker_chumash", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"nightclub_vinewood", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"office_mazebank", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"agency_hawick", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"hangar_lsia", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"garment_factory", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"mc_cocaine", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"mc_meth", false, 0.0f, 0.0f, 0, 0, false});
            p.businesses.push_back({"mc_weed", false, 0.0f, 0.0f, 0, 0, false});
        }
        if (p.garage.empty()) {
            // Give a classic Online starter car (Elegy RH8)
            GarageVehicle starter;
            starter.label = "Elegy RH8";
            starter.modelHash = Joaat("elegy2");
            starter.plate = "46EEK572";
            starter.primaryColor = 27;   // Red
            starter.secondaryColor = 0;  // Black
            p.garage.push_back(starter);
        }
    }

    static bool Save(const PlayerProfile& p) {
        EnsureDataDir();
        std::string tmpPath = ProfilePath() + ".tmp";
        std::ofstream f(tmpPath, std::ios::trunc);
        if (!f.is_open()) {
            Log("ERROR: Could not open %s for writing", tmpPath.c_str());
            return false;
        }

        f << "version=1\n";
        f << "playerId=" << p.playerId << "\n";
        f << "displayName=" << p.displayName << "\n";
        f << "cash=" << p.cash << "\n";
        f << "bank=" << p.bank << "\n";
        f << "rp=" << p.rp << "\n";
        f << "rank=" << p.rank << "\n";
        f << "spawnPropertyId=" << p.spawnPropertyId << "\n";
        f << "contractsCompleted=" << p.contractsCompleted << "\n";
        f << "totalEarned=" << p.totalEarned << "\n";
        f << "characterCreated=" << (p.characterCreated ? 1 : 0) << "\n";
        f << "orgRole=" << p.orgRole << "\n";
        f << "ceoName=" << p.ceoName << "\n";
        f << "mcName=" << p.mcName << "\n";

        // Appearance
        const auto& a = p.appearance;
        f << "app.female=" << (a.female ? 1 : 0) << "\n";
        f << "app.shapeFirst=" << a.shapeFirst << "\n";
        f << "app.shapeSecond=" << a.shapeSecond << "\n";
        f << "app.skinFirst=" << a.skinFirst << "\n";
        f << "app.skinSecond=" << a.skinSecond << "\n";
        f << "app.shapeMix=" << a.shapeMix << "\n";
        f << "app.skinMix=" << a.skinMix << "\n";
        f << "app.hairDrawable=" << a.hairDrawable << "\n";
        f << "app.hairColor=" << a.hairColor << "\n";
        f << "app.hairHighlight=" << a.hairHighlight << "\n";
        f << "app.eyeColor=" << a.eyeColor << "\n";
        for (int i = 0; i < 12; ++i) {
            f << "app.comp." << i << "=" << a.compDrawable[i] << "," << a.compTexture[i] << "\n";
        }

        // Owned properties
        f << "properties=";
        for (size_t i = 0; i < p.ownedProperties.size(); ++i) {
            if (i) f << ",";
            f << p.ownedProperties[i];
        }
        f << "\n";

        // Seen Rockstar GTA Online cutscenes
        f << "seenCutscenes=";
        for (size_t i = 0; i < p.seenCutscenes.size(); ++i) {
            if (i) f << ",";
            f << p.seenCutscenes[i];
        }
        f << "\n";

        // Businesses
        for (const auto& b : p.businesses) {
            f << "business=" << b.id << "|" << (b.owned ? 1 : 0) << "|"
              << b.supplies << "|" << b.stock << "|" << b.safeCash << "|" << b.upgradeLevel
              << "|" << (b.setupComplete ? 1 : 0) << "\n";
        }

        // Garage vehicles (mod-agnostic JOAAT hash)
        for (const auto& v : p.garage) {
            f << "vehicle=" << v.label << "|" << v.modelHash << "|" << v.plate << "|"
              << v.primaryColor << "|" << v.secondaryColor << "|"
              << v.engineMod << "|" << v.brakesMod << "|" << v.transMod << "|"
              << v.armorMod << "|" << (v.turbo ? 1 : 0) << "|" << (v.insured ? 1 : 0) << "\n";
        }

        f.flush();
        f.close();
        MoveFileExA(tmpPath.c_str(), ProfilePath().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        return true;
    }

    static bool Load(PlayerProfile& p) {
        std::ifstream f(ProfilePath());
        if (!f.is_open()) {
            InitDefaults(p);
            Save(p);
            Log("Created new portable profile: %s", p.playerId.c_str());
            return true;
        }

        p.ownedProperties.clear();
        p.businesses.clear();
        p.garage.clear();
        p.seenCutscenes.clear();

        auto split = [](const std::string& s, char delim) {
            std::vector<std::string> out;
            std::stringstream ss(s);
            std::string item;
            while (std::getline(ss, item, delim)) out.push_back(item);
            return out;
        };

        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            try {
                if (k == "playerId") p.playerId = v;
                else if (k == "displayName") p.displayName = v;
                else if (k == "cash") p.cash = std::stoll(v);
                else if (k == "bank") p.bank = std::stoll(v);
                else if (k == "rp") p.rp = std::stoll(v);
                else if (k == "rank") p.rank = std::stoi(v);
                else if (k == "spawnPropertyId") p.spawnPropertyId = v;
                else if (k == "contractsCompleted") p.contractsCompleted = std::stoi(v);
                else if (k == "totalEarned") p.totalEarned = std::stoll(v);
                else if (k == "characterCreated") p.characterCreated = (std::stoi(v) != 0);
                else if (k == "orgRole") p.orgRole = (v == "CEO" || v == "MC") ? v : "NONE";
                else if (k == "ceoName" && !v.empty()) p.ceoName = v;
                else if (k == "mcName" && !v.empty()) p.mcName = v;
                else if (k == "app.female") p.appearance.female = (std::stoi(v) != 0);
                else if (k == "app.shapeFirst") p.appearance.shapeFirst = std::stoi(v);
                else if (k == "app.shapeSecond") p.appearance.shapeSecond = std::stoi(v);
                else if (k == "app.skinFirst") p.appearance.skinFirst = std::stoi(v);
                else if (k == "app.skinSecond") p.appearance.skinSecond = std::stoi(v);
                else if (k == "app.shapeMix") p.appearance.shapeMix = std::stof(v);
                else if (k == "app.skinMix") p.appearance.skinMix = std::stof(v);
                else if (k == "app.hairDrawable") p.appearance.hairDrawable = std::stoi(v);
                else if (k == "app.hairColor") p.appearance.hairColor = std::stoi(v);
                else if (k == "app.hairHighlight") p.appearance.hairHighlight = std::stoi(v);
                else if (k == "app.eyeColor") p.appearance.eyeColor = std::stoi(v);
                else if (k.rfind("app.comp.", 0) == 0) {
                    int idx = std::stoi(k.substr(9));
                    auto parts = split(v, ',');
                    if (idx >= 0 && idx < 12 && parts.size() >= 2) {
                        p.appearance.compDrawable[idx] = std::stoi(parts[0]);
                        p.appearance.compTexture[idx] = std::stoi(parts[1]);
                    }
                } else if (k == "properties") {
                    for (const auto& pid : split(v, ',')) {
                        if (!pid.empty()) p.ownedProperties.push_back(pid);
                    }
                } else if (k == "seenCutscenes") {
                    for (const auto& cs : split(v, ',')) {
                        if (!cs.empty()) p.seenCutscenes.push_back(cs);
                    }
                } else if (k == "business") {
                    auto parts = split(v, '|');
                    if (parts.size() >= 6) {
                        BusinessState b;
                        b.id = parts[0];
                        b.owned = (std::stoi(parts[1]) != 0);
                        b.supplies = std::stof(parts[2]);
                        b.stock = std::stof(parts[3]);
                        b.safeCash = std::stoll(parts[4]);
                        b.upgradeLevel = std::stoi(parts[5]);
                        b.setupComplete = (parts.size() >= 7) ? (std::stoi(parts[6]) != 0) : false;
                        p.businesses.push_back(b);
                    }
                } else if (k == "vehicle") {
                    auto parts = split(v, '|');
                    if (parts.size() >= 10) {
                        GarageVehicle gv;
                        gv.label = parts[0];
                        gv.modelHash = static_cast<Hash>(std::stoul(parts[1]));
                        gv.plate = parts[2];
                        gv.primaryColor = std::stoi(parts[3]);
                        gv.secondaryColor = std::stoi(parts[4]);
                        gv.engineMod = std::stoi(parts[5]);
                        gv.brakesMod = std::stoi(parts[6]);
                        gv.transMod = std::stoi(parts[7]);
                        gv.armorMod = std::stoi(parts[8]);
                        gv.turbo = (std::stoi(parts[9]) != 0);
                        gv.insured = (parts.size() >= 11) ? (std::stoi(parts[10]) != 0) : true;
                        p.garage.push_back(gv);
                    }
                }
            } catch (...) {
                // Ignore malformed individual field
            }
        }

        InitDefaults(p);
        p.rank = PlayerProfile::ComputeRankFromRP(p.rp);
        Log("Loaded portable profile %s (Rank %d, Cash $%lld, Bank $%lld, Garage %zu)",
            p.playerId.c_str(), p.rank, (long long)p.cash, (long long)p.bank, p.garage.size());
        return true;
    }
};

} // namespace lso
