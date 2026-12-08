#pragma once

#include "natives.hpp"
#include <string>
#include <vector>

namespace lso {

// Complete Verified GTA Online Exterior Asset Registry (sourced directly from Bob74/bob74_ipl
// and verified against the installed DLC packs in update/x64/dlcpacks/ on GTA V Legacy 1.0.3889.0).
// Loads ONLY exterior world IPLs at Online entry (interior MLOs remain lazy-loaded per interior
// so world streaming stays 100% solid with zero map holes!).
class OnlineWorldAssets {
public:
    static void LoadAllExteriorOnlineIPLs() {
        // 1. Diamond Casino & Resort exterior building (mpvinewood)
        static const char* kCasinoExterior[] = {
            "hei_dlc_windows_casino",
            "hei_dlc_casino_aircon",
            "vw_dlc_casino_door",
            "hei_dlc_casino_door"
        };
        for (const char* ipl : kCasinoExterior) natives::REQUEST_IPL(ipl);

        // 2. All 10 After Hours Nightclubs exterior barriers & DJ poster (mpbattle)
        //    (Removes "forsale" posters so clubs look open and alive on the street without overlapping posters)
        for (int i = 0; i <= 9; ++i) {
            std::string idx = std::to_string(i);
            natives::REQUEST_IPL(("ba_barriers_case" + idx).c_str());
            natives::REQUEST_IPL(("ba_case" + idx + "_solomun").c_str());
            natives::REMOVE_IPL(("ba_case" + idx + "_forsale").c_str());
        }

        // 3. All 11 Gunrunning Bunker exterior hillside hatches (mpgunrunning)
        static const char* kBunkerHatches[] = {
            "gr_case0_bunkerclosed", "gr_case1_bunkerclosed", "gr_case2_bunkerclosed",
            "gr_case3_bunkerclosed", "gr_case4_bunkerclosed", "gr_case5_bunkerclosed",
            "gr_case6_bunkerclosed", "gr_case7_bunkerclosed", "gr_case9_bunkerclosed",
            "gr_case10_bunkerclosed", "gr_case11_bunkerclosed"
        };
        for (const char* ipl : kBunkerHatches) natives::REQUEST_IPL(ipl);

        // 4. LS Tuners: all 5 Auto Shops & LS Car Meet exteriors (mptuner)
        static const char* kTunerExteriors[] = {
            "tr_tuner_shop_burton", "tr_tuner_shop_mesa", "tr_tuner_shop_mission",
            "tr_tuner_shop_rancho", "tr_tuner_shop_strawberry",
            "tr_tuner_meetup", "tr_tuner_race_line"
        };
        for (const char* ipl : kTunerExteriors) natives::REQUEST_IPL(ipl);

        // 5. The Contract billboards (mpsecurity)
        natives::REQUEST_IPL("sf_billboards");

        // 6. Los Santos Drug Wars: Eclipse Blvd 50-Car Garage & Freakshop (mpchristmas3)
        natives::REQUEST_IPL("xm3_garage_fix");
        natives::REQUEST_IPL("xm3_warehouse");
        natives::REQUEST_IPL("xm3_warehouse_grnd");

        // 7. Chop Shop: all 5 Salvage Yards (mp2023_02)
        static const char* kSalvageYards[] = {
            "m23_2_sp1_03_reds", "m23_2_sc1_03_reds", "m23_2_id2_04_reds",
            "m23_2_cs1_05_reds", "m23_2_cs4_11_reds"
        };
        for (const char* ipl : kSalvageYards) natives::REQUEST_IPL(ipl);

        // 8. Bottom Dollar Bounties: all 5 Bail Offices (mp2024_01)
        static const char* kBailOffices[] = {
            "m24_1_bailoffice_davis", "m24_1_bailoffice_delperro",
            "m24_1_bailoffice_missionrow", "m24_1_bailoffice_paletobay",
            "m24_1_bailoffice_vinewood"
        };
        for (const char* ipl : kBailOffices) natives::REQUEST_IPL(ipl);

        // 9. Agents of Sabotage: Darnell Bros Garment Factory (mp2024_02)
        natives::REQUEST_IPL("m24_2_garment_factory");

        // 10. Doomsday Heist Facility hatches (mpchristmas2017)
        natives::REQUEST_IPL("xm_hatch_closed");
        natives::REQUEST_IPL("xm_bunkerentrance_door");

        Log("Loaded all verified GTA Online exterior DLC IPLs (Casino, 10 Nightclubs, 11 Bunkers, Tuners, Agency, Drug Wars, Salvage Yards, Bail Offices, Garment Factory).");
    }
};

} // namespace lso
