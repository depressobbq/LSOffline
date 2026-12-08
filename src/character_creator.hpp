#pragma once

#include "backend_client.hpp"
#include "menu.hpp"
#include "natives.hpp"
#include "session_host.hpp"
#include "world_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace lso {

// Authentic GTA Online LSPD Police Lineup / Mugshot Room Character Creator!
// Uses the real in-game LSPD Mugshot Room interior (402.93, -996.71, -99.00),
// real `prop_police_id_board` mugshot slate prop attached to hand bone 28422,
// real `mp_character_creation@customise@male_a` / `female_a` loop animations,
// dynamic Full-Body & Close-Up Face studio cameras, and mugshot shutter flash on confirm.
class PoliceLineupCreator {
public:
    bool active = false;
    bool zoomFace = false;
    bool takingMugshot = false;
    DWORD mugshotFlashStartMs = 0;
    DWORD openedAtMs = 0;
    DWORD lastRepeatMs = 0;
    int selectedRow = 0;
    int outfitPresetIdx = 0;
    int facialHairIdx = -1; // -1 = None, 0..28

    int studioCam = 0;
    int mugshotBoardProp = 0;
    Interior mugshotInterior = 0;
    bool animPlaying = false;

    static constexpr float kStandX = 402.9378f;
    static constexpr float kStandY = -996.7156f;
    // SET_ENTITY_COORDS places the ped's FEET at z; the LSPD Mugshot Room floor is -100.0002 (NOT -99.0002!)
    static constexpr float kStandZ = -100.0002f;
    static constexpr float kStandH = 180.0f;

    struct OutfitPreset {
        const char* name;
        int topM, topTexM, underM, torsoM, legsM, shoesM;
        int topF, topTexF, underF, torsoF, legsF, shoesF;
    };

    static const std::vector<OutfitPreset>& Outfits() {
        static const std::vector<OutfitPreset> kOutfits = {
            {"Street Casual",    1,  0, 15,  0,  1,  1,   2, 0, 14,  2,  0,  1},
            {"Leather Biker",   37,  0, 15,  1,  4, 24,  34, 0, 14,  3,  4, 24},
            {"Executive Suit",  10,  0, 31,  4, 10, 10,   7, 0, 38,  6,  6,  6},
            {"Tactical Ops",    50,  0, 15, 17, 31, 25,  43, 0, 14, 18, 30, 25},
            {"Vinewood Night",  26,  0, 15,  0, 24, 10,  27, 0, 14,  0, 23,  6},
            {"Hoodie & Jeans",  57,  0, 15,  1,  1,  7,  50, 0, 14,  1,  1,  3}
        };
        return kOutfits;
    }

    static const char* AnimDict(bool female) {
        return female ? "mp_character_creation@customise@female_a"
                      : "mp_character_creation@customise@male_a";
    }

    void ApplyOutfitPreset(Appearance& app, int idx) {
        const auto& o = Outfits()[idx % Outfits().size()];
        if (!app.female) {
            app.compDrawable[11] = o.topM;   app.compTexture[11] = o.topTexM;
            app.compDrawable[8]  = o.underM; app.compTexture[8]  = 0;
            app.compDrawable[3]  = o.torsoM; app.compTexture[3]  = 0;
            app.compDrawable[4]  = o.legsM;  app.compTexture[4]  = 0;
            app.compDrawable[6]  = o.shoesM; app.compTexture[6]  = 0;
        } else {
            app.compDrawable[11] = o.topF;   app.compTexture[11] = o.topTexF;
            app.compDrawable[8]  = o.underF; app.compTexture[8]  = 0;
            app.compDrawable[3]  = o.torsoF; app.compTexture[3]  = 0;
            app.compDrawable[4]  = o.legsF;  app.compTexture[4]  = 0;
            app.compDrawable[6]  = o.shoesF; app.compTexture[6]  = 0;
        }
    }

    void AttachMugshotBoard(Ped ped, bool female) {
        if (mugshotBoardProp != 0 && natives::DOES_ENTITY_EXIST(mugshotBoardProp)) {
            natives::DELETE_OBJECT(&mugshotBoardProp);
            mugshotBoardProp = 0;
        }

        // Attach authentic LSPD Mugshot Board (`prop_police_id_board`) to hand bone 28422
        Hash boardHash = Joaat("prop_police_id_board");
        if (natives::LoadModel(boardHash, 2000)) {
            mugshotBoardProp = natives::CREATE_OBJECT(boardHash, kStandX, kStandY, kStandZ, FALSE, TRUE, FALSE);
            natives::SET_MODEL_AS_NO_LONGER_NEEDED(boardHash);
            if (mugshotBoardProp != 0 && natives::DOES_ENTITY_EXIST(mugshotBoardProp)) {
                int boneIdx = natives::GET_PED_BONE_INDEX(ped, 28422); // PH_R_Hand
                natives::ATTACH_ENTITY_TO_ENTITY(mugshotBoardProp, ped, boneIdx,
                                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                 TRUE, TRUE, FALSE, FALSE, 2, TRUE);
            }
        }

        // Play authentic Rockstar character-creator holding loop animation
        const char* dict = AnimDict(female);
        natives::REQUEST_ANIM_DICT(dict);
        uint64_t t0 = GetTickCount64();
        while (!natives::HAS_ANIM_DICT_LOADED(dict) && (GetTickCount64() - t0) < 1500) {
            Wait(10);
        }
        if (natives::HAS_ANIM_DICT_LOADED(dict)) {
            natives::TASK_PLAY_ANIM(ped, dict, "loop", 8.0f, -8.0f, -1, 1, 0.0f, FALSE, FALSE, FALSE);
            animPlaying = true;
        }
    }

    void UpdateStudioCamera() {
        natives::DESTROY_ALL_CAMS(TRUE);
        if (zoomFace) {
            // Tight mugshot face close-up aligned to ped standing on floor z = -100.00
            studioCam = natives::CREATE_CAM_WITH_PARAMS("DEFAULT_SCRIPTED_CAMERA",
                                                        402.62f, -998.05f, -98.48f,
                                                        0.0f, 0.0f, 0.0f, 34.0f, TRUE, 2);
            natives::POINT_CAM_AT_COORD(studioCam, 402.85f, -996.70f, -98.48f);
        } else {
            // Full LSPD lineup shot showing height chart behind player + mugshot slate
            studioCam = natives::CREATE_CAM_WITH_PARAMS("DEFAULT_SCRIPTED_CAMERA",
                                                        402.45f, -999.55f, -98.85f,
                                                        0.0f, 0.0f, 0.0f, 38.0f, TRUE, 2);
            natives::POINT_CAM_AT_COORD(studioCam, 402.72f, -996.70f, -99.05f);
        }
        natives::SET_CAM_ACTIVE(studioCam, TRUE);
        natives::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE);
    }

    void EnterCreator(SessionHost& host, WorldState& world) {
        if (active) return;
        ScopedBlockingWork blockingGuard;
        Log("Opening LSPD Police Lineup Character Creator...");

        natives::DO_SCREEN_FADE_OUT(300);
        uint64_t t0 = GetTickCount64();
        while (!natives::IS_SCREEN_FADED_OUT() && (GetTickCount64() - t0) < 800) {
            Wait(0);
        }

        // Pin LSPD Mugshot Room interior BEFORE teleporting player inside!
        mugshotInterior = natives::GET_INTERIOR_AT_COORDS(404.834f, -997.838f, -98.841f);
        if (mugshotInterior != 0) {
            natives::PIN_INTERIOR_IN_MEMORY(mugshotInterior);
            natives::CAP_INTERIOR(mugshotInterior, FALSE);
            uint64_t i0 = GetTickCount64();
            while (!natives::IS_INTERIOR_READY(mugshotInterior) && (GetTickCount64() - i0) < 1500) {
                Wait(20);
            }
        }

        world.SwitchToFreemodePed(host.profile.appearance);
        Ped ped = natives::PLAYER_PED_ID();
        natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
        natives::FREEZE_ENTITY_POSITION(ped, TRUE);
        natives::REQUEST_COLLISION_AT_COORD(kStandX, kStandY, kStandZ);
        natives::SET_ENTITY_COORDS(ped, kStandX, kStandY, kStandZ, FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, kStandH);
        natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), FALSE, 0);

        uint64_t c0 = GetTickCount64();
        while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (GetTickCount64() - c0) < 1200) {
            natives::REQUEST_COLLISION_AT_COORD(kStandX, kStandY, kStandZ);
            Wait(20);
        }

        natives::SET_ENTITY_COORDS(ped, kStandX, kStandY, kStandZ, FALSE, FALSE, FALSE, TRUE);
        natives::SET_ENTITY_HEADING(ped, kStandH);
        natives::REMOVE_ALL_PED_WEAPONS(ped, TRUE);
        AttachMugshotBoard(ped, host.profile.appearance.female);

        selectedRow = 0;
        zoomFace = false;
        takingMugshot = false;
        openedAtMs = natives::GET_GAME_TIMER();
        active = true;

        auto& inp = InputState::Instance();
        inp.browserOpen.store(true); // Reuse keyboard nav routing cleanly
        inp.ClearNavKeys();

        UpdateStudioCamera();
        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::DO_SCREEN_FADE_IN(450);

        BackendClient::Instance().Script("maintransition", "CHAR_CREATOR_OPEN", "OK", "LSPD Mugshot Room");
    }

    void FinishAndDeploy(SessionHost& host, WorldState& world) {
        ScopedBlockingWork blockingGuard;
        Log("Completing Police Lineup Character Creator & deploying to Los Santos...");

        host.profile.characterCreated = true;
        host.dirty = true;
        host.SaveNow();

        natives::DO_SCREEN_FADE_OUT(450);
        uint64_t t0 = GetTickCount64();
        while (!natives::IS_SCREEN_FADED_OUT() && (GetTickCount64() - t0) < 900) {
            Wait(0);
        }

        if (mugshotBoardProp != 0 && natives::DOES_ENTITY_EXIST(mugshotBoardProp)) {
            natives::DELETE_OBJECT(&mugshotBoardProp);
            mugshotBoardProp = 0;
        }
        natives::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);
        natives::DESTROY_ALL_CAMS(TRUE);
        studioCam = 0;

        if (mugshotInterior != 0) {
            natives::UNPIN_INTERIOR(mugshotInterior);
            mugshotInterior = 0;
        }

        Ped ped = natives::PLAYER_PED_ID();
        natives::CLEAR_PED_TASKS_IMMEDIATELY(ped);
        natives::FREEZE_ENTITY_POSITION(ped, FALSE);
        natives::SET_PLAYER_CONTROL(natives::PLAYER_ID(), TRUE, 0);
        world.ApplyAppearance(ped, host.profile.appearance);
        if (facialHairIdx >= 0 && !host.profile.appearance.female) {
            natives::SET_PED_HEAD_OVERLAY(ped, 1, facialHairIdx, 1.0f);
            natives::SET_PED_HEAD_OVERLAY_COLOR(ped, 1, 1, host.profile.appearance.hairColor, host.profile.appearance.hairColor);
        }
        world.GiveStarterLoadout(ped);

        const PropertyDef* spawnProp = FindPropertyDef(host.profile.spawnPropertyId);
        if (!spawnProp) spawnProp = FindPropertyDef("apt_del_perro");
        if (spawnProp) {
            natives::REQUEST_COLLISION_AT_COORD(spawnProp->exteriorPos.x, spawnProp->exteriorPos.y, spawnProp->exteriorPos.z);
            natives::SET_ENTITY_COORDS(ped, spawnProp->exteriorPos.x, spawnProp->exteriorPos.y,
                                       spawnProp->exteriorPos.z, FALSE, FALSE, FALSE, TRUE);
            natives::SET_ENTITY_HEADING(ped, spawnProp->exteriorHeading);
            uint64_t c0 = GetTickCount64();
            while (!natives::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) && (GetTickCount64() - c0) < 1500) {
                natives::REQUEST_COLLISION_AT_COORD(spawnProp->exteriorPos.x, spawnProp->exteriorPos.y, spawnProp->exteriorPos.z);
                Wait(20);
            }
        }
        world.RestoreStreamingFocus();

        active = false;
        takingMugshot = false;
        animPlaying = false;

        auto& inp = InputState::Instance();
        inp.browserOpen.store(false);
        inp.ClearNavKeys();

        if (natives::IS_NEW_LOAD_SCENE_ACTIVE()) natives::NEW_LOAD_SCENE_STOP();
        natives::DO_SCREEN_FADE_IN(500);
        natives::Notify("~g~Mugshot Saved!~s~ Welcome to ~b~Los Santos Offline~s~.");
        BackendClient::Instance().Script("maintransition", "CHAR_CREATOR_DONE", "OK", "Deployed to Los Santos");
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

    void Tick(SessionHost& host, WorldState& world) {
        if (!active) return;

        DWORD now = natives::GET_GAME_TIMER();

        // Disable gameplay controls while in the mugshot lineup room
        static const int kBlock[] = {
            1, 2, 19, 21, 22, 23, 24, 25, 27, 30, 31, 37, 38, 44, 45, 51,
            172, 173, 174, 175, 176, 177, 199, 200, 201, 202, 205, 206
        };
        for (int c : kBlock) {
            natives::DISABLE_CONTROL_ACTION(0, c, TRUE);
            natives::DISABLE_CONTROL_ACTION(2, c, TRUE);
        }

        // Camera flash animation right before leaving mugshot room!
        if (takingMugshot) {
            DWORD elapsed = now - mugshotFlashStartMs;
            int alpha = (elapsed < 450) ? static_cast<int>(255 * (1.0f - elapsed / 450.0f)) : 0;
            if (alpha > 0) {
                natives::DRAW_RECT(0.5f, 0.5f, 1.0f, 1.0f, 255, 255, 255, alpha);
            }
            if (elapsed >= 650) {
                FinishAndDeploy(host, world);
            }
            return;
        }

        auto& inp = InputState::Instance();
        bool usingGamepad = (natives::IS_USING_KEYBOARD_AND_MOUSE(2) == FALSE);

        bool navUp    = inp.Consume(inp.keyUp)    || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 172) != FALSE);
        bool navDown  = inp.Consume(inp.keyDown)  || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 173) != FALSE);
        bool navLeft  = inp.Consume(inp.keyLeft)  || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 174) != FALSE);
        bool navRight = inp.Consume(inp.keyRight) || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 175) != FALSE);
        bool accept   = inp.Consume(inp.keyEnter) || (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 176) != FALSE) ||
                        (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 201) != FALSE);
        bool toggleCam = inp.Consume(inp.keyTabNext) || inp.Consume(inp.keyTabPrev) ||
                         (usingGamepad && ((natives::IS_DISABLED_CONTROL_JUST_PRESSED(0, 22) != FALSE) ||
                                           (natives::IS_DISABLED_CONTROL_JUST_PRESSED(2, 206) != FALSE)));

        if ((now - lastRepeatMs) >= 130) {
            if (natives::IS_DISABLED_CONTROL_PRESSED(2, 172)) { navUp = true; lastRepeatMs = now; }
            else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 173)) { navDown = true; lastRepeatMs = now; }
            else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 174)) { navLeft = true; lastRepeatMs = now; }
            else if (natives::IS_DISABLED_CONTROL_PRESSED(2, 175)) { navRight = true; lastRepeatMs = now; }
        }
        if (navUp || navDown || navLeft || navRight) lastRepeatMs = now;

        if ((now - openedAtMs) < 350) { accept = false; }

        if (toggleCam) {
            zoomFace = !zoomFace;
            UpdateStudioCamera();
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
        }

        static constexpr int kRowCount = 12;
        if (navUp) {
            selectedRow = (selectedRow - 1 + kRowCount) % kRowCount;
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            bool wantFace = (selectedRow >= 1 && selectedRow <= 8);
            if (wantFace != zoomFace) { zoomFace = wantFace; UpdateStudioCamera(); }
        }
        if (navDown) {
            selectedRow = (selectedRow + 1) % kRowCount;
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            bool wantFace = (selectedRow >= 1 && selectedRow <= 8);
            if (wantFace != zoomFace) { zoomFace = wantFace; UpdateStudioCamera(); }
        }

        auto& app = host.profile.appearance;
        Ped ped = natives::PLAYER_PED_ID();

        auto reapplyPed = [&](bool swappedModel) {
            if (swappedModel) {
                world.SwitchToFreemodePed(app);
                ped = natives::PLAYER_PED_ID();
                natives::FREEZE_ENTITY_POSITION(ped, TRUE);
                natives::SET_ENTITY_COORDS(ped, kStandX, kStandY, kStandZ, FALSE, FALSE, FALSE, TRUE);
                natives::SET_ENTITY_HEADING(ped, kStandH);
                natives::REMOVE_ALL_PED_WEAPONS(ped, TRUE);
                AttachMugshotBoard(ped, app.female);
            } else {
                world.ApplyAppearance(ped, app);
            }
            if (!app.female && facialHairIdx >= 0) {
                natives::SET_PED_HEAD_OVERLAY(ped, 1, facialHairIdx, 1.0f);
                natives::SET_PED_HEAD_OVERLAY_COLOR(ped, 1, 1, app.hairColor, app.hairColor);
            } else {
                natives::SET_PED_HEAD_OVERLAY(ped, 1, 255, 0.0f);
            }
        };

        int step = navRight ? +1 : (navLeft ? -1 : 0);
        if (step != 0) {
            natives::PLAY_SOUND_FRONTEND(-1, "NAV_LEFT_RIGHT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            switch (selectedRow) {
                case 0: // Gender
                    app.female = !app.female;
                    ApplyOutfitPreset(app, outfitPresetIdx);
                    reapplyPed(true);
                    break;
                case 1: // Mother Heritage
                    app.shapeFirst = (app.shapeFirst + step + 46) % 46;
                    app.skinFirst = app.shapeFirst;
                    reapplyPed(false);
                    break;
                case 2: // Father Heritage
                    app.shapeSecond = (app.shapeSecond + step + 46) % 46;
                    app.skinSecond = app.shapeSecond;
                    reapplyPed(false);
                    break;
                case 3: // Resemblance Mix
                    app.shapeMix = std::max(0.0f, std::min(1.0f, app.shapeMix + step * 0.1f));
                    reapplyPed(false);
                    break;
                case 4: // Skin Tone Mix
                    app.skinMix = std::max(0.0f, std::min(1.0f, app.skinMix + step * 0.1f));
                    reapplyPed(false);
                    break;
                case 5: { // Hair Style
                    int maxH = natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, 2);
                    if (maxH <= 0) maxH = 30;
                    app.hairDrawable = (app.hairDrawable + step + maxH) % maxH;
                    app.compDrawable[2] = app.hairDrawable;
                    reapplyPed(false);
                    break;
                }
                case 6: // Hair Color
                    app.hairColor = (app.hairColor + step + 64) % 64;
                    app.hairHighlight = app.hairColor;
                    reapplyPed(false);
                    break;
                case 7: // Eye Color
                    app.eyeColor = (app.eyeColor + step + 32) % 32;
                    reapplyPed(false);
                    break;
                case 8: // Facial Hair (male)
                    facialHairIdx += step;
                    if (facialHairIdx < -1) facialHairIdx = 28;
                    if (facialHairIdx > 28) facialHairIdx = -1;
                    reapplyPed(false);
                    break;
                case 9: // Starter Outfit
                    outfitPresetIdx = (outfitPresetIdx + step + static_cast<int>(Outfits().size())) % static_cast<int>(Outfits().size());
                    ApplyOutfitPreset(app, outfitPresetIdx);
                    reapplyPed(false);
                    break;
                default: break;
            }
        }

        if (accept) {
            if (selectedRow == 10) {
                // Randomize Appearance
                DWORD r = natives::GET_GAME_TIMER();
                app.shapeFirst = static_cast<int>((r / 3) % 46);
                app.shapeSecond = static_cast<int>((r / 7) % 46);
                app.skinFirst = app.shapeFirst;
                app.skinSecond = app.shapeSecond;
                app.shapeMix = ((r / 11) % 11) * 0.1f;
                app.skinMix = ((r / 13) % 11) * 0.1f;
                int maxH = std::max(15, natives::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, 2));
                app.hairDrawable = static_cast<int>((r / 17) % maxH);
                app.compDrawable[2] = app.hairDrawable;
                app.hairColor = static_cast<int>((r / 19) % 32);
                app.hairHighlight = app.hairColor;
                app.eyeColor = static_cast<int>((r / 23) % 12);
                outfitPresetIdx = static_cast<int>((r / 29) % Outfits().size());
                ApplyOutfitPreset(app, outfitPresetIdx);
                reapplyPed(false);
                natives::PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
            } else if (selectedRow == 11) {
                // Take Mugshot & Enter Los Santos!
                zoomFace = false;
                UpdateStudioCamera();
                takingMugshot = true;
                mugshotFlashStartMs = now;
                natives::PLAY_SOUND_FRONTEND(-1, "Camera_Shoot", "Phone_Soundset_Franklin", TRUE);
                return;
            }
        }

        // --- RENDER LSPD LINEUP CHARACTER CREATOR UI (Authentic CommonMenu Sprites) ---
        bool hasCommon = (natives::HAS_STREAMED_TEXTURE_DICT_LOADED("CommonMenu") != FALSE);
        const float mx = 0.165f;
        const float mw = 0.275f;
        const float hdrY = 0.105f;
        const float hdrH = 0.074f;
        const float rowH = 0.038f;

        if (hasCommon) {
            natives::DRAW_SPRITE("CommonMenu", "interaction_bgd", mx, hdrY, mw, hdrH, 0.0f, 22, 85, 165, 248);
        } else {
            natives::DRAW_RECT(mx, hdrY, mw, hdrH, 22, 85, 165, 248);
        }
        DrawText2D("CHARACTER CREATOR", mx, hdrY - 0.020f, 0.48f, 255, 255, 255, 255, 1, true, false);

        float subY = hdrY + hdrH * 0.5f + 0.015f;
        natives::DRAW_RECT(mx, subY, mw, 0.028f, 10, 12, 18, 240);
        DrawText2D("LSPD BOOKING LINEUP", mx - mw * 0.46f, subY - 0.011f, 0.25f, 115, 200, 255, 255, 0, false, false);
        DrawText2D(zoomFace ? "CAM: FACE" : "CAM: BODY", mx + mw * 0.46f, subY - 0.011f, 0.24f, 220, 225, 235, 255, 0, false, true, mx + mw * 0.46f);

        auto pct = [](float v) { return std::to_string(static_cast<int>(std::round(v * 100.0f))) + "%"; };
        std::string rows[kRowCount][2] = {
            {"Gender",             app.female ? "< Female >" : "< Male >"},
            {"Mother Heritage",    "< #" + std::to_string(app.shapeFirst) + " >"},
            {"Father Heritage",    "< #" + std::to_string(app.shapeSecond) + " >"},
            {"Resemblance Mix",    "< " + pct(app.shapeMix) + " >"},
            {"Skin Tone Mix",      "< " + pct(app.skinMix) + " >"},
            {"Hair Style",         "< #" + std::to_string(app.hairDrawable) + " >"},
            {"Hair Color",         "< #" + std::to_string(app.hairColor) + " >"},
            {"Eye Color",          "< #" + std::to_string(app.eyeColor) + " >"},
            {"Facial Hair",        app.female ? "N/A" : (facialHairIdx < 0 ? "< None >" : ("< #" + std::to_string(facialHairIdx) + " >"))},
            {"Starter Outfit",     "< " + std::string(Outfits()[outfitPresetIdx].name) + " >"},
            {"Randomize Character","PRESS ENTER / A"},
            {"Save & Take Mugshot","CONTINUE >"}
        };

        float curY = subY + 0.014f + rowH * 0.5f;
        for (int i = 0; i < kRowCount; ++i) {
            bool sel = (i == selectedRow);
            bool isFinish = (i == 11);
            if (sel && isFinish) {
                natives::DRAW_RECT(mx, curY, mw, rowH, 42, 165, 92, 250);
            } else if (sel && hasCommon) {
                natives::DRAW_SPRITE("CommonMenu", "Gradient_Nav", mx, curY, mw, rowH, 0.0f, 240, 244, 252, 248);
            } else if (sel) {
                natives::DRAW_RECT(mx, curY, mw, rowH, 238, 242, 250, 245);
            } else if (isFinish) {
                natives::DRAW_RECT(mx, curY, mw, rowH, 22, 72, 46, 230);
            } else if (hasCommon) {
                natives::DRAW_SPRITE("CommonMenu", "Gradient_Bgd", mx, curY, mw, rowH, 0.0f, 14, 18, 26, 225);
            } else {
                natives::DRAW_RECT(mx, curY, mw, rowH, 14, 16, 22, 225);
            }

            int tr = (sel && !isFinish) ? 16 : 242;
            int tg = (sel && !isFinish) ? 20 : 245;
            int tb = (sel && !isFinish) ? 28 : 250;
            DrawText2D(rows[i][0], mx - mw * 0.46f, curY - 0.012f, 0.30f, tr, tg, tb, 255, 0, false, false);
            DrawText2D(rows[i][1], mx + mw * 0.46f, curY - 0.012f, 0.27f,
                       isFinish ? 255 : (sel ? 25 : 135),
                       isFinish ? 255 : (sel ? 105 : 225),
                       isFinish ? 255 : (sel ? 185 : 165),
                       255, 0, false, true, mx + mw * 0.46f);
            curY += rowH;
        }

        float footY = curY - rowH * 0.5f + 0.016f;
        natives::DRAW_RECT(mx, footY, mw, 0.030f, 10, 12, 18, 242);
        std::string hint = usingGamepad
            ? "D-Pad: Customize   RB/X: Zoom Cam   A: Select"
            : "Arrows: Customize   Tab: Zoom Cam   Enter: Select";
        DrawText2D(hint, mx, footY - 0.011f, 0.23f, 200, 208, 220, 255, 0, true, false);
    }
};

} // namespace lso
