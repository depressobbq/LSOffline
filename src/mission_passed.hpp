#pragma once

#include "natives.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace lso {

// Authentic GTA Online Mission Passed / Activity Complete / Heist Passed transition screen!
// Driven directly by the authoritative cash, RP, rank, and threshold numbers returned by `lso_backend`:
//   - Renders Rockstar's native `MP_BIG_MESSAGE_FREEMODE` shard banner ("MISSION PASSED" / "HEIST PASSED")
//   - Displays Cash Earned, RP Earned, Elapsed Time, and an animated GTAO RP progress bar
//   - Plays authentic `MISSION_PASS_NOTIFY` and `RANK_UP` audio fanfares on rank-up
class MissionPassedOverlay {
public:
    bool active = false;
    DWORD startedAtMs = 0;
    DWORD durationMs = 6200;
    int scaleformHandle = 0;
    bool shardPushed = false;
    bool rankUpSoundPlayed = false;

    std::string bannerTitle = "MISSION PASSED";
    std::string jobName;
    int64_t cashEarned = 0;
    int64_t rpEarned = 0;
    int64_t rpBefore = 0;
    int64_t rpAfter = 0;
    int rankBefore = 1;
    int rankAfter = 1;
    int64_t curRankRp = 0;
    int64_t nextRankRp = 800;
    int elapsedSec = 0;

    static MissionPassedOverlay& Instance() {
        static MissionPassedOverlay inst;
        return inst;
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
        return (val < 0 ? "-$" : "+$") + out;
    }

    static std::string FormatTime(int sec) {
        if (sec <= 0) return "--:--";
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d:%02d", sec / 60, sec % 60);
        return buf;
    }

    static void DrawText2D(const std::string& text, float x, float y, float scale,
                           int r, int g, int b, int a, int font = 0,
                           bool center = false, bool rightJustify = false, float wrapEnd = 0.98f) {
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

    void Show(const std::string& banner, const std::string& title,
              int64_t cash, int64_t rpGain,
              int64_t prevRp, int64_t newRp,
              int prevRank, int newRank,
              int64_t rankFloorRp, int64_t rankCeilRp,
              int seconds = 0) {
        bannerTitle = banner;
        jobName = title;
        cashEarned = cash;
        rpEarned = rpGain;
        rpBefore = prevRp;
        rpAfter = newRp;
        rankBefore = std::max(1, prevRank);
        rankAfter = std::max(1, newRank);
        curRankRp = std::max<int64_t>(0, rankFloorRp);
        nextRankRp = std::max<int64_t>(curRankRp + 100, rankCeilRp);
        elapsedSec = seconds;

        active = true;
        startedAtMs = natives::GET_GAME_TIMER();
        durationMs = (rankAfter > rankBefore) ? 7200 : 5800;
        shardPushed = false;
        rankUpSoundPlayed = false;

        if (scaleformHandle == 0) {
            scaleformHandle = natives::REQUEST_SCALEFORM_MOVIE("MP_BIG_MESSAGE_FREEMODE");
        }
        natives::PLAY_SOUND_FRONTEND(-1, "MISSION_PASS_NOTIFY", "HUD_AWARDS", TRUE);
    }

    void Tick() {
        if (!active) return;

        DWORD elapsed = natives::GET_GAME_TIMER() - startedAtMs;
        if (elapsed >= durationMs) {
            active = false;
            if (scaleformHandle != 0) {
                natives::SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED(&scaleformHandle);
                scaleformHandle = 0;
            }
            return;
        }

        // Push authentic Rockstar `MP_BIG_MESSAGE_FREEMODE` shard once loaded
        if (scaleformHandle != 0 && natives::HAS_SCALEFORM_MOVIE_LOADED(scaleformHandle)) {
            if (!shardPushed) {
                shardPushed = true;
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION(scaleformHandle, "SHOW_SHARD_WASTED_MP_MESSAGE");
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(bannerTitle.c_str());
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(jobName.c_str());
                natives::PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(5); // Gold/Yellow GTAO passed color
                natives::POP_SCALEFORM_MOVIE_FUNCTION_VOID();
            }
            natives::DRAW_SCALEFORM_MOVIE_FULLSCREEN(scaleformHandle, 255, 255, 255, 255, 0);
        }

        // Smooth fade-in / fade-out alpha
        float alphaRatio = 1.0f;
        if (elapsed < 350) alphaRatio = static_cast<float>(elapsed) / 350.0f;
        else if (elapsed > durationMs - 600) alphaRatio = static_cast<float>(durationMs - elapsed) / 600.0f;
        int alpha = std::max(0, std::min(255, static_cast<int>(alphaRatio * 255.0f)));
        int bgAlpha = static_cast<int>(alpha * 0.84f);

        // Animated RP bar fill progress (0..1 over 1.8s)
        float animT = std::max(0.0f, std::min(1.0f, static_cast<float>(elapsed > 450 ? (elapsed - 450) : 0) / 1800.0f));
        float easedT = 1.0f - (1.0f - animT) * (1.0f - animT);

        bool rankedUp = (rankAfter > rankBefore);
        if (rankedUp && !rankUpSoundPlayed && animT >= 0.75f) {
            rankUpSoundPlayed = true;
            natives::PLAY_SOUND_FRONTEND(-1, "RANK_UP", "HUD_AWARDS", TRUE);
        }

        // --- GTAO MISSION PASSED SUMMARY CARD (Lower-Center, Clean Below Shard) ---
        const float cx = 0.50f;
        const float cy = 0.675f;
        const float cw = 0.36f;
        const float ch = 0.175f;

        natives::DRAW_RECT(cx, cy, cw, ch, 10, 12, 18, bgAlpha);
        natives::DRAW_RECT(cx, cy - ch * 0.5f, cw, 0.0045f,
                           rankedUp ? 255 : 240, rankedUp ? 215 : 190, rankedUp ? 60 : 50, alpha);

        // Header line
        std::string hdr = rankedUp
            ? ("RANK UP!  RANK " + std::to_string(rankAfter))
            : (bannerTitle + "  ·  " + jobName);
        DrawText2D(hdr, cx, cy - 0.078f, 0.34f,
                   rankedUp ? 255 : 245, rankedUp ? 225 : 205, rankedUp ? 85 : 80, alpha, 4, true, false);

        // Reward rows: CASH | RP | TIME
        float row1Y = cy - 0.040f;
        float leftX = cx - cw * 0.44f;
        float rightX = cx + cw * 0.44f;
        DrawText2D("CASH EARNED", leftX, row1Y, 0.27f, 200, 210, 222, alpha, 0, false, false);
        DrawText2D(FormatMoney(cashEarned), rightX, row1Y - 0.002f, 0.32f, 115, 240, 135, alpha, 7, false, true, rightX);

        float row2Y = cy - 0.010f;
        DrawText2D("REPUTATION (RP)", leftX, row2Y, 0.27f, 200, 210, 222, alpha, 0, false, false);
        DrawText2D("+" + std::to_string(rpEarned) + " RP", rightX, row2Y - 0.002f, 0.32f, 75, 185, 255, alpha, 7, false, true, rightX);

        if (elapsedSec > 0) {
            float row3Y = cy + 0.020f;
            DrawText2D("COMPLETION TIME", leftX, row3Y, 0.25f, 185, 195, 210, alpha, 0, false, false);
            DrawText2D(FormatTime(elapsedSec), rightX, row3Y, 0.27f, 240, 240, 245, alpha, 0, false, true, rightX);
        }

        // --- AUTHENTIC GTA ONLINE ANIMATED RP PROGRESS BAR ---
        float barY = cy + 0.058f;
        float barW = cw * 0.68f;
        int64_t span = std::max<int64_t>(1, nextRankRp - curRankRp);
        float startRatio = rankedUp ? 0.0f : std::max(0.0f, std::min(1.0f, static_cast<float>(rpBefore - curRankRp) / static_cast<float>(span)));
        float endRatio   = std::max(0.0f, std::min(1.0f, static_cast<float>(rpAfter - curRankRp) / static_cast<float>(span)));
        float curRatio   = startRatio + (endRatio - startRatio) * easedT;

        // Left Rank Badge & Right Next-Rank Badge
        DrawText2D("R" + std::to_string(rankAfter), cx - barW * 0.5f - 0.028f, barY - 0.013f, 0.30f,
                   75, 185, 255, alpha, 4, true, false);
        DrawText2D("R" + std::to_string(rankAfter + 1), cx + barW * 0.5f + 0.028f, barY - 0.013f, 0.30f,
                   180, 195, 215, alpha, 4, true, false);

        // Bar Track + Animated Fill
        natives::DRAW_RECT(cx, barY, barW, 0.012f, 28, 34, 48, alpha);
        float fillW = std::max(0.004f, barW * curRatio);
        natives::DRAW_RECT(cx - (barW - fillW) * 0.5f, barY, fillW, 0.012f,
                           rankedUp ? 255 : 55, rankedUp ? 210 : 175, rankedUp ? 60 : 255, alpha);

        // RP counter under bar
        std::string rpLine = std::to_string(rpAfter) + " / " + std::to_string(nextRankRp) + " RP";
        DrawText2D(rpLine, cx, barY + 0.008f, 0.22f, 185, 200, 220, alpha, 0, true, false);
    }
};

} // namespace lso
