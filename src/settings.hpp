#pragma once

#include "shv_bridge.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace lso {

// Modular Feature Toggle Configuration stored in <GTA V Dir>/LSO_Data/settings.ini
// Editable both by hand in settings.ini AND live in-game under F6 -> Preferences!
class OfflineSettings {
public:
    bool requireBackend = true;
    bool enableCops = true;
    bool enableBusinessRaids = true;
    bool enableGangWars = true;
    bool enableFreemodeEvents = true;
    bool enableDlcTraffic = true;
    bool enableCutscenes = true;
    bool enablePhoneVoice = true;
    bool enableBossRoleChecks = true;
    bool enableMultiOwnership = true;
    bool enableHospitalFee = true;

    float businessProductionMult = 1.0f; // 0.5 .. 5.0
    float payoutMultiplier = 1.0f;       // 0.5 .. 5.0

    static OfflineSettings& Instance() {
        static OfflineSettings inst;
        return inst;
    }

    static std::string SettingsPath() {
        return DataDir() + "\\settings.ini";
    }

    static float ClampMult(float v) {
        if (v < 0.5f) return 0.5f;
        if (v > 5.0f) return 5.0f;
        return v;
    }

    void Save() const {
        EnsureDataDir();
        std::ofstream f(SettingsPath(), std::ios::trunc);
        if (!f.is_open()) return;
        f << "# Los Santos Offline — Feature Settings\n"
          << "# Set any toggle to 1 (ON) or 0 (OFF). Also editable live in-game under F6 -> Preferences.\n\n"
          << "require_backend=" << (requireBackend ? 1 : 0) << "\n"
          << "enable_cops=" << (enableCops ? 1 : 0) << "\n"
          << "enable_business_raids=" << (enableBusinessRaids ? 1 : 0) << "\n"
          << "enable_gang_wars=" << (enableGangWars ? 1 : 0) << "\n"
          << "enable_freemode_events=" << (enableFreemodeEvents ? 1 : 0) << "\n"
          << "enable_dlc_traffic=" << (enableDlcTraffic ? 1 : 0) << "\n"
          << "enable_cutscenes=" << (enableCutscenes ? 1 : 0) << "\n"
          << "enable_phone_voice=" << (enablePhoneVoice ? 1 : 0) << "\n"
          << "enable_boss_role_checks=" << (enableBossRoleChecks ? 1 : 0) << "\n"
          << "enable_multi_ownership=" << (enableMultiOwnership ? 1 : 0) << "\n"
          << "enable_hospital_fee=" << (enableHospitalFee ? 1 : 0) << "\n"
          << "business_production_mult=" << businessProductionMult << "\n"
          << "payout_multiplier=" << payoutMultiplier << "\n";
    }

    void Load() {
        std::ifstream f(SettingsPath());
        if (!f.is_open()) {
            Save();
            Log("Created default LSO_Data/settings.ini");
            return;
        }
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            try {
                if (k == "require_backend") requireBackend = (std::stoi(v) != 0);
                else if (k == "enable_cops") enableCops = (std::stoi(v) != 0);
                else if (k == "enable_business_raids") enableBusinessRaids = (std::stoi(v) != 0);
                else if (k == "enable_gang_wars") enableGangWars = (std::stoi(v) != 0);
                else if (k == "enable_freemode_events") enableFreemodeEvents = (std::stoi(v) != 0);
                else if (k == "enable_dlc_traffic") enableDlcTraffic = (std::stoi(v) != 0);
                else if (k == "enable_cutscenes") enableCutscenes = (std::stoi(v) != 0);
                else if (k == "enable_phone_voice") enablePhoneVoice = (std::stoi(v) != 0);
                else if (k == "enable_boss_role_checks") enableBossRoleChecks = (std::stoi(v) != 0);
                else if (k == "enable_multi_ownership") enableMultiOwnership = (std::stoi(v) != 0);
                else if (k == "enable_hospital_fee") enableHospitalFee = (std::stoi(v) != 0);
                else if (k == "business_production_mult") businessProductionMult = ClampMult(std::stof(v));
                else if (k == "payout_multiplier") payoutMultiplier = ClampMult(std::stof(v));
            } catch (...) {}
        }
        Log("Loaded settings.ini (cops=%d raids=%d gangs=%d events=%d traffic=%d cuts=%d voice=%d boss=%d multi=%d prod=%.1fx pay=%.1fx)",
            enableCops ? 1 : 0, enableBusinessRaids ? 1 : 0, enableGangWars ? 1 : 0,
            enableFreemodeEvents ? 1 : 0, enableDlcTraffic ? 1 : 0, enableCutscenes ? 1 : 0,
            enablePhoneVoice ? 1 : 0, enableBossRoleChecks ? 1 : 0, enableMultiOwnership ? 1 : 0,
            businessProductionMult, payoutMultiplier);
    }
};

} // namespace lso
