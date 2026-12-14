#pragma once

#include "shv_bridge.hpp"
#include <cmath>

namespace lso::natives {

// Every hash below is verified directly against ScriptHookV SDK 1.0.617.1a (crossmapped by SHV 3889.0)

// --- PLAYER ---
inline Player PLAYER_ID() { return Invoke<Player>(0x4F8644AF03D0E0D6ULL); }
inline Ped PLAYER_PED_ID() { return Invoke<Ped>(0xD80958FC74E988A6ULL); }
inline void SET_PLAYER_MODEL(Player p, Hash model) { Invoke<void>(0x00A1CADD00108836ULL, p, model); }
inline void SET_PLAYER_INVINCIBLE(Player p, BOOL toggle) { Invoke<void>(0x239528EACDC3E7DEULL, p, toggle); }
inline void SET_PLAYER_WANTED_LEVEL(Player p, int level, BOOL disableNoMission) { Invoke<void>(0x39FF19C64EF7DA5BULL, p, level, disableNoMission); }
inline int GET_PLAYER_WANTED_LEVEL(Player p) { return Invoke<int>(0xE28E54788CE8F12DULL, p); }
inline void SET_PLAYER_WANTED_LEVEL_NOW(Player p, BOOL p1) { Invoke<void>(0xE0A7D1E497FFCD6FULL, p, p1); }

// --- STREAMING / SKY-CAM / IPL ---
inline void REQUEST_MODEL(Hash model) { Invoke<void>(0x963D27A58DF860ACULL, model); }
inline BOOL HAS_MODEL_LOADED(Hash model) { return Invoke<BOOL>(0x98A4EB5D89A0C952ULL, model); }
inline void SET_MODEL_AS_NO_LONGER_NEEDED(Hash model) { Invoke<void>(0xE532F5D78798DAABULL, model); }
inline BOOL IS_MODEL_IN_CDIMAGE(Hash model) { return Invoke<BOOL>(0x35B9E0803292B641ULL, model); }
inline BOOL IS_MODEL_A_VEHICLE(Hash model) { return Invoke<BOOL>(0x19AAC8F07BFEC53EULL, model); }

inline void SWITCH_OUT_PLAYER(Ped ped, int flags, int switchType) { Invoke<void>(0xAAB3200ED59016BCULL, ped, flags, switchType); }
inline void SWITCH_IN_PLAYER(Ped ped) { Invoke<void>(0xD8295AF639FD9CB8ULL, ped); }
inline BOOL IS_PLAYER_SWITCH_IN_PROGRESS() { return Invoke<BOOL>(0xD9D2CFFF49FAB35FULL); }
inline int GET_PLAYER_SWITCH_STATE() { return Invoke<int>(0x470555300D10B2A5ULL); }

inline void REQUEST_IPL(const char* ipl) { Invoke<void>(0x41B4893843BBDB74ULL, ipl); }
inline void REMOVE_IPL(const char* ipl) { Invoke<void>(0xEE6C5AD3ECE0A82DULL, ipl); }
inline BOOL IS_IPL_ACTIVE(const char* ipl) { return Invoke<BOOL>(0x88A741E44A2B3495ULL, ipl); }

// --- DLC / MP WORLD STATE ---
inline void ON_ENTER_MP() { Invoke<void>(0x0888C3502DBBEEF5ULL); }
inline void ON_ENTER_SP() { Invoke<void>(0xD7C10C4A637992C9ULL); }
inline void ENABLE_MP_DLC_MAPS(BOOL toggle) { Invoke<void>(0x9BAE5AD2508DF078ULL, toggle); }

// --- INTERIOR ---
inline Interior GET_INTERIOR_AT_COORDS(float x, float y, float z) { return Invoke<Interior>(0xB0F7F8663821D9C3ULL, x, y, z); }
inline void REFRESH_INTERIOR(Interior id) { Invoke<void>(0x41F37C3427C75AE0ULL, id); }
inline void PIN_INTERIOR_IN_MEMORY(Interior id) { Invoke<void>(0x2CA429C029CCF247ULL, id); }
inline BOOL IS_INTERIOR_READY(Interior id) { return Invoke<BOOL>(0x6726BDCCC1932F0EULL, id); }
inline void UNPIN_INTERIOR(Interior id) { Invoke<void>(0x261CCE7EED010641ULL, id); }
inline void CAP_INTERIOR(Interior id, BOOL toggle) { Invoke<void>(0xD9175F941610DB54ULL, id, toggle); }
inline void ENABLE_INTERIOR_PROP(Interior id, const char* propName) { Invoke<void>(0x55E86AF2712B36A1ULL, id, propName); }
inline void DISABLE_INTERIOR_PROP(Interior id, const char* propName) { Invoke<void>(0x420BD37289EEE162ULL, id, propName); }
inline void REQUEST_COLLISION_AT_COORD(float x, float y, float z) { Invoke<void>(0x07503F7948F491A7ULL, x, y, z); }
inline void SET_ENTITY_LOAD_COLLISION_FLAG(Entity e, BOOL toggle) { Invoke<void>(0x0DC7CABAB1E9B67EULL, e, toggle); }
inline BOOL HAS_COLLISION_LOADED_AROUND_ENTITY(Entity e) { return Invoke<BOOL>(0xE9676F61BC0B3321ULL, e); }
inline BOOL IS_PAUSE_MENU_ACTIVE() { return Invoke<BOOL>(0xB0034A223497FFCBULL); }
inline int GET_PAUSE_MENU_STATE() { return Invoke<int>(0x272ACD84970869C5ULL); }
inline void SET_FRONTEND_ACTIVE(BOOL active) { Invoke<void>(0x745711A75AB09277ULL, active); }
inline Hash GET_CURRENT_FRONTEND_MENU_VERSION() { return Invoke<Hash>(0x2309595AD6145265ULL); }
inline void GET_PAUSE_MENU_SELECTION(int* lastItemMenuId, int* selectedItemUniqueId) { Invoke<void>(0x36C1451A88A09630ULL, lastItemMenuId, selectedItemUniqueId); }
inline BOOL HAS_MENU_LAYOUT_CHANGED_EVENT_OCCURRED() { return Invoke<BOOL>(0x2E22FEFA0100275EULL); }
inline void GET_MENU_LAYOUT_CHANGED_EVENT_DETAILS(int* prevMenu, int* curMenu, int* curItem) { Invoke<void>(0x7E17BE53E1AAABAFULL, prevMenu, curMenu, curItem); }

// --- SCALEFORM / TEXTURE DICT / NATIVE iFRUIT PHONE ---
inline int REQUEST_SCALEFORM_MOVIE(const char* name) { return Invoke<int>(0x11FE353CF9733E6FULL, name); }
inline BOOL HAS_SCALEFORM_MOVIE_LOADED(int sf) { return Invoke<BOOL>(0x85F01B8D5B90570EULL, sf); }
inline BOOL PUSH_SCALEFORM_MOVIE_FUNCTION(int sf, const char* fn) { return Invoke<BOOL>(0xF6E48914C7A8694EULL, sf, fn); }
inline BOOL PUSH_SCALEFORM_MOVIE_FUNCTION_ON_FRONTEND(const char* fn) { return Invoke<BOOL>(0xAB58C27C2E6123C6ULL, fn); }
inline BOOL PUSH_SCALEFORM_MOVIE_FUNCTION_ON_FRONTEND_HEADER(const char* fn) { return Invoke<BOOL>(0xB9449845F73F5E9CULL, fn); }
inline void PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_INT(int val) { Invoke<void>(0xC3D0841A0CC546A6ULL, val); }
inline void PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_BOOL(BOOL val) { Invoke<void>(0xC58424BA936EB458ULL, val); }
inline void PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_STRING(const char* val) { Invoke<void>(0xBA7148484BD90365ULL, val); }
inline void PUSH_SCALEFORM_MOVIE_FUNCTION_PARAMETER_LITERAL_STRING(const char* val) { Invoke<void>(0xE83A3E3557A56640ULL, val); }
inline BOOL IS_WARNING_MESSAGE_ACTIVE() { return Invoke<BOOL>(0xE18B138FABC53103ULL); }
inline void SET_SCRIPT_GFX_DRAW_ORDER(int order) { Invoke<void>(0x61BB1D9B3A95D802ULL, order); }
inline void SET_SCRIPT_GFX_DRAW_BEHIND_PAUSEMENU(BOOL flag) { Invoke<void>(0xC6372ECD45D73BCDULL, flag); }
inline void POP_SCALEFORM_MOVIE_FUNCTION_VOID() { Invoke<void>(0xC6796A8FFA375E53ULL); }
inline int POP_SCALEFORM_MOVIE_FUNCTION() { return Invoke<int>(0xC50AA39A577AF886ULL); }
inline BOOL IS_SCALEFORM_MOVIE_RETURN_READY(int handle) { return Invoke<BOOL>(0x768FF8961BA904D6ULL, handle); }
inline int GET_SCALEFORM_MOVIE_RETURN_INT(int handle) { return Invoke<int>(0x2DE7EFA66B906036ULL, handle); }
inline void SET_SCALEFORM_MOVIE_AS_NO_LONGER_NEEDED(int* sf) { Invoke<void>(0x1D132D614DD86811ULL, sf); }
inline void BEGIN_TEXT_COMPONENT(const char* label) { Invoke<void>(0x80338406F3475E55ULL, label); }
inline void END_TEXT_COMPONENT() { Invoke<void>(0x362E2D3FE93A9959ULL); }
inline int GET_FRAME_COUNT() { return Invoke<int>(0xFC8202EFC642E6F2ULL); }
inline int GET_SOUND_ID() { return Invoke<int>(0x430386FE9BF80B45ULL); }
inline void STOP_SOUND(int soundId) { Invoke<void>(0xA3B0C41BA5CC0BB5ULL, soundId); }
inline void RELEASE_SOUND_ID(int soundId) { Invoke<void>(0x353FC880830B88FAULL, soundId); }
inline void REMOVE_NOTIFICATION(int handle) { Invoke<void>(0xBE4390CB40B3E627ULL, handle); }

inline void REQUEST_STREAMED_TEXTURE_DICT(const char* txd, BOOL p1) { Invoke<void>(0xDFA2EF8E04127DD5ULL, txd, p1); }
inline BOOL HAS_STREAMED_TEXTURE_DICT_LOADED(const char* txd) { return Invoke<BOOL>(0x0145F696AAAAD2E4ULL, txd); }

inline int GET_NUMBER_OF_INSTANCES_OF_STREAMED_SCRIPT(Hash scriptHash) { return Invoke<int>(0x2C83A9DA6BFFC4F9ULL, scriptHash); }
inline void REQUEST_SCRIPT(const char* name) { Invoke<void>(0x6EB5F71AA68F2E8EULL, name); }
inline BOOL HAS_SCRIPT_LOADED(const char* name) { return Invoke<BOOL>(0xE6CC9F3BA0FB9EF1ULL, name); }
inline int START_NEW_SCRIPT(const char* name, int stackSize) { return Invoke<int>(0xE81651AD79516E48ULL, name, stackSize); }
inline void SET_SCRIPT_AS_NO_LONGER_NEEDED(const char* name) { Invoke<void>(0xC90D2DCACD56184CULL, name); }
inline void TASK_USE_MOBILE_PHONE(Ped ped, int p1) { Invoke<void>(0xBD2A8EC3AF4DE7DBULL, ped, p1); }
inline void DESTROY_MOBILE_PHONE() { Invoke<void>(0x3BC861DF703E5097ULL); }

// --- PED ---
#pragma pack(push, 1)
struct RawHeadBlendData {
    int shapeFirst;  int _p0;
    int shapeSecond; int _p1;
    int shapeThird;  int _p2;
    int skinFirst;   int _p3;
    int skinSecond;  int _p4;
    int skinThird;   int _p5;
    float shapeMix;  int _p6;
    float skinMix;   int _p7;
    float thirdMix;  int _p8;
    int isParent;    int _p9;
};
#pragma pack(pop)

inline void SET_PED_DEFAULT_COMPONENT_VARIATION(Ped ped) { Invoke<void>(0x45EEE61580806D63ULL, ped); }
inline void SET_PED_HEAD_BLEND_DATA(Ped ped, int shapeFirst, int shapeSecond, int shapeThird,
                                    int skinFirst, int skinSecond, int skinThird,
                                    float shapeMix, float skinMix, float thirdMix, BOOL isParent) {
    Invoke<void>(0x9414E18B9434C2FEULL, ped, shapeFirst, shapeSecond, shapeThird,
                 skinFirst, skinSecond, skinThird, shapeMix, skinMix, thirdMix, isParent);
}
inline BOOL GET_PED_HEAD_BLEND_DATA(Ped ped, RawHeadBlendData* out) {
    return Invoke<BOOL>(0x2746BD9D88C5C5D0ULL, ped, out);
}
inline void SET_PED_HAIR_COLOR(Ped ped, int colorId, int highlightId) { Invoke<void>(0x4CFFC65454C93A49ULL, ped, colorId, highlightId); }
inline void SET_PED_EYE_COLOR(Ped ped, int index) { Invoke<void>(0x50B56988B170AFDFULL, ped, index); }
inline void SET_PED_HEAD_OVERLAY(Ped ped, int overlayId, int index, float opacity) { Invoke<void>(0x48F44967FA05CC1EULL, ped, overlayId, index, opacity); }
inline void SET_PED_HEAD_OVERLAY_COLOR(Ped ped, int overlayId, int colorType, int colorId, int secondColorId) { Invoke<void>(0x497BF74A7B9CB952ULL, ped, overlayId, colorType, colorId, secondColorId); }
inline void SET_PED_COMPONENT_VARIATION(Ped ped, int compId, int drawableId, int textureId, int paletteId) { Invoke<void>(0x262B14F48D29DE80ULL, ped, compId, drawableId, textureId, paletteId); }
inline int GET_PED_DRAWABLE_VARIATION(Ped ped, int compId) { return Invoke<int>(0x67F3780DD425D4FCULL, ped, compId); }
inline int GET_PED_TEXTURE_VARIATION(Ped ped, int compId) { return Invoke<int>(0x04A355E041E004E6ULL, ped, compId); }
inline int GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(Ped ped, int compId) { return Invoke<int>(0x27561561732A7842ULL, ped, compId); }
inline int GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(Ped ped, int compId, int drawableId) { return Invoke<int>(0x8F7156A3142A6BADULL, ped, compId, drawableId); }
inline void SET_PED_PROP_INDEX(Ped ped, int compId, int drawableId, int textureId, BOOL attach) { Invoke<void>(0x93376B65A266EB5FULL, ped, compId, drawableId, textureId, attach); }
inline int GET_PED_PROP_INDEX(Ped ped, int compId) { return Invoke<int>(0x898CC20EA75BACD8ULL, ped, compId); }
inline int GET_PED_PROP_TEXTURE_INDEX(Ped ped, int compId) { return Invoke<int>(0xE131A28626F81AB2ULL, ped, compId); }
inline void CLEAR_ALL_PED_PROPS(Ped ped) { Invoke<void>(0xCD8A7537A9B52F06ULL, ped); }
inline void SET_PED_ARMOUR(Ped ped, int amount) { Invoke<void>(0xCEA04D83135264CCULL, ped, amount); }
inline int GET_PED_ARMOUR(Ped ped) { return Invoke<int>(0x9483AF821605B1D8ULL, ped); }
inline int GET_PED_MAX_HEALTH(Ped ped) { return Invoke<int>(0x4700A416E8324EF3ULL, ped); }
inline BOOL IS_PED_IN_ANY_VEHICLE(Ped ped, BOOL atGetIn) { return Invoke<BOOL>(0x997ABD671D25CA0BULL, ped, atGetIn); }
inline Vehicle GET_VEHICLE_PED_IS_IN(Ped ped, BOOL lastVehicle) { return Invoke<Vehicle>(0x9A9112A0FE9A4713ULL, ped, lastVehicle); }
inline void SET_PED_INTO_VEHICLE(Ped ped, Vehicle veh, int seatIndex) { Invoke<void>(0xF75B0D629E1C063DULL, ped, veh, seatIndex); }
inline Ped CREATE_PED(int pedType, Hash model, float x, float y, float z, float heading, BOOL isNet, BOOL bScriptHost) { return Invoke<Ped>(0xD49F9B0955C367DEULL, pedType, model, x, y, z, heading, isNet, bScriptHost); }
inline void DELETE_PED(Ped* ped) { Invoke<void>(0x9614299DCB53E54BULL, ped); }
inline void SET_PED_AS_NO_LONGER_NEEDED(Ped* ped) { Invoke<void>(0x2595DD4236549CE3ULL, ped); }
inline void TASK_COMBAT_PED(Ped ped, Ped target, int p2, int p3) { Invoke<void>(0xF166E48407BAC484ULL, ped, target, p2, p3); }
inline BOOL IS_PED_IN_COMBAT(Ped ped, Ped target) { return Invoke<BOOL>(0x4859F1FC66A6278EULL, ped, target); }
inline void SET_PED_RELATIONSHIP_GROUP_HASH(Ped ped, Hash group) { Invoke<void>(0xC80A74AC829DDD92ULL, ped, group); }
inline void ADD_RELATIONSHIP_GROUP(const char* name, Hash* outHash) { Invoke<Any>(0xF372BC22FCB88606ULL, name, outHash); }
inline void SET_RELATIONSHIP_BETWEEN_GROUPS(int rel, Hash g1, Hash g2) { Invoke<void>(0xBF25EB89375A37ADULL, rel, g1, g2); }
inline void SET_PED_COMBAT_ATTRIBUTES(Ped ped, int attr, BOOL enabled) { Invoke<void>(0x9F7794730795E019ULL, ped, attr, enabled); }
inline void SET_PED_ACCURACY(Ped ped, int acc) { Invoke<void>(0x7AEFB85C1D49DEB6ULL, ped, acc); }
inline void SET_PED_SEEING_RANGE(Ped ped, float value) { Invoke<void>(0xF29CF591C4BF6CEEULL, ped, value); }
inline void SET_PED_HEARING_RANGE(Ped ped, float value) { Invoke<void>(0x33A8F7F7D5F7F33CULL, ped, value); }
inline void SET_PED_ALERTNESS(Ped ped, int value) { Invoke<void>(0xDBA71115ED9941A6ULL, ped, value); }
inline void SET_PED_IS_DRUNK(Ped ped, BOOL toggle) { Invoke<void>(0x95D2D383D5396B8AULL, ped, toggle); }
inline void SHAKE_GAMEPLAY_CAM(const char* shakeName, float intensity) { Invoke<void>(0xFD55E49555E017CFULL, shakeName, intensity); }
inline void SET_TIMECYCLE_MODIFIER(const char* modifierName) { Invoke<void>(0x2C933ABF17A1DF41ULL, modifierName); }
inline void CLEAR_TIMECYCLE_MODIFIER() { Invoke<void>(0x0F07E7745A236711ULL); }
inline void SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(Ped ped, BOOL toggle) { Invoke<void>(0x9F8AA94D6D97DBF4ULL, ped, toggle); }

inline void ConfigureMissionPed(Ped ped, Hash relGroup, bool combatant, float seeingRange = 35.0f, float hearingRange = 25.0f) {
    SET_PED_RELATIONSHIP_GROUP_HASH(ped, relGroup);
    if (!combatant) {
        SET_PED_COMBAT_ATTRIBUTES(ped, 17, TRUE);
        SET_PED_COMBAT_ATTRIBUTES(ped, 46, FALSE);
        SET_PED_ALERTNESS(ped, 0);
    } else {
        SET_PED_COMBAT_ATTRIBUTES(ped, 46, TRUE);
        SET_PED_SEEING_RANGE(ped, seeingRange);
        SET_PED_HEARING_RANGE(ped, hearingRange);
    }
}

inline void TaskCombatIfNotInCombat(Ped ped, Ped target) {
    if (!IS_PED_IN_COMBAT(ped, target)) {
        TASK_COMBAT_PED(ped, target, 0, 16);
    }
}
inline void SET_PED_CAN_BE_TARGETTED(Ped ped, BOOL toggle) { Invoke<void>(0x63F58F7C80513AADULL, ped, toggle); }
inline void TASK_START_SCENARIO_IN_PLACE(Ped ped, const char* scenario, int unkDelay, BOOL playEnterAnim) { Invoke<void>(0x142A02425FF02BD9ULL, ped, scenario, unkDelay, playEnterAnim); }
inline void REQUEST_ANIM_DICT(const char* dict) { Invoke<void>(0xD3BD40951412FEF6ULL, dict); }
inline BOOL HAS_ANIM_DICT_LOADED(const char* dict) { return Invoke<BOOL>(0xD031A9162D01088CULL, dict); }
inline void TASK_PLAY_ANIM(Ped ped, const char* dict, const char* anim, float blendIn, float blendOut, int dur, int flag, float rate, BOOL lx, BOOL ly, BOOL lz) {
    Invoke<void>(0xEA47FE3719165B94ULL, ped, dict, anim, blendIn, blendOut, dur, flag, rate, lx, ly, lz);
}

// --- ROCKSTAR MOCAP CUTSCENES ---
inline void REQUEST_CUTSCENE(const char* name, int flags) { Invoke<void>(0x7A86743F475D9E09ULL, name, flags); }
inline BOOL HAS_CUTSCENE_LOADED() { return Invoke<BOOL>(0xC59F528E9AB9F339ULL); }
inline void START_CUTSCENE(int flags) { Invoke<void>(0x186D5CB5E7B0FF7BULL, flags); }
inline void REMOVE_CUTSCENE() { Invoke<void>(0x440AF51A3462B86FULL); }
inline BOOL IS_CUTSCENE_ACTIVE() { return Invoke<BOOL>(0x991251AFC3981F84ULL); }
inline BOOL IS_CUTSCENE_PLAYING() { return Invoke<BOOL>(0xD3C2E180A40F031EULL); }
inline int GET_CUTSCENE_TIME() { return Invoke<int>(0xE625BEABBAFFDAB9ULL); }
inline int GET_CUTSCENE_TOTAL_DURATION() { return Invoke<int>(0xEE53B14A19E480D4ULL); }
inline void SET_CUTSCENE_FADE_VALUES(BOOL p0, BOOL p1, BOOL p2, BOOL p3) { Invoke<void>(0x8093F23ABACCC7D4ULL, p0, p1, p2, p3); }
inline void REGISTER_ENTITY_FOR_CUTSCENE(Entity ent, const char* sceneHandle, int usage, Hash model, int flags) {
    Invoke<void>(0xE40C1C56DF95C2E8ULL, ent, sceneHandle, usage, model, flags);
}

// --- WEAPON ---
inline void GIVE_WEAPON_TO_PED(Ped ped, Hash weapon, int ammo, BOOL hidden, BOOL equipNow) { Invoke<void>(0xBF0FD6E56C964FCBULL, ped, weapon, ammo, hidden, equipNow); }
inline void REMOVE_ALL_PED_WEAPONS(Ped ped, BOOL p1) { Invoke<void>(0xF25DF915FA38C5F3ULL, ped, p1); }

// --- ENTITY ---
inline BOOL DOES_ENTITY_EXIST(Entity e) { return Invoke<BOOL>(0x7239B21A38F536BAULL, e); }
inline BOOL IS_ENTITY_DEAD(Entity e) { return Invoke<BOOL>(0x5F9532F3B5CC2551ULL, e); }
inline Vector3 GET_ENTITY_COORDS(Entity e, BOOL alive) { return Invoke<Vector3>(0x3FEF770D40960D5AULL, e, alive); }
inline void SET_ENTITY_COORDS(Entity e, float x, float y, float z, BOOL xAxis, BOOL yAxis, BOOL zAxis, BOOL clearArea) { Invoke<void>(0x06843DA7060A026BULL, e, x, y, z, xAxis, yAxis, zAxis, clearArea); }
inline float GET_ENTITY_HEADING(Entity e) { return Invoke<float>(0xE83D4F9BA2A38914ULL, e); }
inline void SET_ENTITY_HEADING(Entity e, float heading) { Invoke<void>(0x8E2530AA8ADA980EULL, e, heading); }
inline Hash GET_ENTITY_MODEL(Entity e) { return Invoke<Hash>(0x9F47B058362C84B5ULL, e); }
inline int GET_ENTITY_HEALTH(Entity e) { return Invoke<int>(0xEEF059FAD016D209ULL, e); }
inline void SET_ENTITY_HEALTH(Entity e, int health) { Invoke<void>(0x6B76DC1F3AE6E6A3ULL, e, health); }
inline void SET_ENTITY_AS_MISSION_ENTITY(Entity e, BOOL p1, BOOL p2) { Invoke<void>(0xAD738C3085FE7E11ULL, e, p1, p2); }
inline Entity GET_CLOSEST_OBJECT_OF_TYPE(float x, float y, float z, float radius, Hash modelHash, BOOL isMission, BOOL p6, BOOL p7) {
    return Invoke<Entity>(0xE143FA2249364369ULL, x, y, z, radius, modelHash, isMission, p6, p7);
}
inline void FREEZE_ENTITY_POSITION(Entity e, BOOL toggle) { Invoke<void>(0x428CA6DBD1094446ULL, e, toggle); }
inline void SET_ENTITY_INVINCIBLE(Entity e, BOOL toggle) { Invoke<void>(0x3882114BDE571AD4ULL, e, toggle); }
inline Vector3 GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity e, float ox, float oy, float oz) { return Invoke<Vector3>(0x1899F328B0E12848ULL, e, ox, oy, oz); }
inline Vector3 GET_ENTITY_FORWARD_VECTOR(Entity e) { return Invoke<Vector3>(0x0A794A5A57F8DF91ULL, e); }

// --- VEHICLE ---
inline Vehicle CREATE_VEHICLE(Hash model, float x, float y, float z, float heading, BOOL isNet, BOOL bScriptHost) {
    Vehicle v = Invoke<Vehicle>(0xAF35D0D2583051B0ULL, model, x, y, z, heading, isNet, bScriptHost);
    if (v != 0 && DOES_ENTITY_EXIST(v)) {
        // Set MPBitset bit 30 so Story Mode's shop_controller never deletes GTAO DLC vehicles when entered!
        Invoke<BOOL>(0x0CE3AA5E1CA19E10ULL, v, "MPBitset", (1 << 30));
    }
    return v;
}
inline void DELETE_VEHICLE(Vehicle* v) { Invoke<void>(0xEA386986E786A54FULL, v); }
inline void SET_VEHICLE_AS_NO_LONGER_NEEDED(Vehicle* v) { Invoke<void>(0x629BFA74418D6239ULL, v); }
inline BOOL SET_VEHICLE_ON_GROUND_PROPERLY(Vehicle v) { return Invoke<BOOL>(0x49733E92263139D1ULL, v); }
inline void SET_VEHICLE_COLOURS(Vehicle v, int primary, int secondary) { Invoke<void>(0x4F1D4BE3A7F24601ULL, v, primary, secondary); }
inline void GET_VEHICLE_COLOURS(Vehicle v, int* primary, int* secondary) { Invoke<void>(0xA19435F193E081ACULL, v, primary, secondary); }
inline void SET_VEHICLE_MOD_KIT(Vehicle v, int modKit) { Invoke<void>(0x1F2AA07F00B3217AULL, v, modKit); }
inline void SET_VEHICLE_MOD(Vehicle v, int modType, int modIndex, BOOL customTires) { Invoke<void>(0x6AF0636DDEDCB6DDULL, v, modType, modIndex, customTires); }
inline int GET_VEHICLE_MOD(Vehicle v, int modType) { return Invoke<int>(0x772960298DA26FDBULL, v, modType); }
inline int GET_NUM_VEHICLE_MODS(Vehicle v, int modType) { return Invoke<int>(0xE38E9162A2500646ULL, v, modType); }
inline void TOGGLE_VEHICLE_MOD(Vehicle v, int modType, BOOL toggle) { Invoke<void>(0x2A1F4F37F95BAD08ULL, v, modType, toggle); }
inline BOOL IS_TOGGLE_MOD_ON(Vehicle v, int modType) { return Invoke<BOOL>(0x84B233A8C8FC8AE7ULL, v, modType); }
inline void SET_VEHICLE_NUMBER_PLATE_TEXT(Vehicle v, const char* plate) { Invoke<void>(0x95A88F0B409CDA47ULL, v, plate); }
inline const char* GET_VEHICLE_NUMBER_PLATE_TEXT(Vehicle v) { return Invoke<const char*>(0x7CE1CCB9B293020EULL, v); }
inline const char* GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(Hash model) { return Invoke<const char*>(0xB215AAC32D25D019ULL, model); }
inline void SET_VEHICLE_FIXED(Vehicle v) { Invoke<void>(0x115722B1B9C14C1CULL, v); }
inline void SET_VEHICLE_DIRT_LEVEL(Vehicle v, float level) { Invoke<void>(0x79D3B596FE44EE8BULL, v, level); }
inline void SET_VEHICLE_DOORS_LOCKED(Vehicle v, int status) { Invoke<void>(0xB664292EAECF7FA6ULL, v, status); }
inline void SET_VEHICLE_FORWARD_SPEED(Vehicle v, float speed) { Invoke<void>(0xAB54A438726D25D5ULL, v, speed); }
inline void SET_VEHICLE_NUMBER_PLATE_TEXT_INDEX(Vehicle v, int idx) { Invoke<void>(0x9088EB5A43FFB0A1ULL, v, idx); }
inline BOOL IS_ANY_VEHICLE_NEAR_POINT(float x, float y, float z, float r) { return Invoke<BOOL>(0x61E1DD6125A3EEE6ULL, x, y, z, r); }
inline int GET_VEHICLE_CLASS_FROM_NAME(Hash model) { return Invoke<int>(0xDEDF1C8BD47C2200ULL, model); }
inline float GET_VEHICLE_MODEL_ESTIMATED_MAX_SPEED(Hash model) { return Invoke<float>(0xF417C2502FFFED43ULL, model); }
inline float GET_VEHICLE_MODEL_ACCELERATION(Hash model) { return Invoke<float>(0x8C044C5C84505B6AULL, model); }
inline float GET_VEHICLE_MODEL_MAX_BRAKING(Hash model) { return Invoke<float>(0xDC53FD41B4ED944CULL, model); }
inline float GET_VEHICLE_MODEL_MAX_TRACTION(Hash model) { return Invoke<float>(0x539DE94D44FDFD0DULL, model); }
inline int GET_VEHICLE_MODEL_NUMBER_OF_SEATS(Hash model) { return Invoke<int>(0x2AD93716F184EDA4ULL, model); }
inline const char* GET_MAKE_NAME_FROM_VEHICLE_MODEL(Hash model) { return Invoke<const char*>(0xF7AF4F159FF99F97ULL, model); }
inline int GET_NUM_DLC_VEHICLES() { return Invoke<int>(0xA7A866D21CD2329BULL); }
inline Hash GET_DLC_VEHICLE_MODEL(int idx) { return Invoke<Hash>(0xECC01B7C5763333CULL, idx); }
inline Ped CREATE_RANDOM_PED_AS_DRIVER(Vehicle v, BOOL retHandle) { return Invoke<Ped>(0x9B62392B474F44A0ULL, v, retHandle); }
inline void TASK_VEHICLE_DRIVE_WANDER(Ped ped, Vehicle v, float speed, int style) { Invoke<void>(0x480142959D337D00ULL, ped, v, speed, style); }
inline BOOL GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION(float x, float y, float z, float dx, float dy, float dz, int nth, Vector3* outPos, float* outHead, int nodeType, float p10, float p11) {
    return Invoke<BOOL>(0x45905BE8654AE067ULL, x, y, z, dx, dy, dz, nth, outPos, outHead, nodeType, p10, p11);
}
inline BOOL GET_VEHICLE_NODE_PROPERTIES(float x, float y, float z, int* density, int* flags) {
    return Invoke<BOOL>(0x0568566ACBB5DEDCULL, x, y, z, density, flags);
}
inline BOOL IS_POINT_ON_ROAD(float x, float y, float z, Entity e) { return Invoke<BOOL>(0x125BF4ABFC536B09ULL, x, y, z, e); }
inline const char* GET_NAME_OF_ZONE(float x, float y, float z) { return Invoke<const char*>(0xCD90657D4C30E1CAULL, x, y, z); }
inline char* GET_LABEL_TEXT(const char* label) { return Invoke<char*>(0x7B5280EBA9840C72ULL, label); }
inline BOOL DOES_TEXT_LABEL_EXIST(const char* label) { return Invoke<BOOL>(0xAC09CA973C564252ULL, label); }
inline void REQUEST_ADDITIONAL_TEXT(const char* gxt, int slot) { Invoke<void>(0x71A78003C8E71424ULL, gxt, slot); }
inline void REQUEST_ADDITIONAL_TEXT_FOR_DLC(const char* gxt, int slot) { Invoke<void>(0x6009F9F1AE90D8A6ULL, gxt, slot); }
inline BOOL HAS_ADDITIONAL_TEXT_LOADED(int slot) { return Invoke<BOOL>(0x02245FE4BED318B8ULL, slot); }
inline BOOL HAS_THIS_ADDITIONAL_TEXT_LOADED(const char* gxt, int slot) { return Invoke<BOOL>(0xADBF060E2B30C5BCULL, gxt, slot); }
inline void CLEAR_ADDITIONAL_TEXT(int slot, BOOL p1) { Invoke<void>(0x2A179DF17CCF04CDULL, slot, p1); }

// --- SCRIPTED PHONE CONVERSATIONS & 3D MOBILE PHONE ---
inline void CREATE_NEW_SCRIPTED_CONVERSATION() { Invoke<void>(0xD2C91A0B572AAE56ULL); }
inline void ADD_PED_TO_CONVERSATION(int speakerId, Ped ped, const char* voiceName) { Invoke<void>(0x95D9F4BC443956E7ULL, speakerId, ped, voiceName); }
inline void SET_POSITION_FOR_NULL_CONV_PED(int speakerId, float x, float y, float z) { Invoke<void>(0x33E3C6C6F2F0B506ULL, speakerId, x, y, z); }
inline void SET_CONVERSATION_AUDIO_CONTROLLED_BY_ANIM(BOOL toggle) { Invoke<void>(0x0B568201DD99F0EBULL, toggle); }
inline void SET_CONVERSATION_AUDIO_PLACEHOLDER(BOOL toggle) { Invoke<void>(0x61631F5DF50D1C34ULL, toggle); }
inline void ADD_LINE_TO_CONVERSATION(int speakerId, const char* audioFile, const char* subtitleLabel, int listenerId, int audibility, BOOL isSingleLine, BOOL p6, BOOL p7, BOOL p8, int p9, BOOL p10, BOOL p11, BOOL p12) {
    Invoke<void>(0xC5EF963405593646ULL, speakerId, audioFile, subtitleLabel, listenerId, audibility, isSingleLine, p6, p7, p8, p9, p10, p11, p12);
}
inline void START_SCRIPT_PHONE_CONVERSATION(BOOL displaySubtitles, BOOL addToBriefScreen) { Invoke<void>(0x252E5F915EABB675ULL, displaySubtitles, addToBriefScreen); }
inline void START_SCRIPT_CONVERSATION(BOOL displaySubtitles, BOOL addToBriefScreen, BOOL cloneConversation, BOOL interruptible) {
    Invoke<void>(0x6B17C62C9635D2DCULL, displaySubtitles, addToBriefScreen, cloneConversation, interruptible);
}
inline BOOL IS_SCRIPTED_CONVERSATION_ONGOING() { return Invoke<BOOL>(0x16754C556D2EDE3DULL); }
inline BOOL IS_SCRIPTED_CONVERSATION_LOADED() { return Invoke<BOOL>(0xDF0D54BE7A776737ULL); }
inline int STOP_SCRIPTED_CONVERSATION(BOOL p0) { return Invoke<int>(0xD79DEEFB53455EBAULL, p0); }

inline void REQUEST_CUTSCENE_WITH_PLAYBACK_LIST(const char* name, int playbackFlags, int flags) { Invoke<void>(0xC23DE0E91C30B58CULL, name, playbackFlags, flags); }
inline BOOL CAN_REQUEST_ASSETS_FOR_CUTSCENE_ENTITY() { return Invoke<BOOL>(0xB56BBBCC2955D9CBULL); }
inline void SET_CUTSCENE_ENTITY_STREAMING_FLAGS(const char* name, int p1, int p2) { Invoke<void>(0x4C61C75BEE8184C2ULL, name, p1, p2); }
inline void SET_CUTSCENE_PED_COMPONENT_VARIATION_FROM_PED(const char* name, Ped ped, Hash model) { Invoke<void>(0x2A56C06EBEF2B0D9ULL, name, ped, model); }
inline Ped CLONE_PED(Ped ped, float heading, BOOL networkHandle, BOOL pedHandle) { return Invoke<Ped>(0xEF29A16337FACADBULL, ped, heading, networkHandle, pedHandle); }

inline BOOL DECOR_SET_INT(Entity entity, const char* propName, int value) { return Invoke<BOOL>(0x0CE3AA5E1CA19E10ULL, entity, propName, value); }
inline BOOL DECOR_EXIST_ON(Entity entity, const char* propName) { return Invoke<BOOL>(0x05661B80A8C9165FULL, entity, propName); }
inline BOOL IS_NEW_LOAD_SCENE_ACTIVE() { return Invoke<BOOL>(0xA41A05B6CB741B85ULL); }
inline void NEW_LOAD_SCENE_STOP() { Invoke<void>(0xC197616D221FF4A4ULL); }

// Protect any spawned GTA Online DLC vehicle from Story Mode shop_controller despawn
inline void ProtectMpVehicle(Vehicle v) {
    if (v != 0 && DOES_ENTITY_EXIST(v)) {
        DECOR_SET_INT(v, "MPBitset", (1 << 30));
    }
}

inline void CREATE_MOBILE_PHONE(int phoneType) { Invoke<void>(0xA4E8E696C532FBC7ULL, phoneType); }
inline void SET_MOBILE_PHONE_SCALE(float scale) { Invoke<void>(0xCBDD322A73D6D932ULL, scale); }
inline void SET_MOBILE_PHONE_POSITION(float x, float y, float z) { Invoke<void>(0x693A5C6D6734085BULL, x, y, z); }
inline void SET_MOBILE_PHONE_ROTATION(float rx, float ry, float rz, int order) { Invoke<void>(0xBB779C0CA917E865ULL, rx, ry, rz, order); }
inline void GET_MOBILE_PHONE_RENDER_ID(int* renderId) { Invoke<void>(0xB4A53E05F68B6FA1ULL, renderId); }
inline void SET_TEXT_RENDER_ID(int renderId) { Invoke<void>(0x5F15302936E07111ULL, renderId); }
inline int GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID() { return Invoke<int>(0x52F0982D7FD156B6ULL); }
inline void DRAW_SCALEFORM_MOVIE(int handle, float x, float y, float w, float h, int r, int g, int b, int a, int unk) {
    Invoke<void>(0x54972ADAF0294A93ULL, handle, x, y, w, h, r, g, b, a, unk);
}
inline void DRAW_SCALEFORM_MOVIE_FULLSCREEN(int handle, int r, int g, int b, int a, int unk) {
    Invoke<void>(0x0DF606929C105BE1ULL, handle, r, g, b, a, unk);
}

// --- HUD / GRAPHICS / BLIPS ---
inline void DRAW_RECT(float x, float y, float w, float h, int r, int g, int b, int a) { Invoke<void>(0x3A618A217E5154F0ULL, x, y, w, h, r, g, b, a); }
inline void DRAW_SPRITE(const char* texDict, const char* texName, float x, float y, float w, float h, float heading, int r, int g, int b, int a) {
    Invoke<void>(0xE7FFAE5EBF23D890ULL, texDict, texName, x, y, w, h, heading, r, g, b, a);
}
inline void SET_TEXT_FONT(int font) { Invoke<void>(0x66E0276CC5F6B9DAULL, font); }
inline void SET_TEXT_SCALE(float s0, float s1) { Invoke<void>(0x07C837F9A01C34C9ULL, s0, s1); }
inline void SET_TEXT_COLOUR(int r, int g, int b, int a) { Invoke<void>(0xBE6B23FFA53FB442ULL, r, g, b, a); }
inline void SET_TEXT_CENTRE(BOOL align) { Invoke<void>(0xC02F4DBFB51D988BULL, align); }
inline void SET_TEXT_RIGHT_JUSTIFY(BOOL toggle) { Invoke<void>(0x6B3C4650BC8BEE47ULL, toggle); }
inline void SET_TEXT_WRAP(float start, float end) { Invoke<void>(0x63145D9C883A1A70ULL, start, end); }
inline void SET_TEXT_OUTLINE() { Invoke<void>(0x2513DFB0FB8400FEULL); }
inline void SET_TEXT_DROP_SHADOW() { Invoke<void>(0x1CA3E9EAC9D93E5EULL); }
inline void BEGIN_TEXT_COMMAND_DISPLAY_TEXT(const char* entry) { Invoke<void>(0x25FBB336DF1804CBULL, entry); }
inline void ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(const char* text) { Invoke<void>(0x6C188BE134E074AAULL, text); }
inline void END_TEXT_COMMAND_DISPLAY_TEXT(float x, float y) { Invoke<void>(0xCD015E5BB0D96A57ULL, x, y); }

inline void BEGIN_TEXT_COMMAND_THEFEED_POST(const char* type) { Invoke<void>(0x202709F4C58A0424ULL, type); }
inline int END_TEXT_COMMAND_THEFEED_POST_TICKER(BOOL blink, BOOL p1) { return Invoke<int>(0x2ED7843F8F801023ULL, blink, p1); }
inline void BEGIN_TEXT_COMMAND_DISPLAY_HELP(const char* type) { Invoke<void>(0x8509B634FBE7DA11ULL, type); }
inline void END_TEXT_COMMAND_DISPLAY_HELP(int shape, BOOL loop, BOOL beep, int duration) { Invoke<void>(0x238FFE5C7B0498A6ULL, shape, loop, beep, duration); }

inline Blip ADD_BLIP_FOR_COORD(float x, float y, float z) { return Invoke<Blip>(0x5A039BB0BCA604B6ULL, x, y, z); }
inline Blip ADD_BLIP_FOR_RADIUS(float x, float y, float z, float radius) { return Invoke<Blip>(0x46818D79B1F7499AULL, x, y, z, radius); }
inline Blip ADD_BLIP_FOR_ENTITY(Entity e) { return Invoke<Blip>(0x5CDE92C702A8FCE7ULL, e); }
inline void SET_BLIP_COORDS(Blip b, float x, float y, float z) { Invoke<void>(0xAE2AF67E9D9AF65DULL, b, x, y, z); }
inline void SET_BLIP_ALPHA(Blip b, int alpha) { Invoke<void>(0x45FF974EEE1C8734ULL, b, alpha); }
inline void SET_BLIP_SPRITE(Blip b, int sprite) { Invoke<void>(0xDF735600A4696DAFULL, b, sprite); }
inline void SET_BLIP_COLOUR(Blip b, int color) { Invoke<void>(0x03D7FB09E75D6B7EULL, b, color); }
inline void SET_BLIP_SCALE(Blip b, float scale) { Invoke<void>(0xD38744167B2FA257ULL, b, scale); }
inline void SET_BLIP_AS_SHORT_RANGE(Blip b, BOOL toggle) { Invoke<void>(0xBE8BE4FE60E27B72ULL, b, toggle); }
inline void SET_BLIP_ROUTE(Blip b, BOOL enabled) { Invoke<void>(0x4F7D8A9BFB0B43E9ULL, b, enabled); }
inline void REMOVE_BLIP(Blip* b) { Invoke<void>(0x86A652570E5F25DDULL, b); }
inline BOOL DOES_BLIP_EXIST(Blip b) { return Invoke<BOOL>(0xA6DB27D19ECBB7DAULL, b); }
inline void BEGIN_TEXT_COMMAND_SET_BLIP_NAME(const char* gxt) { Invoke<void>(0xF9113A30DE5C6670ULL, gxt); }
inline void END_TEXT_COMMAND_SET_BLIP_NAME(Blip b) { Invoke<void>(0xBC38B49BCB83BC9BULL, b); }

inline void DRAW_MARKER(int type, float x, float y, float z,
                        float dx, float dy, float dz,
                        float rx, float ry, float rz,
                        float sx, float sy, float sz,
                        int r, int g, int b, int a,
                        BOOL bob, BOOL faceCam, int p19, BOOL rotate,
                        const char* texDict, const char* texName, BOOL drawOnEnts) {
    Invoke<void>(0x28477EC23D892089ULL, type, x, y, z, dx, dy, dz, rx, ry, rz, sx, sy, sz,
                 r, g, b, a, bob, faceCam, p19, rotate, texDict, texName, drawOnEnts);
}

// --- CONTROLS / MISC / AUDIO / WORLD ---
inline void DISABLE_CONTROL_ACTION(int group, int control, BOOL disable) { Invoke<void>(0xFE99B66D079CF6BCULL, group, control, disable); }
inline BOOL IS_CONTROL_JUST_PRESSED(int group, int control) { return Invoke<BOOL>(0x580417101DDB492FULL, group, control); }
inline BOOL IS_DISABLED_CONTROL_JUST_PRESSED(int group, int control) { return Invoke<BOOL>(0x91AEF906BCA88877ULL, group, control); }
inline BOOL IS_CONTROL_PRESSED(int group, int control) { return Invoke<BOOL>(0xF3A21BCD95725A4AULL, group, control); }
inline BOOL IS_DISABLED_CONTROL_PRESSED(int group, int control) { return Invoke<BOOL>(0xE2587F8CBBD87B1DULL, group, control); }
inline BOOL IS_USING_KEYBOARD_AND_MOUSE(int inputGroup) { return Invoke<BOOL>(0xA571D46727E2B718ULL, inputGroup); }
inline BOOL IS_ENTITY_IN_WATER(Entity e) { return Invoke<BOOL>(0xCFB0A0D8EDD145A3ULL, e); }
inline void SET_VEHICLE_ENGINE_ON(Vehicle v, BOOL value, BOOL instantly, BOOL noAutoTurnOn) { Invoke<void>(0x2497C4717C8B881EULL, v, value, instantly, noAutoTurnOn); }
inline BOOL GET_GROUND_Z_FOR_3D_COORD(float x, float y, float z, float* outZ, BOOL p4) { return Invoke<BOOL>(0xC906A7DAB05C8D2BULL, x, y, z, outZ, p4); }
inline DWORD GET_GAME_TIMER() { return Invoke<DWORD>(0x9CD27B0045628463ULL); }
inline void PLAY_SOUND_FRONTEND(int soundId, const char* soundName, const char* setName, BOOL p3) { Invoke<void>(0x67C540AA08E4A6F5ULL, soundId, soundName, setName, p3); }
inline void SET_AUDIO_FLAG(const char* flagName, BOOL toggle) { Invoke<void>(0xB9EFD5C25018725AULL, flagName, toggle); }
inline BOOL REQUEST_SCRIPT_AUDIO_BANK(const char* bankName, BOOL p1) { return Invoke<BOOL>(0x2F844A8B08D76685ULL, bankName, p1); }
inline void SET_STATIC_EMITTER_ENABLED(const char* emitterName, BOOL toggle) { Invoke<void>(0x399D2D3B33F1B8EBULL, emitterName, toggle); }
inline void SET_EMITTER_RADIO_STATION(const char* emitterName, const char* station) { Invoke<void>(0xACF57305B12AF907ULL, emitterName, station); }
inline BOOL IS_SCREEN_FADED_OUT() { return Invoke<BOOL>(0xB16FCE9DDC7BA182ULL); }
inline void DO_SCREEN_FADE_OUT(int ms) { Invoke<void>(0x891B5B39AC6302AFULL, ms); }
inline void DO_SCREEN_FADE_IN(int ms) { Invoke<void>(0xD4E8E24955024033ULL, ms); }
inline void SET_CLOCK_TIME(int h, int m, int s) { Invoke<void>(0x47C3B5848C3E45D8ULL, h, m, s); }
inline void SET_WEATHER_TYPE_NOW_PERSIST(const char* weather) { Invoke<void>(0xED712CA327900C8AULL, weather); }
inline void CLEAR_AREA_OF_VEHICLES(float x, float y, float z, float r, BOOL p4, BOOL p5, BOOL p6, BOOL p7, BOOL p8) { Invoke<void>(0x01C7B9B38428AEB6ULL, x, y, z, r, p4, p5, p6, p7, p8); }
inline void TERMINATE_ALL_SCRIPTS_WITH_THIS_NAME(const char* name) { Invoke<void>(0x9DC711BC69C548DFULL, name); }
inline void SET_MISSION_FLAG(BOOL toggle) { Invoke<void>(0xC4301E5121A0ED73ULL, toggle); }
inline void RENDER_SCRIPT_CAMS(BOOL render, BOOL ease, int easeTime, BOOL p3, BOOL p4) { Invoke<void>(0x07E5B515DB0636FCULL, render, ease, easeTime, p3, p4); }
inline void STOP_CUTSCENE_IMMEDIATELY() { Invoke<void>(0xD220BDD222AC4A1EULL); }
inline void SET_PLAYER_CONTROL(Player p, BOOL toggle, int flags) { Invoke<void>(0x8D32347D6D4C40A2ULL, p, toggle, flags); }
inline void CLEAR_PED_TASKS_IMMEDIATELY(Ped ped) { Invoke<void>(0xAAA34F8A7CB32098ULL, ped); }
inline void DISABLE_AUTOMATIC_RESPAWN(BOOL disable) { Invoke<void>(0x2C2B3493FBF51C71ULL, disable); }
inline void IGNORE_NEXT_RESTART(BOOL toggle) { Invoke<void>(0x21FFB63D8C615361ULL, toggle); }
inline void SET_FADE_OUT_AFTER_DEATH(BOOL toggle) { Invoke<void>(0x4A18E01DF2C87B86ULL, toggle); }
inline void SET_FADE_IN_AFTER_DEATH_ARREST(BOOL toggle) { Invoke<void>(0xDA66D2796BA33F12ULL, toggle); }
inline void NETWORK_RESURRECT_LOCAL_PLAYER(float x, float y, float z, float heading, int nChangeTime, BOOL bLeaveDeadPed, BOOL bUnk = FALSE, int p7 = 0, int p8 = 0) { Invoke<void>(0xEA23C49EAA83ACFBULL, x, y, z, heading, nChangeTime, bLeaveDeadPed, bUnk, p7, p8); }
inline void FORCE_GAME_STATE_PLAYING() { Invoke<void>(0xC0AA53F866B3134DULL); }
inline void DISPLAY_RADAR(BOOL toggle) { Invoke<void>(0xA0EBB943C300E693ULL, toggle); }
inline void DISPLAY_HUD(BOOL toggle) { Invoke<void>(0xA6294919E56FF02AULL, toggle); }
inline void UNLOCK_MINIMAP_POSITION() { Invoke<void>(0x3E93E06DB8EF1F30ULL); }
inline void UNLOCK_MINIMAP_ANGLE() { Invoke<void>(0x8183455E16C42E3AULL); }
inline void CLEAR_FOCUS() { Invoke<void>(0x31B73D1EA9F01DA2ULL); }
inline void SET_FOCUS_ENTITY(Entity e) { Invoke<void>(0x198F77705FA0931DULL, e); }
inline void SET_TIME_SCALE(float scale) { Invoke<void>(0x1D408577D440E81EULL, scale); }
inline void STOP_ALL_SCREEN_EFFECTS() { Invoke<void>(0xB4EDDC19532BFB85ULL); }
inline void DESTROY_ALL_CAMS(BOOL destroy) { Invoke<void>(0x8E5FB15663F79120ULL, destroy); }
inline int CREATE_CAM_WITH_PARAMS(const char* camName, float posX, float posY, float posZ, float rotX, float rotY, float rotZ, float fov, BOOL p8, int p9) {
    return Invoke<int>(0xB51194800B257161ULL, camName, posX, posY, posZ, rotX, rotY, rotZ, fov, p8, p9);
}
inline void SET_CAM_ACTIVE(int cam, BOOL active) { Invoke<void>(0x026FB97D0A425F84ULL, cam, active); }
inline void POINT_CAM_AT_COORD(int cam, float x, float y, float z) { Invoke<void>(0xF75497BB865F0803ULL, cam, x, y, z); }
inline int CREATE_OBJECT(Hash modelHash, float x, float y, float z, BOOL isNetwork, BOOL netMissionEntity, BOOL doorFlag) {
    return Invoke<int>(0x509D5878EB39E842ULL, modelHash, x, y, z, isNetwork, netMissionEntity, doorFlag);
}
inline void DELETE_OBJECT(int* obj) { Invoke<void>(0x539E0AE3E6634B9FULL, obj); }
inline int GET_PED_BONE_INDEX(Ped ped, int boneId) { return Invoke<int>(0x3F428D08BE5AAE31ULL, ped, boneId); }
inline void ATTACH_ENTITY_TO_ENTITY(Entity e1, Entity e2, int boneIndex, float x, float y, float z, float rx, float ry, float rz,
                                    BOOL p9, BOOL useSoftPinning, BOOL collision, BOOL isPed, int vertexIndex, BOOL fixedRot) {
    Invoke<void>(0x6B9BBD38AB0796DFULL, e1, e2, boneIndex, x, y, z, rx, ry, rz, p9, useSoftPinning, collision, isPed, vertexIndex, fixedRot);
}

inline void TASK_ENTER_VEHICLE(Ped ped, Vehicle veh, int timeout, int seat, float speed, int flag, Any p6) {
    Invoke<void>(0xC20E50AA46D09CA8ULL, ped, veh, timeout, seat, speed, flag, p6);
}
inline void TASK_LEAVE_VEHICLE(Ped ped, Vehicle veh, int flags) {
    Invoke<void>(0xD3DBCE61A490BE02ULL, ped, veh, flags);
}
inline void TASK_WANDER_STANDARD(Ped ped, float p1, int p2) {
    Invoke<void>(0xBB9CE077274F6A1BULL, ped, p1, p2);
}
inline void ATTACH_VEHICLE_TO_TOW_TRUCK(Vehicle towTruck, Vehicle vehicle, BOOL rear, float hookOffsetX, float hookOffsetY, float hookOffsetZ) {
    Invoke<void>(0x29A16F8D621C4508ULL, towTruck, vehicle, rear, hookOffsetX, hookOffsetY, hookOffsetZ);
}
inline void DETACH_VEHICLE_FROM_TOW_TRUCK(Vehicle towTruck, Vehicle vehicle) {
    Invoke<void>(0xC2DB6B6708350ED8ULL, towTruck, vehicle);
}
inline void SET_ENTITY_MAX_HEALTH(Entity entity, int value) {
    Invoke<void>(0x166E7CF68597D8B5ULL, entity, value);
}
inline void SET_ENTITY_VISIBLE(Entity entity, BOOL toggle, BOOL unk) {
    Invoke<void>(0xEA1C610A04DB6BBBULL, entity, toggle, unk);
}
inline void SET_CUTSCENE_ORIGIN(float x, float y, float z, float heading, int p4) {
    Invoke<void>(0xB812B3FD1C01CF27ULL, x, y, z, heading, p4);
}
inline BOOL IS_VALID_INTERIOR(Interior id) {
    return Invoke<BOOL>(0x26B0E73D7EAAF4D3ULL, id);
}
inline void DISABLE_INTERIOR(Interior id, BOOL toggle) {
    Invoke<void>(0x6170941419D7D8ECULL, id, toggle);
}
inline BOOL IS_INTERIOR_DISABLED(Interior id) {
    return Invoke<BOOL>(0xBC5115A5A939DD15ULL, id);
}
inline BOOL HAS_PED_GOT_WEAPON(Ped ped, Hash weapon, BOOL p2) {
    return Invoke<BOOL>(0x8DECB02F88F428BCULL, ped, weapon, p2);
}
inline int GET_NUMBER_OF_STREAMING_REQUESTS() {
    return Invoke<int>(0x4060057271CEBC89ULL);
}
inline void RESURRECT_PED(Ped ped) {
    Invoke<void>(0x71BC8E838B9C6035ULL, ped);
}
inline void RESET_PED_VISIBLE_DAMAGE(Ped ped) {
    Invoke<void>(0x3AC1F7B898F30C05ULL, ped);
}

// --- HELPERS ---
inline void Notify(const std::string& msg) {
    BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(msg.c_str());
    END_TEXT_COMMAND_THEFEED_POST_TICKER(FALSE, TRUE);
}

inline void ShowHelp(const std::string& msg) {
    BEGIN_TEXT_COMMAND_DISPLAY_HELP("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(msg.c_str());
    END_TEXT_COMMAND_DISPLAY_HELP(0, FALSE, TRUE, -1);
}

inline float Distance3D(const Vector3& a, const Vector3& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline bool LoadModel(Hash model, DWORD timeoutMs = 4000) {
    if (!IS_MODEL_IN_CDIMAGE(model)) return false;
    REQUEST_MODEL(model);
    DWORD start = GET_GAME_TIMER();
    while (!HAS_MODEL_LOADED(model)) {
        if (GET_GAME_TIMER() - start > timeoutMs) {
            SET_MODEL_AS_NO_LONGER_NEEDED(model);
            return false;
        }
        Wait(0);
    }
    return true;
}

} // namespace lso::natives
