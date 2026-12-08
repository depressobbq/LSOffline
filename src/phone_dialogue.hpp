#pragma once

#include "backend_client.hpp"
#include "natives.hpp"
#include "settings.hpp"
#include <set>
#include <string>
#include <vector>

namespace lso {

struct PhoneDialogueSpec {
    const char* textBlock = "CT_AUD";
    bool isDlcBlock = false;
    const char* voiceName = "MECHANIC";
    int fallbackSpeakerId = 3;
    const char* rootLabel = "MPCT_18";
};

// Authentic Rockstar Scripted Phone Conversation Engine (pure C++, ZERO ROS required!)
// Faithfully replicates Rockstar's am_contact_requests.c + dialogue_handler.c (GXT2 SL/LF
// metadata + GET_LABEL_TEXT audio filename resolution + ADD_PED_TO_CONVERSATION +
// ADD_LINE_TO_CONVERSATION with phone headset filter + START_SCRIPT_CONVERSATION).
class PhoneDialogueEngine {
public:
    static int DecodeCharIndex(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'Z') return 10 + (c - 'A');
        if (c >= 'a' && c <= 'z') return 10 + (c - 'a');
        return -1;
    }

    static bool LoadTextBlock(const char* block, bool isDlc, DWORD timeoutMs = 2000) {
        if (!block || !block[0]) return false;
        int slot = isDlc ? 15 : 7;
        if (isDlc) {
            natives::REQUEST_ADDITIONAL_TEXT_FOR_DLC(block, slot);
        } else {
            natives::REQUEST_ADDITIONAL_TEXT(block, slot);
        }

        DWORD start = natives::GET_GAME_TIMER();
        while (!natives::HAS_ADDITIONAL_TEXT_LOADED(slot) &&
               !natives::HAS_THIS_ADDITIONAL_TEXT_LOADED(block, slot)) {
            if (natives::GET_GAME_TIMER() - start >= timeoutMs) {
                return false;
            }
            Wait(0);
        }
        return true;
    }

    static bool RootExistsInLoadedText(const std::string& root) {
        std::string multi1 = root + "_1A";
        std::string single = root + "A";
        return (natives::DOES_TEXT_LABEL_EXIST(multi1.c_str()) != FALSE) ||
               (natives::DOES_TEXT_LABEL_EXIST(single.c_str()) != FALSE);
    }

    static void Stop() {
        if (natives::IS_SCRIPTED_CONVERSATION_ONGOING()) {
            natives::STOP_SCRIPTED_CONVERSATION(FALSE);
        }
    }

    static bool IsPlaying() {
        return natives::IS_SCRIPTED_CONVERSATION_ONGOING() != FALSE;
    }

    static bool PlayPhoneLine(const PhoneDialogueSpec& spec) {
        if (!OfflineSettings::Instance().enablePhoneVoice) return false;
        if (!spec.textBlock || !spec.voiceName || !spec.rootLabel) return false;
        ScopedBlockingWork blockingGuard;

        Stop();

        // Try primary Rockstar slot (7 for base CT_AUD, 15 for DLC blocks),
        // then automatically retry the alternate slot if the label didn't resolve.
        bool loaded = LoadTextBlock(spec.textBlock, spec.isDlcBlock, 1800);
        std::string root = spec.rootLabel;
        if (!loaded || !RootExistsInLoadedText(root)) {
            LoadTextBlock(spec.textBlock, !spec.isDlcBlock, 1500);
        }

        if (!RootExistsInLoadedText(root)) {
            Log("PhoneDialogue: root '%s' not found in block '%s' (isDlc=%d).",
                spec.rootLabel, spec.textBlock, spec.isDlcBlock ? 1 : 0);
            return false;
        }

        // Read Rockstar GXT2 metadata strings: <root>SL (speaker/listener/audibility) & <root>LF (line flags)
        std::string slStr;
        std::string slLabel = root + "SL";
        if (natives::DOES_TEXT_LABEL_EXIST(slLabel.c_str())) {
            const char* s = natives::GET_LABEL_TEXT(slLabel.c_str());
            if (s && s[0]) slStr = s;
        }

        std::string lfStr;
        std::string lfLabel = root + "LF";
        if (natives::DOES_TEXT_LABEL_EXIST(lfLabel.c_str())) {
            const char* s = natives::GET_LABEL_TEXT(lfLabel.c_str());
            if (s && s[0]) lfStr = s;
        }

        struct QueuedLine {
            int speakerId;
            int listenerId;
            int audibility;
            std::string audioFile;
            std::string subtitleLabel;
            BOOL isSingleLine;
            BOOL b6, b7, b8, b9, b10, b11;
            int i12;
        };

        std::vector<QueuedLine> lines;
        std::set<int> speakerIds;

        auto decodeLineMeta = [&](int idx, QueuedLine& out) {
            out.speakerId = spec.fallbackSpeakerId;
            out.listenerId = 9;
            out.audibility = 0;
            if (static_cast<int>(slStr.size()) >= (idx + 1) * 3) {
                int sp = DecodeCharIndex(slStr[idx * 3 + 0]);
                int ls = DecodeCharIndex(slStr[idx * 3 + 1]);
                int au = DecodeCharIndex(slStr[idx * 3 + 2]);
                if (sp >= 0) out.speakerId = sp;
                if (ls >= 0) out.listenerId = ls;
                if (au >= 0) out.audibility = au;
            }
            out.b6 = TRUE;  // interruptible
            out.b7 = TRUE;  // ducksRadio
            out.b8 = TRUE;  // ducksScore
            out.i12 = 1;
            out.b9 = TRUE;  // headset/phone filter!
            out.b10 = FALSE;
            out.b11 = FALSE;
            if (static_cast<int>(lfStr.size()) >= (idx + 1) * 7) {
                int base = idx * 7;
                out.b6 = (lfStr[base + 0] == '0') ? FALSE : TRUE;
                out.b7 = (lfStr[base + 1] == '0') ? FALSE : TRUE;
                out.b8 = (lfStr[base + 2] == '0') ? FALSE : TRUE;
                char c3 = lfStr[base + 3];
                if (c3 == '0' || c3 == '1') out.i12 = 1;
                else if (c3 == '2') out.i12 = 2;
                else if (c3 == '3') out.i12 = 3;
                else out.i12 = 0;
                out.b9  = TRUE; // Always route phone calls through headset/earpiece filter
                out.b10 = (lfStr[base + 5] == '0') ? FALSE : TRUE;
                out.b11 = (lfStr[base + 6] == '0') ? FALSE : TRUE;
            }
        };

        // Multi-line conversation (<root>_1A, <root>_2A, ...)
        for (int n = 1; n <= 16; ++n) {
            std::string subLbl = root + "_" + std::to_string(n);
            std::string audLbl = subLbl + "A";
            if (!natives::DOES_TEXT_LABEL_EXIST(audLbl.c_str())) break;

            const char* audFile = natives::GET_LABEL_TEXT(audLbl.c_str());
            if (!audFile || !audFile[0]) break;

            QueuedLine ql{};
            decodeLineMeta(n - 1, ql);
            ql.audioFile = audFile;
            ql.subtitleLabel = natives::DOES_TEXT_LABEL_EXIST(subLbl.c_str()) ? subLbl : audFile;
            ql.isSingleLine = FALSE;
            speakerIds.insert(ql.speakerId);
            lines.push_back(ql);
        }

        // Single-line conversation (<root>A)
        if (lines.empty()) {
            std::string audLbl = root + "A";
            if (natives::DOES_TEXT_LABEL_EXIST(audLbl.c_str())) {
                const char* audFile = natives::GET_LABEL_TEXT(audLbl.c_str());
                if (audFile && audFile[0]) {
                    QueuedLine ql{};
                    decodeLineMeta(0, ql);
                    ql.audioFile = audFile;
                    ql.subtitleLabel = natives::DOES_TEXT_LABEL_EXIST(root.c_str()) ? root : audFile;
                    ql.isSingleLine = TRUE;
                    speakerIds.insert(ql.speakerId);
                    lines.push_back(ql);
                }
            }
        }

        if (lines.empty()) {
            Log("PhoneDialogue: no audio filename resolved for block=%s root=%s", spec.textBlock, spec.rootLabel);
            return false;
        }

        auto queueAndStart = [&](bool usePhoneNative, bool overrideSingleLineFalse) -> bool {
            Stop();
            natives::CREATE_NEW_SCRIPTED_CONVERSATION();

            Vector3 pPos = natives::GET_ENTITY_COORDS(natives::PLAYER_PED_ID(), TRUE);
            for (int sid : speakerIds) {
                natives::ADD_PED_TO_CONVERSATION(sid, 0, spec.voiceName);
                natives::SET_POSITION_FOR_NULL_CONV_PED(sid, pPos.x, pPos.y, pPos.z);
            }

            for (const auto& ql : lines) {
                BOOL randFlag = overrideSingleLineFalse ? FALSE : ql.isSingleLine;
                natives::ADD_LINE_TO_CONVERSATION(
                    ql.speakerId,
                    ql.audioFile.c_str(),
                    ql.subtitleLabel.c_str(),
                    ql.listenerId,
                    ql.audibility,
                    randFlag,
                    ql.b6, ql.b7, ql.b8,
                    ql.i12,
                    ql.b9, ql.b10, ql.b11
                );
            }

            natives::SET_CONVERSATION_AUDIO_CONTROLLED_BY_ANIM(FALSE);
            natives::SET_CONVERSATION_AUDIO_PLACEHOLDER(FALSE);

            if (usePhoneNative) {
                natives::START_SCRIPT_PHONE_CONVERSATION(TRUE, TRUE);
            } else {
                // Exact am_contact_requests.c + dialogue_handler.c L3338 path (Global_22431 == 0)
                natives::START_SCRIPT_CONVERSATION(TRUE, TRUE, FALSE, FALSE);
            }

            DWORD waitStart = natives::GET_GAME_TIMER();
            while (!natives::IS_SCRIPTED_CONVERSATION_ONGOING() &&
                   (natives::GET_GAME_TIMER() - waitStart) < 550) {
                Wait(0);
            }
            return (natives::IS_SCRIPTED_CONVERSATION_ONGOING() != FALSE);
        };

        // 1) Primary: Rockstar's exact am_contact_requests path -> START_SCRIPT_CONVERSATION
        bool ongoing = queueAndStart(false, false);
        const char* modeUsed = "START_SCRIPT_CONVERSATION";

        // 2) Fallback A: try non-random single line if isSingleLine=TRUE didn't match
        if (!ongoing && lines[0].isSingleLine) {
            ongoing = queueAndStart(false, true);
            modeUsed = "START_SCRIPT_CONVERSATION(rand=0)";
        }

        // 3) Fallback B: try START_SCRIPT_PHONE_CONVERSATION
        if (!ongoing) {
            ongoing = queueAndStart(true, false);
            modeUsed = "START_SCRIPT_PHONE_CONVERSATION";
        }

        bool convLoaded = (natives::IS_SCRIPTED_CONVERSATION_LOADED() != FALSE);
        Log("PhoneDialogue: block=%s root=%s voice=%s sl='%s' lf='%s' sp=%d ls=%d lines=%zu firstAudio=%s mode=%s loaded=%d ongoing=%d",
            spec.textBlock, spec.rootLabel, spec.voiceName,
            slStr.c_str(), lfStr.c_str(), lines[0].speakerId, lines[0].listenerId,
            lines.size(), lines[0].audioFile.c_str(), modeUsed, convLoaded ? 1 : 0, ongoing ? 1 : 0);

        std::string diag = std::string("voice=") + spec.voiceName + " audio=" + lines[0].audioFile +
                           " mode=" + modeUsed + " sp=" + std::to_string(lines[0].speakerId) +
                           " ongoing=" + (ongoing ? "1" : "0");
        if (ongoing) {
            BackendClient::Instance().Emit("AUDIO", "dialogue_handler",
                                           std::string(spec.textBlock) + "/" + spec.rootLabel, "OK", diag);
        } else {
            BackendClient::Instance().Emit("MISS", "dialogue_handler",
                                           std::string(spec.textBlock) + "/" + spec.rootLabel, "NOT_ONGOING", diag);
        }
        return ongoing;
    }

    static bool PlayWithFallback(const PhoneDialogueSpec& primary, const PhoneDialogueSpec& fallback) {
        if (PlayPhoneLine(primary)) return true;
        return PlayPhoneLine(fallback);
    }
};

} // namespace lso
