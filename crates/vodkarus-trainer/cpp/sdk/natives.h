#pragma once

#include "native_caller.h"
#include <cstring>

namespace shvi::natives
{

    namespace PLAYER
    {
        inline Ped  GET_PLAYER_PED(Player playerIndex = 0)            { return invoke<Ped>(0x2DFE46C8D8A0DAA1ull, playerIndex); }
        inline Ped  PLAYER_PED_ID()                                   { return invoke<Ped>(0x6471F11FF69D8A77ull); }
        inline void SET_PLAYER_INVINCIBLE(Ped ped, bool toggle)       { invoke<void>(0x3CDC5451252F7504ull, ped, toggle); }
        inline int  GET_PLAYER_WANTED_LEVEL(Ped ped)                  { return invoke<int>(0xF6740262543ACD06ull, ped); }
        inline void CLEAR_PLAYER_WANTED_LEVEL(Ped ped)                { invoke<void>(0x6D738559B1B46693ull, ped); }
        inline void SET_MAX_WANTED_LEVEL(int maxStars)                { invoke<void>(0x11DC91E6D75B42D3ull, maxStars); }
        inline void SET_PLAYER_WANTED_LEVEL(Ped ped, int stars, bool disableNoMission = false)
        {
            invoke<void>(0x88C97E5E37D82C5Full, ped, stars, disableNoMission);
        }
        inline void SET_PLAYER_UNDERWATER_BREATH_PERCENT(Player playerIndex, float percent)
        {
            invoke<void>(0x16CA1E254AE061BDull, playerIndex, percent);
        }
        inline bool GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(Player playerIndex, Entity* outEntity)
        {
            return invoke<int>(0xF47CF152597E83EEull, playerIndex, outEntity) != 0;
        }
        inline bool IS_PLAYER_FREE_AIMING(Player playerIndex = 0)
        {
            return invoke<int>(0xB41E31626C906982ull, playerIndex) != 0;
        }
        inline void SET_EVERYONE_IGNORE_PLAYER(Ped ped, bool toggle)
        {
            invoke<void>(0x76DA47ADCB9CF589ull, ped, toggle);
        }
        inline void SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(Player playerIndex, float mult)
        {
            invoke<void>(0x14308F2177663DBBull, playerIndex, mult);
        }
        inline void SET_WANTED_LEVEL_DIFFICULTY(Ped ped, float difficulty01)
        {
            invoke<void>(0x6A7ECA88BD1256CEull, ped, difficulty01);
        }
        inline void SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(Ped ped)
        {
            invoke<void>(0xD0E214F52A3E6759ull, ped);
        }
        inline void CLEAR_APPEARANCE_AND_WEAPON_HEAT(Ped ped, int slot = 0)
        {
            invoke<void>(0x0E31A388B1913533ull, ped, slot);
        }
        inline int     GET_MAX_WANTED_LEVEL()                         { return invoke<int>(0x1D4867B52FB3052Eull); }
        inline void    SET_MAX_WANTED_POINTS(int maxPoints)           { invoke<void>(0xEA51341D15921F32ull, maxPoints); }
        inline int     GET_WANTED_SCORE(Ped ped)                      { return invoke<int>(0xB7E09B7422A029FEull, ped); }
        inline void    RESET_WANTED_LEVEL_DIFFICULTY(Ped ped)         { invoke<void>(0x7174F351F9D2EB0Eull, ped); }
        inline bool    ARE_WITNESSES_ACTIVE(Ped ped)                  { return invoke<int>(0xD7790B74961E7E88ull, ped) != 0; }
        inline float   GET_TIME_SINCE_LAST_SEEN_BY_LAW(Ped ped, int p1 = 0, int p2 = 0)
        {
            return invoke<float>(0xE206F7AA8E825DD7ull, ped, p1, p2);
        }
        inline bool    IS_PLAYER_BEING_ARRESTED(Ped ped, bool atArresting = false)
        {
            return invoke<int>(0x9C3A7C8B37E7C516ull, ped, atArresting) != 0;
        }
        inline void    RESET_PLAYER_ARREST_STATE(Ped ped)             { invoke<void>(0x3CE0E8AFED6E86CEull, ped); }
        inline void    SET_PLAYER_TIME_SCALE_OVERRIDE(Player playerIndex, float scale)
        {
            invoke<void>(0xB916583434FD0762ull, playerIndex, scale);
        }
        inline float   GET_PLAYER_TIME_SCALE_OVERRIDE(Player playerIndex = 0)
        {
            return invoke<float>(0x3D2CC1941DB023F0ull, playerIndex);
        }
        inline void    RESET_PLAYER_TIME_SCALE_OVERRIDE(Player playerIndex = 0)
        {
            invoke<void>(0x8362737567DEB4D1ull, playerIndex);
        }
        inline void    SET_PLAYER_TARGETING_MODE(int mode, bool p1 = false)
        {
            invoke<void>(0xBFE18CFD29956BE0ull, mode, p1);
        }
        inline Vehicle GET_PLAYERS_LAST_VEHICLE()                     { return invoke<Vehicle>(0xF4F4E615D069188Dull); }
        inline bool    IS_SPECIAL_ABILITY_ACTIVE(Ped ped, int slot = 0)
        {
            return invoke<int>(0x82569A0F4E9DDC34ull, ped, slot) != 0;
        }
        inline bool    IS_SPECIAL_ABILITY_ENABLED(Ped ped, int slot = 0)
        {
            return invoke<int>(0xA062B76B21937A68ull, ped, slot) != 0;
        }
        inline void    SPECIAL_ABILITY_ACTIVATE(Ped ped, int slot = 0)
        {
            invoke<void>(0xD4EA5753445EBFF9ull, ped, slot);
        }
        inline void    SPECIAL_ABILITY_SET_DISABLED(Ped ped, int slot, bool disabled)
        {
            invoke<void>(0x10FE878A519C8447ull, ped, slot, disabled);
        }
        inline bool    IS_PLAYER_FREE_FOCUSING(Player playerIndex = 0)
        {
            return invoke<int>(0xF8F71B7DE5AE4019ull, playerIndex) != 0;
        }
        inline void    SET_RELATIONSHIP_LEVEL(int level)              { invoke<void>(0x3F29BC097139E9E0ull, level); }
        inline void    SET_RELATIONSHIP_FLOOR(int minFloor)           { invoke<void>(0x2A5FB5EBF1CD7145ull, minFloor); }
        inline void    SET_RELATIONSHIP_SCORE(int score, int reason = 0)
        {
            invoke<void>(0xE511D254B392363Dull, score, reason);
        }
        inline void    SET_RELATIONSHIP_CONTRIBUTION(Hash charHash, int value)
        {
            invoke<void>(0x33D253FD995F1CE2ull, static_cast<int>(charHash), value);
        }
        inline void    SET_ALL_NEUTRAL_RANDOM_PEDS_FLEE_THIS_FRAME(Ped ped)
        {
            invoke<void>(0x8192C08DE98AD255ull, ped);
        }
        inline void    REPORT_POLICE_SPOTTED_PLAYER(Ped ped, uint32_t p1 = 0)
        {
            invoke<void>(0x05963394343308C0ull, ped, p1);
        }
        inline void    _SET_AI_PLAYER_DEFENSE_MODIFIER_AGAINST_AI(Player playerIndex, float mult)
        {
            invoke<void>(0x6C50D96D6EBF8E00ull, playerIndex, mult);
        }
        inline void    _SET_PLAYER_LOCAL_ACCURACY_FLOOR_MODIFIER(Player playerIndex, float mult)
        {
            invoke<void>(0x04319582B1596E77ull, playerIndex, mult);
        }
        inline void    _SET_LAW_INCIDENT_RESPONSE_DISABLED(bool disabled)
        {
            invoke<void>(0x17F3890A33BB0E1Cull, disabled);
        }
        inline int     _GET_PLAYER_LAW_INCIDENT_ID(Ped ped, Hash crimeHash = 0, bool includeEnded = false)
        {
            return invoke<int>(0xC6083B9EAAA46238ull, ped, static_cast<int>(crimeHash), includeEnded);
        }
        inline void    DELETE_INCIDENT(int incidentId)
        {
            invoke<void>(0x9551F511A302F0F2ull, incidentId);
        }
        inline void    _CLEAR_WANTED_REGION_COOLDOWN(Ped ped, Hash regionHash = 0)
        {
            invoke<void>(0xA3DD97FFE6B3D281ull, ped, static_cast<int>(regionHash));
        }
        inline void    _CLEAR_WANTED_WITNESS_TRACKERS(Ped ped)
        {
            invoke<void>(0x26C0FED09E467C98ull, ped);
        }
        inline void    _MODIFY_INFINITE_TRAIL_VISION(Ped ped, int slot, bool toggle)
        {
            invoke<void>(0x4FA3C27CD75EC409ull, ped, slot, toggle);
        }
        inline void    SET_AIR_DRAG_MULTIPLIER_FOR_PLAYERS_VEHICLE(Player playerIndex, float mult)
        {
            invoke<void>(0x17B625E9A259AFF0ull, playerIndex, mult);
        }
        inline void    VI_CHARGE_SPECIAL_ABILITY(Ped ped, int slot, float amount, int p3 = 0, int p4 = 0)
        {
            invoke<void>(0x8C63A2329E25363Cull, ped, slot, amount, p3, p4);
        }
        inline float   VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(Ped ped, int slot = 0)
        {
            return invoke<float>(0xCB46515410D66217ull, ped, slot);
        }
        inline void    _SET_SPECIAL_ABILITY_TYPE(Ped ped, int slot, int abilityType)
        {
            invoke<void>(0x5FA523DCFF45CCC2ull, ped, slot, abilityType);
        }
        inline void    _ENABLE_DISPATCH_LAW_2(Ped ped, bool toggle)
        {
            invoke<void>(0xB59B3DEC8EFBB72Bull, ped, toggle);
        }
        inline void    SET_RELATIONSHIP_GROUP_AFFECTS_WANTED_LEVEL(Hash groupHash, bool affects)
        {
            invoke<void>(0x72B764C3DFEE0542ull, static_cast<int>(groupHash), affects);
        }
        inline Ped  VI_GET_SECONDARY_PLAYER_PED()                     { return invoke<Ped>(0xDA47D31E9BE29968ull); }
        inline Hash VI_GET_PLAYER_CHARACTER_HASH(Player playerIndex = 0)
        {
            return static_cast<Hash>(invoke<int>(0x6BB683FC651CCE47ull, playerIndex));
        }
        inline void _SET_PLAYER_DEFENSE_TYPE_MODIFIER(Player playerIndex, int defenseType, float mult)
        {
            invoke<void>(0x1AC032FA6C0B6635ull, playerIndex, defenseType, mult);
        }
        inline void VI_FILL_PLAYER_SPECIAL_ABILITY_PART(Ped ped, int slot, int bar)
        {
            invoke<void>(0xFBAEC2554BC03245ull, ped, slot, bar);
        }
        inline void VI_RESET_PLAYER_SPECIAL_ABILITY(Ped ped, int part = 0)
        {
            invoke<void>(0x5C6F8422C801AE63ull, ped, part);
        }
        inline void SIMULATE_PLAYER_INPUT_GAIT(Player playerIndex, float amount, int durationMs, float heading = 0.0f, bool useHeading = false, bool p5 = false)
        {
            invoke<void>(0xBDD3BCAA05F3F9C3ull, playerIndex, amount, durationMs, heading, useHeading, p5);
        }
        inline void RESET_PLAYER_INPUT_GAIT(Player playerIndex = 0)
        {
            invoke<void>(0x4D8B7D649E5D1135ull, playerIndex);
        }
        inline bool GET_PLAYER_TARGET_ENTITY(Player playerIndex, Entity* outEntity)
        {
            return invoke<int>(0x6637598F5199C222ull, playerIndex, outEntity) != 0;
        }
        inline void DISABLE_PLAYER_FIRING()
        {
            invoke<void>(0x2A060376D68F6D60ull);
        }
    }

    namespace ENTITY
    {
        inline Vec3  GET_ENTITY_COORDS(Entity ent, bool alive = true) { return invoke<Vec3>(0x6C660BB25792A0F9ull, ent, alive); }
        inline Vec3  GET_ENTITY_ROTATION(Entity ent, int order = 2)   { return invoke<Vec3>(0x3CD34B701F635079ull, ent, order); }
        inline Vec3  GET_ENTITY_FORWARD_VECTOR(Entity ent)            { return invoke<Vec3>(0xA44F6468DBED263Full, ent); }
        inline float GET_ENTITY_HEIGHT_ABOVE_GROUND(Entity ent, bool p1 = false)
        {
            return invoke<float>(0x5F709C16F2C4A451ull, ent, p1);
        }
        inline bool  IS_ENTITY_IN_WATER(Entity ent)                   { return invoke<int>(0x53BB98DC221A3EDAull, ent) != 0; }
        inline float GET_ENTITY_SUBMERGED_LEVEL(Entity ent)           { return invoke<float>(0xC02617CEB5883C08ull, ent); }
        inline float GET_ENTITY_HEADING(Entity ent)                   { return invoke<float>(0x91D0AAF83DCF226Aull, ent); }
        inline void  SET_ENTITY_HEADING(Entity ent, float headingRad) { invoke<void>(0xBA3B9AE430D463F9ull, ent, headingRad); }
        inline float GET_ENTITY_SPEED(Entity ent)                     { return invoke<float>(0x5ACC207E04945AEFull, ent); }
        inline Vec3  GET_ENTITY_SPEED_VECTOR(Entity ent, bool relative = false)
        {
            return invoke<Vec3>(0x95BE623A0D24F67Eull, ent, relative);
        }
        inline int   GET_ENTITY_HEALTH(Entity ent)                    { return invoke<int>(0x158C3F087DC97878ull, ent); }
        inline int   GET_ENTITY_MAX_HEALTH(Entity ent)                { return invoke<int>(0x92E8F3C3EA28A89Full, ent, false); }
        inline bool  DOES_ENTITY_EXIST(Entity ent)                    { return invoke<int>(0xD1F0E9882BD42914ull, ent) != 0; }
        inline bool  IS_ENTITY_DEAD(Entity ent)                       { return invoke<int>(0x18AFB44582A4E077ull, ent) != 0; }
        inline bool  IS_ENTITY_A_MISSION_ENTITY(Entity ent)           { return invoke<int>(0xB24B442EEC7E6F09ull, ent) != 0; }
        inline bool  IS_ENTITY_IN_AIR(Entity ent)                     { return invoke<int>(0xB68DFF497791C813ull, ent) != 0; }
        inline bool  IS_ENTITY_UPSIDEDOWN(Entity ent)                 { return invoke<int>(0xBE5526B5EF621C25ull, ent) != 0; }
        inline bool  IS_ENTITY_ON_FIRE(Entity ent)                    { return invoke<int>(0x31DA83C1E4283C8Eull, ent) != 0; }
        inline void  STOP_ENTITY_FIRE(Entity ent, bool p1 = false, bool p2 = false)
        {
            invoke<void>(0x3BF3E1677C6F8AE2ull, ent, p1, p2);
        }
        inline uint64_t GET_ENTITY_MODEL(Entity ent)                  { return invoke<uint64_t>(0x6DEF2C9A2589560Cull, ent); }
        inline bool  IS_ENTITY_A_PED(Entity ent)                      { return invoke<int>(0xD225B15A307E896Eull, ent) != 0; }
        inline bool  IS_ENTITY_A_VEHICLE(Entity ent)                  { return invoke<int>(0xA03313B33C26950Bull, ent) != 0; }
        inline bool  IS_ENTITY_AN_OBJECT(Entity ent)                  { return invoke<int>(0x5C8A0210F5D85AB9ull, ent) != 0; }
        inline bool  IS_ENTITY_ATTACHED(Entity ent)                   { return invoke<int>(0x40A63F48119529C5ull, ent) != 0; }
        inline bool  IS_ENTITY_VISIBLE(Entity ent)                    { return invoke<int>(0x805BFB3500369134ull, ent) != 0; }
        inline void  SET_ENTITY_VISIBLE(Entity ent, bool visible)     { invoke<void>(0x37B27ED0E86B4B03ull, ent, visible); }
        inline void  SET_ENTITY_ALPHA(Entity ent, int alphaLevel, bool skin = false)
        {
            invoke<void>(0xE2618458F20896D4ull, ent, alphaLevel, skin);
        }
        inline void  RESET_ENTITY_ALPHA(Entity ent)                   { invoke<void>(0xB88626548BB4610Bull, ent); }
        inline void  SET_ENTITY_COMPLETELY_DISABLE_COLLISION(Entity ent, bool toggle, bool keepPhysics = false)
        {
            invoke<void>(0xB7EC78A51FA7F137ull, ent, toggle, keepPhysics);
        }
        inline void  SET_ENTITY_CAN_BE_DAMAGED(Entity ent, bool toggle) { invoke<void>(0x46F179E0F2F92ADDull, ent, toggle); }
        inline bool  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(Entity ent, Entity damager, bool p2 = true, bool p3 = true)
        {
            return invoke<int>(0xEEBC537984918413ull, ent, damager, p2, p3) != 0;
        }
        inline void  CLEAR_ENTITY_LAST_DAMAGE_ENTITY(Entity ent)      { invoke<void>(0xB23102F044E65382ull, ent); }
        inline int   GET_ENTITY_BONE_INDEX_BY_NAME(Entity ent, Hash boneHash)
        {
            return invoke<int>(0x3893EDB145357016ull, ent, boneHash);
        }
        inline void  ATTACH_ENTITY_TO_ENTITY(Entity ent, Entity parent, int boneIdx, Vec3 offset, Vec3 rotRad,
                                             bool softPin = false, bool collision = false, bool isPed = false,
                                             bool fixedRot = true, int rotOrder = 2)
        {
            invoke<void>(0x54F86920946442C7ull, ent, parent, boneIdx, offset, rotRad, softPin, collision, isPed, fixedRot, rotOrder);
        }
        inline void  DETACH_ENTITY(Entity ent, bool dynamic = true, bool collision = true)
        {
            invoke<void>(0x4071352C9B321629ull, ent, dynamic, collision);
        }
        inline Vec3  GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(Entity ent, Vec3 offset)
        {
            return invoke<Vec3>(0x4F1ED7B7E7660CD7ull, ent, offset);
        }
        inline void  SET_ENTITY_COORDS(Entity ent, Vec3 pos, bool keepTasks = false, bool clearArea = false, bool setHeading = false, bool skipVehGround = false, float vehGroundZ = 0.0f)
        {
            invoke<void>(0xF9F5FD94F97BC258ull, ent, pos, keepTasks, clearArea, setHeading, skipVehGround, vehGroundZ);
        }
        inline void  SET_ENTITY_COORDS_NO_OFFSET(Entity ent, Vec3 pos, bool keepTasks = true, bool clearArea = false, bool setHeading = false, float p5 = 0.0f)
        {
            invoke<void>(0x53E25C7ADC65CCAEull, ent, pos, keepTasks, clearArea, setHeading, p5);
        }
        inline void  SET_ENTITY_HEALTH(Entity ent, int health)        { invoke<void>(0x742054EA53D89812ull, ent, health, Guid{}, false, false); }
        inline void  SET_ENTITY_INVINCIBLE(Entity ent, bool toggle)   { invoke<void>(0x3BD903475A3C78C9ull, ent, toggle); }
        inline void  FREEZE_ENTITY_POSITION(Entity ent, bool toggle)  { invoke<void>(0x294E68AB82610485ull, ent, toggle); }
        inline void  SET_ENTITY_HAS_GRAVITY(Entity ent, bool toggle)  { invoke<void>(0x5EF7C058F31248D7ull, ent, toggle); }
        inline void  SET_ENTITY_VELOCITY(Entity ent, Vec3 vel)        { invoke<void>(0x91692E90E3664484ull, ent, vel); }
        inline void  SET_ENTITY_ANGULAR_VELOCITY(Entity ent, Vec3 w)  { invoke<void>(0x6C024422F1CAC1EAull, ent, w); }
        inline void  SET_ENTITY_ROTATION(Entity ent, Vec3 rotRad, int order = 2, bool p3 = true)
        {
            invoke<void>(0x0121BBE16337CEB2ull, ent, rotRad, order, p3);
        }
        inline void  APPLY_FORCE_TO_ENTITY(Entity ent, int forceType, Vec3 force, Vec3 offset, int boneIdx = 0,
                                           bool isDirRel = false, bool ignoreUpVec = true, bool isForceRel = true,
                                           bool p8 = false, bool p9 = false)
        {
            invoke<void>(0xCCC0F63B0EA170A2ull, ent, forceType, force, offset, boneIdx, isDirRel, ignoreUpVec, isForceRel, p8, p9);
        }
        inline void  SET_ENTITY_PROOFS(Entity ent, int proofMask, bool special = false)
        {
            invoke<void>(0x9076F4470511F663ull, ent, proofMask, special);
        }
        inline void  SET_ENTITY_ONLY_DAMAGED_BY_PLAYER(Entity ent, bool toggle)
        {
            invoke<void>(0xCF6A2BCFB8CA6797ull, ent, toggle);
        }
        inline void  SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(Entity ent, bool canDamage, Hash groupHash)
        {
            invoke<void>(0x79B61FEAF10E504Eull, ent, canDamage, static_cast<int>(groupHash));
        }
        inline void  SET_ENTITY_ONLY_DAMAGED_BY_RELATIONSHIP_GROUP(Entity ent, bool onlyGroup, Hash groupHash)
        {
            invoke<void>(0x0F522EFB93E0955Dull, ent, onlyGroup, static_cast<int>(groupHash));
        }
        inline void  START_ENTITY_FIRE(Entity ent, float p1 = 0.0f, int p2 = 0, int p3 = 0)
        {
            invoke<void>(0x5BB297DD3B238BE7ull, ent, p1, p2, p3);
        }
        inline void  SET_ENTITY_DISABLE_FIRE(Entity ent, bool disable) { invoke<void>(0x9D8C4DD8A91F8CA2ull, ent, disable); }
        inline void  SET_ENTITY_COLLISION(Entity ent, bool toggle, bool keepPhysics = false, bool p3 = false)
        {
            invoke<void>(0xF6BAC47309907DF6ull, ent, toggle, keepPhysics, p3);
        }
        inline bool  IS_ENTITY_FULLY_LOOTED(Entity ent)               { return invoke<int>(0xFD17A8A9721BE166ull, ent) != 0; }
        inline bool  IS_ENTITY_ATTACHED_TO_ANY_PED(Entity ent)        { return invoke<int>(0x12D3576537BEEAC2ull, ent) != 0; }
        inline Entity GET_ENTITY_ATTACHED_TO(Entity ent)              { return invoke<Entity>(0x75A99B7EA928EC77ull, ent); }
        inline bool  PLACE_OBJECT_ON_GROUND_PROPERLY(Object obj, bool p1 = false, bool p2 = false)
        {
            return invoke<int>(0x11DF055CA757AF15ull, obj, p1, p2) != 0;
        }
        inline int   GET_ENTITY_TYPE(Entity ent)                      { return invoke<int>(0x5B994B1F68096953ull, ent); }
        inline void  SET_ENTITY_TRAFFICLIGHT_OVERRIDE(Entity ent, int state)
        {
            invoke<void>(0xB47B9FED1E77D95Eull, ent, state);
        }
        inline void  _SET_ENTITY_LIGHTS_DISABLED(Entity ent, bool disable)
        {
            invoke<void>(0xE2F865451423ED79ull, ent, disable);
        }
        inline void  _SET_LIGHTS_COLOR_FOR_ENTITY(Entity ent, int r, int g, int b)
        {
            invoke<void>(0x9DD690B6913D5986ull, ent, r, g, b);
        }
        inline void  _SET_LIGHTS_INTENSITY_FOR_ENTITY(Entity ent, float intensity)
        {
            invoke<void>(0x53A80D1BF83F0785ull, ent, intensity);
        }
        inline void  _SET_ENTITY_FULLY_LOOTED(Entity ent, bool fullyLooted)
        {
            invoke<void>(0x700167729430A0C2ull, ent, fullyLooted);
        }
        inline void  SET_ENTITY_NOWEAPONDECALS(Entity ent, bool toggle)
        {
            invoke<void>(0x7C4165E239B1A688ull, ent, toggle);
        }
        inline void  BREAK_ALL_OBJECT_FRAGMENT_BONES(Object obj)
        {
            invoke<void>(0xBE5AA4907B9D41DCull, obj);
        }
        inline void  FIX_OBJECT_FRAGMENT(Object obj)
        {
            invoke<void>(0xB83742EA063E97ECull, obj);
        }
        inline void  SET_DISABLE_BREAKING(Object obj, bool disable)
        {
            invoke<void>(0x9DF182A4A313E57Bull, obj, disable);
        }
        inline void  SET_ENTITY_NO_COLLISION_ENTITY(Entity ent1, Entity ent2, bool thisFrameOnly = true)
        {
            invoke<void>(0x7DDC3C721FC840F9ull, ent1, ent2, thisFrameOnly);
        }
        inline void  SET_ENTITY_MAX_SPEED(Entity ent, float speedMps)
        {
            invoke<void>(0x92685101D5F8B3BFull, ent, speedMps);
        }
        inline void  SET_ENTITY_DYNAMIC(Entity ent, bool dynamic)
        {
            invoke<void>(0x09931CBB0403BB8Cull, ent, dynamic);
        }
        inline void  SET_ENTITY_LOD_DIST(Entity ent, int lodDist)
        {
            invoke<void>(0x58378840A04BF80Full, ent, lodDist);
        }
        inline void  SET_CAN_CLIMB_ON_ENTITY(Entity ent, bool canClimb)
        {
            invoke<void>(0xF706C3B3DB512D59ull, ent, canClimb);
        }
        inline void  _SET_ENTITY_LOCKON_POINT_OFFSET(Entity ent, Vec3 offset)
        {
            invoke<void>(0x46014ACA5080CF66ull, ent, offset);
        }
        inline void  SET_ENTITY_CAN_BE_TARGETED_WITHOUT_LOS(Entity ent, bool toggle)
        {
            invoke<void>(0xD7B2F04892F60CD1ull, ent, toggle);
        }
        inline void  APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(Entity ent, int forceType, Vec3 force,
                                                          int unusedPad = 0, bool isDirRel = false,
                                                          bool scaleByMass = true, bool applyToChildren = false)
        {
            invoke<void>(0xACCB24C8CE258313ull, ent, forceType, force, unusedPad, isDirRel, scaleByMass, applyToChildren);
        }
        inline void  SET_OBJECT_PHYSICS_PARAMS(Object obj, float weight, float gravityFactor,
                                               Vec3 linearDamping = { -1.0f, -1.0f, -1.0f },
                                               Vec3 angularDamping = { -1.0f, -1.0f, -1.0f },
                                               float margin = -1.0f, float maxAngSpeed = -1.0f,
                                               float buoyancyFactor = -1.0f)
        {
            invoke<void>(0x218206F00920916Full, obj, weight, gravityFactor, linearDamping, angularDamping, margin, maxAngSpeed, buoyancyFactor);
        }
        inline void SET_OBJECT_TINT_INDEX(Entity obj, int tintIdx)
        {
            invoke<void>(0xACDB2FCC68E25FFAull, obj, tintIdx);
        }
        inline bool _IS_ENTITY_BEING_DAMAGED_BY_FIRE(Entity ent)
        {
            return invoke<int>(0x2308366D5BBABA6Dull, ent) != 0;
        }
        inline Vec3 GET_WORLD_POSITION_OF_ENTITY_BONE(Entity ent, int boneIdx)
        {
            return invoke<Vec3>(0xCB97E35A7D305AF1ull, ent, boneIdx);
        }
        inline void SET_DISABLE_FRAG_DAMAGE(Entity ent, bool disable)
        {
            invoke<void>(0xDE3E9304FE45C512ull, ent, disable);
        }
        inline void _SET_OBJECT_BREAK_SCALE(Entity obj, float scale)
        {
            invoke<void>(0xE809A77600466002ull, obj, scale);
        }
        inline void _SET_OBJECT_BURN_LEVEL(Entity obj, float level, bool p2 = false)
        {
            invoke<void>(0x2324453AD86839CCull, obj, level, p2);
        }
        inline void _DAMAGE_OBJECT_FRAGMENT_BY_INDEX(Entity obj, int fragIdx)
        {
            invoke<void>(0x406466F555530CC3ull, obj, fragIdx);
        }
        inline Vec3 GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(Entity ent, Vec3 worldPos)
        {
            return invoke<Vec3>(0xD3651963B68394E5ull, ent, worldPos);
        }
        inline Vec3 GET_ENTITY_VELOCITY(Entity ent, int p1 = 0)
        {
            return invoke<Vec3>(0x27306B56B7FA2D4Eull, ent, p1);
        }
        inline bool HAS_ENTITY_COLLIDED_WITH_ANYTHING(Entity ent)
        {
            return invoke<int>(0x38B06F0020E78AE1ull, ent) != 0;
        }
        inline float _GET_COLLISION_INTENSITY(Entity ent)
        {
            return invoke<float>(0x9DDC7D7B92A7E980ull, ent);
        }
        inline void BREAK_ENTITY_GLASS(Entity ent, Vec3 pos, float radius, Vec3 impulse, int crackType = 0, bool instant = true)
        {
            invoke<void>(0x091CF70CD19B72E9ull, ent, pos, radius, impulse, 0, crackType, instant);
        }
        inline void _ADD_ENTITY_TRACKING_TRAILS(Entity ent)
        {
            invoke<void>(0xAFC7210CE526DD54ull, ent);
        }
        inline void SET_ENTITY_IS_TARGET_PRIORITY(Entity ent, bool toggle)
        {
            invoke<void>(0xBB34DE76F5A2E8F3ull, ent, toggle);
        }
    }

    namespace PED
    {
        inline bool    IS_PED_IN_ANY_VEHICLE(Ped ped)                 { return invoke<int>(0xE2DA35F466854298ull, ped, false, false, false) != 0; }
        inline Vehicle GET_VEHICLE_PED_IS_USING(Ped ped)              { return invoke<Vehicle>(0xE5D157829F6B52FEull, ped, false); }
        inline bool    IS_PED_MALE(Ped ped)                           { return invoke<int>(0x8B7745B99260A055ull, ped) != 0; }
        inline bool    IS_PED_HUMAN(Ped ped)                          { return invoke<int>(0x566D8862467FF9E2ull, ped) != 0; }
        inline bool    IS_PED_RAGDOLL(Ped ped)                        { return invoke<int>(0xA7E3A4AAB81B1688ull, ped) != 0; }
        inline bool    IS_PED_SHOOTING(Ped ped)                       { return invoke<int>(0x32F80E5ECB9E97D7ull, ped) != 0; }
        inline bool    IS_PED_SWIMMING(Ped ped)                       { return invoke<int>(0xED6A4B3D621CD89Cull, ped) != 0; }
        inline bool    IS_PED_SWIMMING_UNDER_WATER(Ped ped)           { return invoke<int>(0xAC66D0CB3FDB7965ull, ped) != 0; }
        inline void    SET_PED_INTO_VEHICLE(Ped ped, Vehicle veh, int seat = -1)
        {
            invoke<void>(0x61E3F9C208A4F29Dull, ped, veh, seat);
        }
        inline void    SET_PED_STAMINA_FULL_FRACTION(Ped ped, float frac) { invoke<void>(0x76405DE098A97F2Full, ped, frac); }
        inline void    SET_STAMINA_DEPLETION_MULTIPLIER(Ped ped, float mult) { invoke<void>(0x7A276DB410A5C2DDull, ped, mult); }
        inline void    SET_PED_SWEAT(Ped ped, float sweat)            { invoke<void>(0xA69C82E0D84FBFA0ull, ped, sweat); }
        inline void    SET_PED_DRUNKNESS(Ped ped, int enabled, float amount) { invoke<void>(0xA4FB052CBF9330AAull, ped, enabled, amount); }
        inline void    FAKE_SET_PED_LOCO_INJURED(Ped ped, bool enabled, float severity = 1.0f)
        {
            invoke<void>(0xA7167B7E74C34F7Eull, ped, enabled, severity);
        }
        inline void    SET_PED_USING_ACTION_MODE(Ped ped, bool enabled, int durationMs = -1)
        {
            invoke<void>(0x1F04AC9828A5330Aull, ped, enabled, durationMs);
        }
        inline float   GET_PED_ARMOUR(Ped ped)                        { return invoke<float>(0x6FC6758E4241EB7Cull, ped); }
        inline void    SET_CORPSE_RAGDOLL_FRICTION(Ped ped, float friction) { invoke<void>(0x8794E410D8CADCC5ull, ped, friction); }
        inline void    TASK_SKY_DIVE(Ped ped)                         { invoke<void>(0x1AC94F5F9FE8C930ull, ped); }
        inline void    TASK_PARACHUTE(Ped ped)                        { invoke<void>(0x68117E542D0E3AC3ull, ped); }
        inline void    FORCE_PED_TO_OPEN_PARACHUTE(Ped ped)           { invoke<void>(0xF4B8DDDEE91BD17Full, ped); }
        inline bool    IS_PED_FALLING(Ped ped)                        { return invoke<int>(0x0E3B205C046D5EFDull, ped) != 0; }
        inline bool    IS_PED_IN_PARACHUTE_FREE_FALL(Ped ped)         { return invoke<int>(0xF0E3EDFF82317425ull, ped) != 0; }
        inline bool    IS_PED_IN_MELEE_COMBAT(Ped ped)                { return invoke<int>(0xE152AEA6B1DF64D3ull, ped) != 0; }
        inline void    APPLY_DAMAGE_TO_PED(Ped ped, int damage, int boneIdx = -1, Entity attacker = Guid{}, int p4 = 0, int weaponHash = -1)
        {
            invoke<void>(0x29C0E72B968EA831ull, ped, damage, boneIdx, attacker, p4, weaponHash);
        }
        inline void    RESURRECT_PED(Ped ped)                         { invoke<void>(0x74639FCA8E43717Cull, ped); }
        inline void    REVIVE_INJURED_PED(Ped ped)                    { invoke<void>(0x773266317275327Cull, ped); }
        inline void    SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(float mult) { invoke<void>(0x22BE8DAB99B9F212ull, mult); }
        inline void    RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER()        { invoke<void>(0x2E29C3C0B91A9583ull); }
        inline Hash    GET_PED_RELATIONSHIP_GROUP_HASH(Ped ped)       { return static_cast<Hash>(invoke<int>(0x9D26A0FB82422FB7ull, ped)); }
        inline void    SET_PED_COMBAT_ABILITY(Ped ped, int ability)   { invoke<void>(0xC94D0257389DD3F2ull, ped, ability); }
        inline void    SET_PED_COMBAT_MOVEMENT(Ped ped, int move)     { invoke<void>(0x65042FA8B2635EFFull, ped, move); }
        inline void    SET_PED_COMBAT_RANGE(Ped ped, int range)       { invoke<void>(0x4DC1B684C39F98B8ull, ped, range); }
        inline void    SET_PED_ACCURACY(Ped ped, int accuracy)        { invoke<void>(0xE2B62149851047A3ull, ped, accuracy); }
        inline void    SET_GROUP_FORMATION(Guid group, int formation) { invoke<void>(0x508173E131D0A03Cull, group, formation); }
        inline void    SET_GROUP_SEPARATION_RANGE(Guid group, float meters) { invoke<void>(0x73011B1BBEFD387Aull, group, meters); }
        inline void    SET_PED_CAN_TELEPORT_TO_GROUP_LEADER(Ped ped, Guid group, bool toggle)
        {
            invoke<void>(0x4C0DB9B8D1D0BDBFull, ped, group, toggle);
        }
        inline void    TASK_VEHICLE_DRIVE_WANDER(Ped ped, Vehicle veh, float speedMps, int driveStyle = 786603, int p4 = 0)
        {
            invoke<void>(0x62CC82FFB7FEBD6Aull, ped, veh, speedMps, driveStyle, p4);
        }
        inline void    SET_PED_CAN_RAGDOLL(Ped ped, bool toggle)      { invoke<void>(0xA95AB1D54ED7C88Full, ped, toggle); }
        inline void    SET_PED_RAGDOLL_BLOCKING_FLAGS(Ped ped, uint32_t mask)
        {
            invoke<void>(0x988D727BD996A138ull, ped, static_cast<int>(mask));
        }
        inline void    CLEAR_PED_RAGDOLL_BLOCKING_FLAGS(Ped ped, uint32_t mask)
        {
            invoke<void>(0x302FF5B42792EFE0ull, ped, static_cast<int>(mask));
        }
        inline void    SET_PED_DAMAGE_TYPE_MULTIPLIER(Ped ped, int damageType, float mult)
        {
            invoke<void>(0x3E81CFC1C0233E07ull, ped, damageType, mult);
        }
        inline bool    IS_PED_PERFORMING_MELEE_ACTION(Ped ped, int flags = -1, Hash action = 0)
        {
            return invoke<int>(0x0667F0282335E6E2ull, ped, flags, action) != 0;
        }
        inline Ped     GET_MELEE_TARGET_FOR_PED(Ped ped)              { return invoke<Ped>(0xED6802C6E75C1611ull, ped); }
        inline void    SET_PED_RELATIONSHIP_GROUP_HASH(Ped ped, Hash groupHash)
        {
            invoke<void>(0x7D62226D37F58B53ull, ped, groupHash);
        }
        inline Guid    GET_PED_GROUP_INDEX(Ped ped)                   { return invoke<Guid>(0x4B18598A0E9D1ECCull, ped); }
        inline void    SET_PED_AS_GROUP_MEMBER(Ped ped, Guid group)   { invoke<void>(0x9A24CE4A60CB7F01ull, ped, group); }
        inline void    REMOVE_PED_FROM_GROUP(Ped ped)                 { invoke<void>(0x04EB943D128BFF80ull, ped); }
        inline void    SET_PED_COMBAT_ATTRIBUTES(Ped ped, int attr, bool on)
        {
            invoke<void>(0xF86A1FE660886B8Cull, ped, attr, on);
        }
        inline void    TASK_COMBAT_PED(Ped ped, Ped target, int combatFlags = 0, int threatFlags = 16, int dur = 0, int p5 = 0)
        {
            invoke<void>(0xF8453B7B0E991B7Bull, ped, target, combatFlags, threatFlags, dur, p5);
        }
        inline void    TASK_VEHICLE_DRIVE_TO_COORD(Ped ped, Vehicle veh, Vec3 dest, float speedMps, int mode = 0,
                                                   Hash model = 0, int driveStyle = 786603, float stopRange = 8.0f,
                                                   float straightLineDist = -1.0f)
        {
            invoke<void>(0x9A6288581D5D55D0ull, ped, veh, dest, speedMps, mode, model, driveStyle, stopRange, straightLineDist);
        }
        inline bool    SET_PED_TO_RAGDOLL(Ped ped, int minMs, int maxMs, uint32_t nmTypeHash = 0x4349E22Bu)
        {
            alignas(16) uint8_t req[128] = {};
            std::memcpy(req + 0, &nmTypeHash, 4);
            std::memcpy(req + 4, &minMs, 4);
            std::memcpy(req + 8, &maxMs, 4);
            return invoke<int>(0x54B629567F80CD9Aull, ped, req) != 0;
        }
        inline void    CLEAR_PED_TASKS(Ped ped, bool p1 = false)      { invoke<void>(0xE9500D321E10C3EDull, ped, p1); }
        inline void    CLEAR_PED_TASKS_IMMEDIATELY(Ped ped)           { invoke<void>(0x8A0947B3918CD635ull, ped); }
        inline void    CLEAR_PED_BLOOD_DAMAGE(Ped ped)                { invoke<void>(0x5A5BA7E8701DD98Aull, ped); }
        inline void    CLEAR_PED_ENV_DIRT(Ped ped)                    { invoke<void>(0x597BAD5A9A7A26AAull, ped); }
        inline void    CLEAR_PED_WETNESS(Ped ped)                     { invoke<void>(0x255BC181638DF889ull, ped); }
        inline void    SET_PED_WETNESS_HEIGHT(Ped ped, float height)  { invoke<void>(0x2DA8E55FBB349BB8ull, ped, height); }
        inline void    DISABLE_PED_PAIN_AUDIO(Ped ped, bool disable)  { invoke<void>(0x6BF04F17565BE3E1ull, ped, disable); }
        inline void    PLAY_PAIN(Ped ped, int type, float damage = 1.0f, bool p3 = false)
        {
            invoke<void>(0xFC75A31343651E99ull, ped, type, damage, p3);
        }
        inline void    TASK_START_SCENARIO_IN_PLACE(Ped ped, Hash scenarioHash, int durationMs = -1, bool playEnter = true,
                                                    int p4 = 0, float heading = -1.0f, bool p6 = false)
        {
            invoke<void>(0xEDD6EAB0ADB4ABC9ull, ped, scenarioHash, durationMs, playEnter, p4, heading, p6);
        }
        inline void    TASK_PLAY_ANIM(Ped ped, Hash dictHash, Hash clipHash, float blendInSec = 0.25f, float blendOutSec = 0.25f,
                                      int durationMs = -1, uint64_t animFlags = 0, float startPhase = 0.0f, float rate = 1.0f)
        {
            alignas(16) uint8_t params[144] = {};
            const float weight = 1.0f;
            const float unk50  = -1.0f;
            std::memcpy(params + 0x08, &dictHash,    4);
            std::memcpy(params + 0x0C, &clipHash,    4);
            std::memcpy(params + 0x10, &startPhase,  4);
            std::memcpy(params + 0x14, &rate,        4);
            std::memcpy(params + 0x18, &weight,      4);
            std::memcpy(params + 0x20, &blendInSec,  4);
            std::memcpy(params + 0x24, &blendOutSec, 4);
            std::memcpy(params + 0x28, &durationMs,  4);
            std::memcpy(params + 0x38, &animFlags,   8);
            std::memcpy(params + 0x50, &unk50,       4);
            invoke<void>(0xB818030E885E113Aull, ped, params);
        }
        inline void    STOP_ANIM_TASK(Ped ped, Hash dictHash, Hash clipHash, float blendOutSec = 0.25f)
        {
            invoke<void>(0x2BF15FF56800C95Eull, ped, dictHash, clipHash, blendOutSec);
        }
        inline void    PLAY_FACIAL_ANIM(Ped ped, Hash clipHash, Hash dictHash)
        {
            invoke<void>(0x5363FF121E19A357ull, ped, clipHash, dictHash);
        }
        inline void    CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(Ped ped)
        {
            invoke<void>(0xE114E7D08D9DA933ull, ped);
        }
        inline void    SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(Ped ped, int state)
        {
            invoke<void>(0xE4B883B7859ACA96ull, ped, state);
        }
        inline void    SET_PED_CONFIG_FLAG(Ped ped, int flagId, bool value)
        {
            invoke<void>(0x40BE3B9CE6EC01B3ull, ped, flagId, value);
        }
        inline bool    GET_PED_CONFIG_FLAG(Ped ped, int flagId, bool p2 = false)
        {
            return invoke<int>(0x376D4AEC811ACEE7ull, ped, flagId, p2) != 0;
        }
        inline bool    IS_PED_A_PLAYER(Ped ped)                       { return invoke<int>(0x73934974EDACB3CBull, ped) != 0; }
        inline float   GET_PED_STAMINA(Ped ped)                       { return invoke<float>(0x76C5574A88A5E358ull, ped); }
        inline float   GET_PED_MAX_STAMINA(Ped ped)                   { return invoke<float>(0x49EC11AA34BD501Dull, ped); }
        inline bool    CHANGE_PED_STAMINA(Ped ped, float delta)       { return invoke<int>(0x3F1794613C2B48ABull, ped, delta) != 0; }
        inline void    RESET_PED_STAMINA(Ped ped)                     { invoke<void>(0x38FC39F2C9AEC500ull, ped); }
        inline void    SET_STAMINA_RECHARGE_MULTIPLIER(Ped ped, float mult)
        {
            invoke<void>(0xC5754B5BCBA36066ull, ped, mult);
        }
        inline int     GET_ATTRIBUTE_RANK(Ped ped, int attrSlot)      { return invoke<int>(0xD6FBF21F5B371DC1ull, ped, attrSlot); }
        inline void    SET_ATTRIBUTE_BASE_RANK(Ped ped, int attrSlot, int level)
        {
            invoke<void>(0xA2B82B1AA25ED1FDull, ped, attrSlot, level);
        }
        inline Hash    GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(Ped ped)
        {
            return static_cast<Hash>(invoke<int>(0xE84E1C71BD022F0Full, ped));
        }
        inline int     GET_RELATIONSHIP_BETWEEN_PEDS(Ped ped1, Ped ped2)
        {
            return invoke<int>(0xF1508EDE145A52C5ull, ped1, ped2);
        }
        inline bool    IS_PED_FRIENDLY_WITH(Ped a, Ped b, bool respectFriendly = true, bool includeSameGroup = true)
        {
            return invoke<int>(0x3FC6097E26843D85ull, a, b, respectFriendly, includeSameGroup) != 0;
        }
        inline bool    IS_PED_GROUP_MEMBER(Ped ped, Guid group, bool includeLeader = false)
        {
            return invoke<int>(0xCB98EE6E644FE1C7ull, ped, group, includeLeader) != 0;
        }
        inline bool    DOES_GROUP_EXIST(Guid group)                   { return invoke<int>(0x060BF4418394F3DDull, group) != 0; }
        inline void    GET_GROUP_SIZE(Guid group, int* outHasLeader, int* outCount)
        {
            invoke<void>(0xA35F65BA7219601Cull, group, outHasLeader, outCount);
        }
        inline void    SET_GROUP_FORMATION_SPACING(Guid group, float f1, float f2, float f3)
        {
            invoke<void>(0xB3D736E9E262BAFFull, group, f1, f2, f3);
        }
        inline void    REGISTER_TARGET(Ped ped, Entity target, bool p2 = true)
        {
            invoke<void>(0x05CB045DD0DA2651ull, ped, target, p2);
        }
        inline void    REMOVE_TARGET(Ped ped, Entity target)          { invoke<void>(0xC2735C01B8F8163Dull, ped, target); }
        inline void    REGISTER_HATED_TARGETS_AROUND_PED(Ped ped, float radius, bool p2 = false)
        {
            invoke<void>(0x407CAB016DDD0CFFull, ped, radius, p2);
        }
        inline void    SET_PED_SPHERE_DEFENSIVE_AREA(Ped ped, Vec3 pos, float radius, int p3 = 0, int p4 = 0, int p5 = 0)
        {
            invoke<void>(0x8C68B7FB62CEAE5Cull, ped, pos, radius, p3, p4, p5);
        }
        inline void    REMOVE_PED_DEFENSIVE_AREA(Ped ped, int p1 = 0) { invoke<void>(0xEF8BAF568B2B1FD7ull, ped, p1); }
        inline void    TASK_GUARD_CURRENT_POSITION(Ped ped, float maxPatrolProx, float patrolAreaRadius, bool setDefensiveArea = true)
        {
            invoke<void>(0x8D1C034BB5A75B85ull, ped, maxPatrolProx, patrolAreaRadius, setDefensiveArea);
        }
        inline void    SET_PED_SHOOT_RATE(Ped ped, int rate)          { invoke<void>(0x66F8AD239EB25FDDull, ped, rate); }
        inline void    SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER(Ped ped, float mult)
        {
            invoke<void>(0xE899752C3DD99559ull, ped, mult);
        }
        inline void    SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(Ped ped, float mult)
        {
            invoke<void>(0xEE484EF528851B79ull, ped, mult);
        }
        inline void    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS_FOR_AMBIENT_PEDS_THIS_FRAME(bool toggle)
        {
            invoke<void>(0xBB7A09AC66EE0B5Dull, toggle);
        }
        inline void    SET_ENABLE_HANDCUFFS(Ped ped, bool toggle, int p2 = 0)
        {
            invoke<void>(0x2A9ABD0520E5074Aull, ped, toggle, p2);
        }
        inline void    SET_PED_WETNESS_AMOUNT(Ped ped, float amount01) { invoke<void>(0x8F175D3406300A44ull, ped, amount01); }
        inline void    SET_PED_MAX_HEALTH(Ped ped, int maxHealth)      { invoke<void>(0xB0CBE62C0A09C873ull, ped, maxHealth); }
        inline void    SET_PED_MOVE_RATE_OVERRIDE(Ped ped, float rate) { invoke<void>(0x5AF5C62EF7A407F0ull, ped, rate); }
        inline void    RESET_PED_MOVE_RATE_OVERRIDE(Ped ped)           { invoke<void>(0xA61F8F084BE6748Aull, ped); }
        inline bool    SET_PED_HEIGHT_CM(Ped ped, int heightCm)        { return invoke<int>(0x895DCFB4698674C9ull, ped, heightCm) != 0; }
        inline void    SET_PED_EMISSIVE_SCALE(Ped ped, float scale)    { invoke<void>(0x904A2993EA9F3327ull, ped, scale); }
        inline void    SET_PED_DAMAGE_CLEANLINESS(Ped ped, int level0to3)
        {
            invoke<void>(0xFE57F85A8AD78DFEull, ped, level0to3);
        }
        inline void    CLEAR_PED_SWEAT(Ped ped)                        { invoke<void>(0xEBD9415696ACCF5Cull, ped); }
        inline void    SET_PED_MONEY(Ped ped, int amount)              { invoke<void>(0x797B3E4A563769F1ull, ped, amount); }
        inline void    KNOCK_OFF_PED_PROP(Ped ped, bool p1, bool hat, bool glasses, bool helmet)
        {
            invoke<void>(0xC99EA0B790287E95ull, ped, p1, hat, glasses, helmet);
        }
        inline void    _WARP_PED_OUT_OF_VEHICLE(Ped ped)               { invoke<void>(0x44C88ED01F49E127ull, ped); }
        inline int     GET_PED_PARACHUTE_STATE(Ped ped)                { return invoke<int>(0x833686498630267Dull, ped); }
        inline void    EXPLODE_PED_HEAD(Ped ped, Hash weaponHash = 0)
        {
            invoke<void>(0x5C72F0C5D2FA312Cull, ped, static_cast<int>(weaponHash));
        }
        inline void    SET_PED_GRAVITY(Ped ped, bool enabled)          { invoke<void>(0x495269F5600BB849ull, ped, enabled); }
        inline void    SET_ENABLE_BOUND_ANKLES(Ped ped, bool toggle)   { invoke<void>(0xA3A703D13AD1F07Aull, ped, toggle); }
        inline void    TASK_HANDS_UP(Ped ped, int durationMs, Ped facingPed = Guid{}, int timeToFace = -1, int flags = 0)
        {
            invoke<void>(0x865806EF0D154CE6ull, ped, durationMs, facingPed, timeToFace, flags);
        }
        inline void    TASK_EVERYONE_LEAVE_VEHICLE(Vehicle veh, bool p1 = false)
        {
            invoke<void>(0x4B46DD8D806C96E5ull, veh, p1);
        }
        inline void    SET_RELATIONSHIP_BETWEEN_GROUPS(int rel, Hash g1, Hash g2)
        {
            invoke<void>(0xC8A5C85240DA1476ull, rel, static_cast<int>(g1), static_cast<int>(g2));
        }
        inline void    SET_DRIVER_AGGRESSIVENESS(Ped driver, float agg01)
        {
            invoke<void>(0x35EFB1C358CE09F7ull, driver, agg01);
        }
        inline void    SET_DRIVE_TASK_CRUISE_SPEED(Ped driver, float speedMps)
        {
            invoke<void>(0x82CE26F7A3647B42ull, driver, speedMps);
        }
        inline void    SET_DRIVE_TASK_DRIVING_STYLE(Ped driver, int styleFlags)
        {
            invoke<void>(0x827750982531E41Cull, driver, styleFlags);
        }
        inline bool    IS_PED_IN_COMBAT(Ped ped, Ped target = Guid{})
        {
            return invoke<int>(0x9959D871B7A60E03ull, ped, target) != 0;
        }
        inline void    SET_PED_MAX_MOVE_BLEND_RATIO(Ped ped, float ratio)
        {
            invoke<void>(0xBD882D146BFE0D2Dull, ped, ratio);
        }
        inline void    SET_PED_MIN_MOVE_BLEND_RATIO(Ped ped, float ratio)
        {
            invoke<void>(0x966C42A658E1B4E8ull, ped, ratio);
        }
        inline void    RESET_PED_MAX_MOVE_BLEND_RATIO(Ped ped)
        {
            invoke<void>(0x213B0A1D34B279B2ull, ped);
        }
        inline void    RESET_PED_MIN_MOVE_BLEND_RATIO(Ped ped)
        {
            invoke<void>(0xE15FC0E50D632A34ull, ped);
        }
        inline void    SET_PED_MAX_TIME_UNDERWATER(Ped ped, float seconds)
        {
            invoke<void>(0xD7261ADD945BD73Aull, ped, seconds);
        }
        inline void    TASK_RAPPEL_FROM_HELI(Ped ped, float minHeight = 10.0f)
        {
            invoke<void>(0xED06E9B6F696C4FCull, ped, minHeight);
        }
        inline void    SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(Ped ped, bool toggle)
        {
            invoke<void>(0x16F545DA2066C11Aull, ped, toggle);
        }
        inline void    KNOCK_PED_OFF_VEHICLE(Ped ped)
        {
            invoke<void>(0x83D657BEBA443458ull, ped);
        }
        inline void    TASK_KNOCKED_OUT(Ped ped, int durationMs = -1, bool permanently = false)
        {
            invoke<void>(0xF5B6A5D706FBD80Full, ped, durationMs, permanently);
        }
        inline void    _SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(Ped ped, float mult)
        {
            invoke<void>(0xDC4745A9D456E737ull, ped, mult);
        }
        inline void    TASK_FLEE_PED(Ped ped, Entity threat, int p2 = 0, uint64_t flags = 0)
        {
            invoke<void>(0x9202831602BAE8A5ull, ped, threat, p2, flags);
        }
        inline void    TASK_COWER(Ped ped, int durationMs = -1, Ped facingPed = Guid{}, int flags = 0)
        {
            invoke<void>(0x716F71EAC14E0161ull, ped, durationMs, facingPed, flags);
        }
        inline void    TASK_COMBAT_ANIMAL_CHARGE_PED(Ped animal, Ped target)
        {
            invoke<void>(0x30660C9711C55BEBull, animal, target);
        }
        inline void    TASK_VEHICLE_CHASE(Ped driver, Entity target, int flags = 0)
        {
            invoke<void>(0xFC9C4CACC3F7571Cull, driver, target, flags);
        }
        inline void    TASK_ARREST_PED(Ped copPed, Ped targetPed)
        {
            invoke<void>(0xE87A8D4E0C465875ull, copPed, targetPed);
        }
        inline void    TASK_JUMP(Ped ped)
        {
            invoke<void>(0xFB1F984EF51BF79Eull, ped);
        }
        inline void    _SET_HEALTH_RECHARGE_MULTIPLIER(Ped ped, float mult)
        {
            invoke<void>(0x57C5EAAF21E4E6F8ull, ped, mult);
        }
        inline void    TASK_FOLLOW_TO_OFFSET_OF_ENTITY(Ped ped, Entity target, Vec3 offset, float speed = 2.0f, int timeoutMs = -1, float stopRange = 1.5f, bool persistFollowing = true, int p13 = 0)
        {
            invoke<void>(0xCA847381CFB51BD1ull, ped, target, offset, speed, timeoutMs, stopRange, 0, 0, persistFollowing ? 1 : 0, 0, p13);
        }
        inline void    TASK_GO_TO_ENTITY(Ped ped, Entity target, int durationMs = -1, float distance = 2.0f, float speed = 2.0f)
        {
            invoke<void>(0x14F2E77D95F8EDBAull, ped, target, durationMs, distance, speed);
        }
        inline void    TASK_ENTER_VEHICLE(Ped ped, Vehicle veh, int timeoutMs = -1, int seat = -2, float speed = 2.0f, int flags = 1)
        {
            invoke<void>(0xB92F63573DF1AF55ull, ped, veh, timeoutMs, seat, speed, flags);
        }
        inline void    TASK_WARP_PED_INTO_VEHICLE(Ped ped, Vehicle veh, int seat = -2)
        {
            invoke<void>(0xEE3A097B6582F6EBull, ped, veh, seat);
        }
        inline void    TASK_LEAVE_VEHICLE(Ped ped, Vehicle veh, int flags = 0)
        {
            invoke<void>(0x5B6F41FD2C24319Eull, ped, veh, flags, Guid{}, 0ull, 0);
        }
        inline void    TASK_COMBAT_HATED_TARGETS(Ped ped, Vec3 centerPos, float radius = 60.0f, int p3 = 0, int p4 = 0, int p5 = 0, int p6 = 0, float p7 = 0.0f)
        {
            invoke<void>(0x5D642A687E7D4A9Eull, ped, centerPos, radius, p3, p4, p5, p6, p7);
        }
        inline void    TASK_STAND_STILL(Ped ped, int durationMs = -1)
        {
            invoke<void>(0x126CE6A66E641EC1ull, ped, durationMs);
        }
        inline void    TASK_VEHICLE_FOLLOW(Ped driver, Vehicle veh, Entity target, float speed = 25.0f, int driveStyle = 786603, int minDist = 8, int p9 = 0)
        {
            invoke<void>(0xF9D91C4903ABA560ull, driver, veh, target, speed, driveStyle, minDist, p9);
        }
        inline float   GET_PED_ARMOUR_IN_SLOT(Ped ped, int slot)
        {
            return invoke<float>(0x8A0D044446E8FB87ull, ped, slot);
        }
        inline float   GET_PED_MAX_ARMOUR_IN_SLOT(Ped ped, int slot)
        {
            return invoke<float>(0x9B2B5774602469A3ull, ped, slot);
        }
        inline void    SET_PED_ARMOUR_IN_SLOT(Ped ped, float amount, int slot)
        {
            invoke<void>(0xC3357AF4A6E5DEC9ull, ped, amount, slot);
        }
        inline void    SET_PED_ARMOUR_IN_SLOT_EX(Ped ped, float amount, int slot, bool triggerBreakDamage)
        {
            invoke<void>(0xD4074D363491668Full, ped, amount, slot, triggerBreakDamage);
        }
        inline void    SET_PED_UPPER_BODY_DAMAGE_ONLY(Ped ped, bool toggle)
        {
            invoke<void>(0xAA6EFD3E734DAAC3ull, ped, toggle);
        }
        inline void    _SET_CURRENT_DEFENSE_AGAINST_PLAYERS_MODIFIER(Ped ped, float mult)
        {
            invoke<void>(0x02B214F5F961220Eull, ped, mult);
        }
        inline void    _SET_TOTAL_PED_DAMAGE_FROM_AI(Ped ped, float mult)
        {
            invoke<void>(0x46EC379F8C4906F8ull, ped, mult);
        }
        inline void    SET_PED_MAX_TIME_IN_WATER(Ped ped, float seconds)
        {
            invoke<void>(0xF99DEEC2BC37AE96ull, ped, seconds);
        }
        inline void    SET_PED_CAPSULE(Ped ped, float radius, bool enableOverride = true)
        {
            invoke<void>(0x137CC21DC9B20A99ull, ped, radius, enableOverride ? 1 : 0);
        }
        inline void    _INVERSE_KINEMATICS_SET_DISABLED_FOR_PED(Ped ped, int mode, bool disabled)
        {
            invoke<void>(0x0449C28DF1540E7Dull, ped, mode, disabled);
        }
        inline void    SET_PED_LEG_IK_MODE(Ped ped, int mode)
        {
            invoke<void>(0x900601423C690A47ull, ped, mode);
        }
        inline void    DISABLE_PED_INJURED_ON_GROUND_BEHAVIOUR(Ped ped)
        {
            invoke<void>(0x31DD415D8CC3782Bull, ped);
        }
        inline void    _ENABLE_PED_INJURED_ON_GROUND_BEHAVIOUR(Ped ped)
        {
            invoke<void>(0x7C2F08A9C0A19B60ull, ped);
        }
        inline void    SET_PED_CAN_BE_TARGETED_WHEN_INJURED(Ped ped, bool toggle)
        {
            invoke<void>(0x067870A89C73FC4Full, ped, toggle ? 1 : 0);
        }
        inline void    SET_ENABLE_PED_ENVEFF_SCALE(Ped ped, bool toggle)
        {
            invoke<void>(0x59A52021D56E49E8ull, ped, toggle);
        }
        inline float   _GET_PED_HEIGHT(Ped ped)
        {
            return invoke<float>(0x8DEE048BE2B6E330ull, ped);
        }
        inline Entity  _GET_PED_LAST_DROPPED_HAT(Ped ped)
        {
            return invoke<Entity>(0x625203BDE08EB185ull, ped);
        }
        inline void    DROP_AMBIENT_PROP(Ped ped)
        {
            invoke<void>(0x16949799D9A3FD3Aull, ped);
        }
        inline void    SET_PED_IS_IGNORED_BY_AUTO_OPEN_DOORS(Ped ped, bool ignored)
        {
            invoke<void>(0x2291AF73CC59F274ull, ped, ignored ? 1 : 0);
        }
        inline bool    GET_PED_IS_BEING_GRAPPLED(Ped ped)
        {
            return invoke<int>(0x4A74FBEAC42030DAull, ped) != 0;
        }
        inline Ped     _GET_PED_GRAPPLER(Ped ped)
        {
            return invoke<Ped>(0x9DD62CE82F48514Aull, ped);
        }
        inline int     GET_PED_GRAPPLE_STATE(Ped ped)
        {
            return invoke<int>(0x68E5597FDCEE0EA2ull, ped);
        }
        inline bool    IS_PED_TRYING_TO_ENTER_A_LOCKED_VEHICLE(Ped ped)
        {
            return invoke<int>(0x201A0973BB2D72A2ull, ped) != 0;
        }
        inline bool    IS_PED_BEING_JACKED(Ped ped)
        {
            return invoke<int>(0x20E676EC65B6801Dull, ped) != 0;
        }
        inline Ped     GET_PEDS_JACKER(Ped ped)
        {
            return invoke<Ped>(0x93E1FB3064ED723Cull, ped);
        }
        inline int     GET_PED_BONE_INDEX(Ped ped, int boneId)
        {
            return invoke<int>(0x41A551CEC0BD72F7ull, ped, boneId);
        }
        inline void    _FORCE_PED_DEATH(Ped victim, Entity killer, Hash weaponHash)
        {
            invoke<void>(0xA2BACC75E3178AAFull, victim, killer, static_cast<int>(weaponHash));
        }
        inline void    TASK_VEHICLE_TEMP_ACTION(Ped driver, Vehicle veh, int action, int durationMs)
        {
            invoke<void>(0x4CC61ED63BD62311ull, driver, veh, action, durationMs);
        }
        inline void    _CUFF_PED(Ped ped)
        {
            invoke<void>(0x69182E8B867EFC85ull, ped);
        }
        inline void    UNCUFF_PED(Ped ped)
        {
            invoke<void>(0x707803B098BF90D3ull, ped);
        }
        inline bool    IS_PED_CUFFED(Ped ped)
        {
            return invoke<int>(0x436EF97A8B1AA64Cull, ped) != 0;
        }
        inline bool    GET_IS_ANIMAL(Ped ped)
        {
            return invoke<int>(0x0BAB99D665EFF0E3ull, ped) != 0;
        }
        inline void    _SET_ANIMAL_IS_WILD(Ped animal, bool wild)
        {
            invoke<void>(0x320C3FF45146827Bull, animal, wild ? 1 : 0);
        }
        inline void    TASK_ANIMAL_UNALERTED(Ped animal, int p1 = -1, int p2 = 0, bool p3 = false, bool p4 = false)
        {
            invoke<void>(0xA301E31ADE02065Dull, animal, p1, p2, p3, p4);
        }
        inline void    TASK_BARK(Ped animal, Entity target, bool aggressive = true)
        {
            invoke<void>(0xC94D0C0D7C403E07ull, animal, target, aggressive);
        }
        inline bool    _GET_IS_BIRD(Ped ped)
        {
            return invoke<int>(0x9ED3B6563CB95AB9ull, ped) != 0;
        }
        inline void    TASK_FLYING_CIRCLE(Ped bird, float speed, Vec3 centerPos, float radius = 12.0f, float p6 = 0.0f)
        {
            invoke<void>(0x404713338D66876Cull, bird, speed, centerPos, radius, p6);
        }
        inline void    TASK_FLY_TO_COORD(Ped bird, float speed, Vec3 pos, bool p5 = false, int p6 = 0)
        {
            invoke<void>(0x6258DFBD29303D2Aull, bird, speed, pos, p5, p6);
        }
        inline void    TASK_FLY_AWAY(Ped bird, Entity threat)
        {
            invoke<void>(0xA5C3D6831795AC84ull, bird, threat);
        }
        inline void    TASK_VEHICLE_ESCORT(Ped driver, Vehicle veh, Vehicle targetVeh, int mode = -1, float speed = 28.0f, int driveStyle = 786603, float minDist = 10.0f)
        {
            invoke<void>(0xA0CFDBFFF0591B48ull, driver, veh, targetVeh, mode, speed, driveStyle, minDist);
        }
        inline void    TASK_DRIVE_BY(Ped driver, Ped targetPed, Vehicle targetVeh, Vec3 targetPos, float radius = 80.0f, int shootRate = 80, bool p10 = true, int firingPattern = 0)
        {
            invoke<void>(0xD88C5E8ED0750F17ull, driver, targetPed, targetVeh, targetPos, radius, shootRate, p10 ? 1 : 0, firingPattern);
        }
        inline void    SET_DRIVER_ABILITY(Ped ped, float ability)
        {
            invoke<void>(0xFBD03A3C4E6A0057ull, ped, ability);
        }
        inline void    SET_DRIVER_RACING_MODIFIER(Ped ped, float modifier)
        {
            invoke<void>(0xF15B4D68212A50A5ull, ped, modifier);
        }
        inline void    TASK_TURN_PED_TO_FACE_ENTITY(Ped ped, Entity target, int durationMs = 4000)
        {
            invoke<void>(0xEEACAC53A52DC2BFull, ped, target, durationMs, 0, 0.0f);
        }
        inline void    TASK_WANDER_STANDARD(Ped ped, float heading = 10.0f, int p2 = 10)
        {
            invoke<void>(0xD8B095E444631F88ull, ped, heading, p2);
        }
        inline bool    _TASK_INTIMIDATED_2(Ped ped, Entity target, int durationMs = 6000, bool p3 = true, int p4 = 0, int p5 = 0, int p6 = 0, int p7 = 0)
        {
            return invoke<int>(0xE88E5D776CC533E5ull, ped, target, durationMs, p3, p4, p5, p6, p7) != 0;
        }
        inline void    TASK_LEAVE_ANY_VEHICLE(Ped ped, int delayMs = 0, int flags = 0)
        {
            invoke<void>(0xC090DDB8AFB2AB20ull, ped, delayMs, flags);
        }
        inline void    TASK_DUCK(Ped ped, int durationMs = 4000)
        {
            invoke<void>(0x679453DC5EB4A040ull, ped, durationMs);
        }
        inline void    TASK_EVASIVE_ANIM(Ped ped, Entity threat, int p2 = 0)
        {
            invoke<void>(0xE43164F7A0DD6D91ull, ped, threat, p2);
        }
        inline void    TASK_CLIMB(Ped ped)
        {
            invoke<void>(0xBCAEED0E7626033Dull, ped);
        }
    }

    namespace WEAPON
    {
        inline bool GET_CURRENT_PED_WEAPON(Ped ped, Hash* weaponOut)
        {
            return invoke<int>(0x465FE2ABC5781BB4ull, ped, weaponOut, 0, true) != 0;
        }
        inline int  GET_MAX_AMMO_IN_CLIP(Ped ped, Hash weapon)
        {
            return invoke<int>(0x15769D055C723003ull, ped, static_cast<int>(weapon));
        }
        inline void GIVE_WEAPON_COLLECTION_TO_PED(Ped ped, Hash loadoutHash, Hash reason = 0x066532DDu)
        {
            invoke<void>(0x338DA2FB7665FB50ull, ped, loadoutHash, reason);
        }
        inline void SET_PED_AMMO_BY_TYPE(Ped ped, Hash ammoItemHash, int count, Hash reason = 0x694CF143u)
        {
            invoke<void>(0xEE189281A02E1E0Full, ped, ammoItemHash, count, reason);
        }
        inline bool REFILL_AMMO_IN_CURRENT_PED_WEAPON(Ped ped)        { return invoke<int>(0x543FAA0BF5D54848ull, ped) != 0; }
        inline void SET_PED_CURRENT_WEAPON_VISIBLE(Ped ped, bool visible, bool deselect = false, bool p3 = false, bool p4 = false)
        {
            invoke<void>(0x0212658FF8DA5B33ull, ped, visible, deselect, p3, p4);
        }
        inline bool IS_WEAPON_MELEE_WEAPON(Hash weaponHash)           { return invoke<int>(0x2BDFBF256A6C7C23ull, static_cast<int>(weaponHash)) != 0; }
        inline void SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(
            Vec3 from, Vec3 to, int damage, bool p3, Hash weaponHash, Ped owner,
            bool audible, float speed, bool invisible, Entity ignore1, Entity ignore2 = Guid{})
        {
            invoke<void>(0xF485D0741C588BD1ull, from, to, damage, p3, static_cast<int>(weaponHash), owner, audible, speed, invisible, ignore1, ignore2);
        }
        inline bool   HAS_PED_GOT_WEAPON(Ped ped, Hash weaponSpec, int mode = 0, bool p3 = false)
        {
            return invoke<int>(0x770BD74372134FD0ull, ped, static_cast<int>(weaponSpec), mode, p3) != 0;
        }
        inline void   SET_CURRENT_PED_WEAPON(Ped ped, Hash weaponSpec, bool p2 = false, int handSlot = 0,
                                             bool p4 = false, bool skipCanEquip = false, int p6 = 0)
        {
            invoke<void>(0xAB6883F352096D4Dull, ped, static_cast<int>(weaponSpec), p2, handSlot, p4, skipCanEquip, p6);
        }
        inline Object MAKE_PED_DROP_WEAPON(Ped ped, int p1 = 1, int p2 = 0, int p3 = 0, int p4 = 0)
        {
            return invoke<Object>(0x1AFD2C98310B39A2ull, ped, p1, p2, p3, p4);
        }
        inline Hash   GET_WEAPONTYPE_GROUP(Hash weaponHash)
        {
            return static_cast<Hash>(invoke<int>(0xAE6600DA1235EB35ull, static_cast<int>(weaponHash)));
        }
        inline void   SET_PED_INFINITE_AMMO_ALL(Ped ped, bool toggle)
        {
            invoke<void>(0xB97496400434A90Cull, ped, toggle);
        }
        inline void   SET_PED_INFINITE_AMMO_CLIP(Ped ped, bool toggle)
        {
            invoke<void>(0x494358BE0455E1F9ull, ped, toggle);
        }
        inline bool   MAKE_PED_RELOAD(Ped ped)
        {
            return invoke<int>(0x008104EC861E1AEEull, ped) != 0;
        }
        inline void   SET_PED_CHANCE_OF_FIRING_BLANKS(Ped ped, float minChance, float maxChance)
        {
            invoke<void>(0x6DD4FCE4589628ACull, ped, minChance, maxChance);
        }
        inline void   CLEAR_PED_CHANCE_OF_FIRING_BLANKS(Ped ped)
        {
            invoke<void>(0x2D1DB6A23A7663B3ull, ped);
        }
        inline void   REMOVE_ALL_PED_AMMO(Ped ped)
        {
            invoke<void>(0x14344DEBE47C3F21ull, ped);
        }
        inline void   SET_PED_WEAPON_DAMAGE_MODIFIER(Ped ped, Hash weaponHash, float mult)
        {
            invoke<void>(0x8260873322470EBBull, ped, static_cast<int>(weaponHash), mult);
        }
        inline void   REMOVE_ALL_PROJECTILES_OF_TYPE(Hash weaponHash, bool explode = false)
        {
            invoke<void>(0x2E5EA8FE0EB8929Eull, static_cast<int>(weaponHash), explode);
        }
        inline bool   GET_PROJECTILE_OF_PROJECTILE_TYPE_WITHIN_DISTANCE(
            Ped ped, Hash weaponHash, float distance, float* outCoords4, Entity* outProjectile,
            bool mustBeStationary = false, bool ownedByPed = false)
        {
            return invoke<int>(0x9EFA59526A876795ull, ped, static_cast<int>(weaponHash), distance,
                outCoords4, outProjectile, mustBeStationary, ownedByPed) != 0;
        }
        inline Object GET_CURRENT_PED_WEAPON_ENTITY_INDEX(Ped ped, int attachPoint = 0)
        {
            return invoke<Object>(0x650F4A03C4C6F56Cull, ped, attachPoint);
        }
        inline void   SET_CUTSCENES_WEAPON_FLASHLIGHT_ON_THIS_FRAME(Object weaponObj, bool enabled)
        {
            invoke<void>(0xE5A04550431A6AC8ull, weaponObj, enabled);
        }
        inline int  GET_WEAPON_OBJECT_TINT_INDEX(Entity weaponObj)
        {
            return invoke<int>(0xCBF8B37FBB89EB79ull, weaponObj);
        }
        inline void SET_ALLOW_ANY_WEAPON_DROP(Ped ped, bool allow)
        {
            invoke<void>(0x9827464987FCF387ull, ped, allow);
        }
        inline void SET_PED_DROPS_WEAPONS_WHEN_DEAD(Ped ped, bool drops, bool p2 = true)
        {
            invoke<void>(0xE2E62E57B89518D3ull, ped, drops ? 1 : 0, p2 ? 1 : 0);
        }
        inline void SET_PED_DROPS_INVENTORY_WEAPON(Ped ped, Hash weaponHash)
        {
            invoke<void>(0xFF803F19DF75E777ull, ped, static_cast<int>(weaponHash));
        }
    }

    namespace INVENTORY
    {
        inline int     GET_INVENTORY_ID_FROM_PED(Ped ped)             { return invoke<int>(0x5C09919CEC2DCB5Dull, ped); }
        inline bool    IS_INVENTORY_ID_VALID(int invId)               { return invoke<int>(0x966C9177B27F5C85ull, invId) != 0; }
        inline int64_t GET_ITEM_COUNT_WITH_ITEMID(int invId, Hash itemHash, bool ignoreDefault = false)
        {
            return invoke<int64_t>(0x0368842118780FA2ull, invId, static_cast<int>(itemHash), ignoreDefault);
        }
        inline bool    GET_GUID_FROM_ITEMID(int invId, const uint32_t* containerGuid4, Hash itemHash, Hash slotHash, uint32_t* outGuid4)
        {
            return invoke<int>(0xE7A37576779202C1ull, invId, containerGuid4, static_cast<int>(itemHash), static_cast<int>(slotHash), outGuid4) != 0;
        }
        inline int     EQUIP_ITEM_WITH_GUID(int invId, const uint32_t* itemRef4, bool fitted, Hash reasonHash = 0xE4DF46D5u)
        {
            return invoke<int>(0x7AD89F2F8CBCEE1Dull, invId, itemRef4, fitted, static_cast<int>(reasonHash));
        }
    }

    namespace VEHICLE
    {
        inline Vehicle GET_LAST_DRIVEN_VEHICLE()                      { return invoke<Vehicle>(0x4696A1E656B0C1F5ull); }
        inline Ped     GET_PED_IN_VEHICLE_SEAT(Vehicle veh, int seat) { return invoke<Ped>(0x8F49AC9944BF22DDull, veh, seat); }
        inline void    CLEAR_VEHICLE_TASKS(Vehicle veh)               { invoke<void>(0x7283AAD6EBE439B3ull, veh); }
        inline void    SET_VEHICLE_FIXED(Vehicle veh)                 { invoke<void>(0x562E51A9867EED7Dull, veh); }
        inline void    SET_VEHICLE_ENGINE_HEALTH(Vehicle veh, float frac01) { invoke<void>(0x27AF2B2CB362AC7Bull, veh, frac01); }
        inline void    SET_VEHICLE_NEEDS_HOTWIRE(Vehicle veh, bool need)
        {
            invoke<void>(0xE0EF4FFB6A7C23C7ull, veh, need);
            invoke<void>(0xEF7185CF3B34C7C6ull, veh, need);
        }
        inline void    SET_VEHICLE_ENGINE_ON(Vehicle veh, bool on, bool instantly = true, bool disableAutoStart = false)
        {
            invoke<void>(0x3465D18749B305EBull, veh, on, instantly, disableAutoStart);
        }
        inline void    SET_VEHICLE_FORWARD_SPEED(Vehicle veh, float speed)
        {
            invoke<void>(0x60ED09180606D50Bull, veh, speed, false);
        }
        inline void    SET_VEHICLE_CHEAT_POWER_INCREASE(Vehicle veh, float mult)
        {
            invoke<void>(0xAD41E5E73182066Bull, veh, mult);
        }
        inline void    SET_VEHICLE_DIRT_LEVEL(Vehicle veh, float lvl) { invoke<void>(0x116EA2F58A73CB9Full, veh, lvl); }
        inline void    SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(Vehicle veh, bool toggle)
        {
            invoke<void>(0x17EEABE3B407ECE5ull, veh, toggle);
        }
        inline void    SET_VEHICLE_HAS_STRONG_AXLES(Vehicle veh, bool toggle)
        {
            invoke<void>(0x5BA55E03DADDAC37ull, veh, toggle);
        }
        inline void    SET_VEHICLE_WHEELS_CAN_BREAK(Vehicle veh, bool toggle)
        {
            invoke<void>(0xFD8A04887C6EC83Bull, veh, toggle);
        }
        inline void    SET_VEHICLE_TYRES_CAN_BURST(Vehicle veh, bool toggle)
        {
            invoke<void>(0xCAEF901A142F5B16ull, veh, toggle);
        }
        inline void    SET_VEHICLE_STRONG(Vehicle veh, bool toggle)   { invoke<void>(0x36077FC254CEAAEAull, veh, toggle); }
        inline void    SET_VEHICLE_HAS_UNBREAKABLE_LIGHTS(Vehicle veh, bool toggle)
        {
            invoke<void>(0xFD75FA0D36FC7AA1ull, veh, toggle);
        }
        inline void    SET_VEHICLE_DOORS_LOCKED(Vehicle veh, int state)
        {
            invoke<void>(0xF8A2AA2669087595ull, veh, state);
        }
        inline void    SET_VEHICLE_TYRE_FIXED(Vehicle veh, int idx)   { invoke<void>(0xE96DF8FD94B93678ull, veh, idx); }
        inline void    SET_VEHICLE_WHEELS_FIXED(Vehicle veh)          { invoke<void>(0x6C3A3CC588007F74ull, veh); }
        inline void    ROLL_DOWN_WINDOWS(Vehicle veh)                 { invoke<void>(0x96BAA334B9DDFC73ull, veh); }
        inline void    ROLL_UP_WINDOW(Vehicle veh, int idx)           { invoke<void>(0xDA11EA31D6B94BA3ull, veh, idx); }
        inline void    SET_VEHICLE_SIREN(Vehicle veh, bool on)        { invoke<void>(0x1B9107B9A2DDFF65ull, veh, on); }
        inline void    SET_VEHICLE_HAS_MUTED_SIRENS(Vehicle veh, bool muted)
        {
            invoke<void>(0xA8F21F3C1960BF50ull, veh, muted);
        }
        inline void    SET_VEHICLE_GRAVITY(Vehicle veh, bool toggle)  { invoke<void>(0x588ADBCC60B33179ull, veh, toggle); }
        inline void    SET_VEHICLE_FRICTION_OVERRIDE(Vehicle veh, float friction)
        {
            invoke<void>(0x080B82B65DBB2DCFull, veh, friction);
        }
        inline void    SET_BOAT_SINKS_WHEN_WRECKED(Vehicle veh, bool sinks)
        {
            invoke<void>(0x5FEE15E29D592CE8ull, veh, sinks);
        }
        inline void    SET_VEHICLE_INDICATOR_LIGHTS(Vehicle veh, int dir, bool on)
        {
            invoke<void>(0x1561A233A564614Aull, veh, dir, on);
        }
        inline bool    IS_VEHICLE_TYRE_BURST(Vehicle veh, int idx, bool completely = true)
        {
            return invoke<int>(0x0522993D57192214ull, veh, idx, completely) != 0;
        }
        inline void    SET_VEHICLE_TYRE_BURST(Vehicle veh, int idx, bool onRim = true, float p3 = 1000.0f)
        {
            invoke<void>(0x7EBEF0D1E7E88C8Dull, veh, idx, onRim, p3);
        }
        inline void    SMASH_VEHICLE_WINDOW(Vehicle veh, int winIdx)  { invoke<void>(0x6E20D1C36CF323AEull, veh, winIdx); }
        inline bool    IS_VEHICLE_ON_ALL_WHEELS(Vehicle veh)          { return invoke<int>(0xD69AB11FF2A2EE6Aull, veh) != 0; }
        inline bool    IS_THIS_MODEL_A_TRAIN(uint64_t model)          { return invoke<int>(0x3E120E8B03F73707ull, model) != 0; }
        inline void    MODIFY_VEHICLE_TOP_SPEED(Vehicle veh, float percent) { invoke<void>(0x8B353295CA526C73ull, veh, percent); }
        inline void    SET_VEHICLE_BURNOUT(Vehicle veh, bool toggle)  { invoke<void>(0x59D3075D3CDA5945ull, veh, toggle); }
        inline void    SET_VEHICLE_HANDBRAKE(Vehicle veh, bool toggle) { invoke<void>(0x3B1668EF6E41AE51ull, veh, toggle); }
        inline void    SET_VEHICLE_ALARM(Vehicle veh, bool toggle)    { invoke<void>(0xAF1B44ADE11A2AB3ull, veh, toggle); }
        inline void    SET_VEHICLE_LIGHTS(Vehicle veh, int mode)      { invoke<void>(0x6AD351829D60F5F1ull, veh, mode); }
        inline void    SET_VEHICLE_FULLBEAM(Vehicle veh, bool toggle) { invoke<void>(0x9408EC238C9C66B2ull, veh, toggle); }
        inline void    SET_VEHICLE_INTERIORLIGHT(Vehicle veh, bool toggle) { invoke<void>(0x0A0EB658A09199B2ull, veh, toggle); }
        inline void    SET_VEHICLE_DOOR_OPEN(Vehicle veh, int doorIdx, bool loose = false, bool instantly = false)
        {
            invoke<void>(0x5B98DBEDAAF31C6Dull, veh, doorIdx, loose, instantly);
        }
        inline void    SET_VEHICLE_DOORS_SHUT(Vehicle veh, bool instantly = false)
        {
            invoke<void>(0xA4EE0DA55B00329Bull, veh, instantly);
        }
        inline void    SET_VEHICLE_DOOR_BROKEN(Vehicle veh, int doorIdx, bool deleteDoor = false)
        {
            invoke<void>(0x5E39287F699930DFull, veh, doorIdx, deleteDoor);
        }
        inline void    SET_BOAT_ANCHOR(Vehicle veh, bool toggle)      { invoke<void>(0xFA46D9A65154FBB0ull, veh, toggle); }
        inline void    SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(Vehicle veh, bool toggle)
        {
            invoke<void>(0x17C5DC7CEAB64580ull, veh, toggle);
        }
        inline void    SET_VEHICLE_INFLUENCES_WANTED_LEVEL(Vehicle veh, bool toggle)
        {
            invoke<void>(0x02AFE25D3E7BD0BFull, veh, toggle);
        }
        inline void    SET_VEHICLE_IS_STOLEN(Vehicle veh, bool toggle) { invoke<void>(0x200DA36593CD037Eull, veh, toggle); }
        inline void    SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(Vehicle veh, bool toggle)
        {
            invoke<void>(0x957CF746EDBF17A6ull, veh, toggle);
        }
        inline void    SET_VEHICLE_ENGINE_CAN_DEGRADE(Vehicle veh, bool toggle)
        {
            invoke<void>(0x58E3D977B71B3EC8ull, veh, toggle);
        }
        inline void    SET_VEHICLE_MUD_LEVEL(Vehicle veh, float lvl)  { invoke<void>(0x9B34CD75B2EA1B68ull, veh, lvl); }
        inline bool    IS_RECIPE_AVAILABLE_FOR_VEHICLE(Vehicle veh, Hash modHash)
        {
            return invoke<int>(0x2A3EF9B7C56C783Aull, veh, static_cast<int>(modHash)) != 0;
        }
        inline void    ADD_VEHICLE_RECIPE(Vehicle veh, Hash modHash)  { invoke<void>(0xF8D9720AB9633C40ull, veh, static_cast<int>(modHash)); }
        inline void    REMOVE_VEHICLE_RECIPE(Vehicle veh, Hash modHash) { invoke<void>(0xBAF45734DD937C4Eull, veh, static_cast<int>(modHash)); }
        inline Hash    GET_VEHICLE_MOD_IN_SLOT(Vehicle veh, Hash slotHash)
        {
            return static_cast<Hash>(invoke<int>(0x5F92584040AFFA8Bull, veh, static_cast<int>(slotHash)));
        }
        inline void    SET_HELI_BLADES_FULL_SPEED(Vehicle veh)        { invoke<void>(0xEF04CB3267A60B06ull, veh); }
        inline void    CONTROL_LANDING_GEAR(Vehicle veh, int state)   { invoke<void>(0xEA900015AEBAFFA7ull, veh, state); }
        inline int     GET_LANDING_GEAR_STATE(Vehicle veh)            { return invoke<int>(0xE0A329F24C24000Full, veh); }
        inline int     GET_VEHICLE_CLASS(Vehicle veh)                 { return invoke<int>(0xB9A1D69F41F0839Eull, veh); }
        inline float   GET_VEHICLE_ENGINE_HEALTH(Vehicle veh)         { return invoke<float>(0xBC4DDF7E6F240053ull, veh); }
        inline float   GET_VEHICLE_BODY_HEALTH(Vehicle veh)           { return invoke<float>(0x81CC3E91BDEEC47Aull, veh); }
        inline bool    GET_IS_VEHICLE_ENGINE_RUNNING(Vehicle veh)     { return invoke<int>(0xD33613CFE552CF8Aull, veh) != 0; }
        inline int     GET_VEHICLE_NUMBER_OF_PASSENGERS(Vehicle veh)  { return invoke<int>(0x8832864DA60C0E9Aull, veh); }
        inline int     GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(Vehicle veh) { return invoke<int>(0xEA19D1F9563AA0E3ull, veh); }
        inline bool    IS_THIS_MODEL_A_BOAT(uint64_t model)           { return invoke<int>(0xA48BC4EA86630383ull, model) != 0; }
        inline bool    IS_THIS_MODEL_A_HELI(uint64_t model)           { return invoke<int>(0x6241EB3F464A92E9ull, model) != 0; }
        inline bool    IS_THIS_MODEL_A_PLANE(uint64_t model)          { return invoke<int>(0x535078529427C5E3ull, model) != 0; }
        inline void    SET_VEHICLE_PRESET(Vehicle veh, Hash presetHash)
        {
            invoke<void>(0x6641A3E95C5A9BCFull, veh, static_cast<int>(presetHash));
        }
        inline bool    IS_VEHICLE_RECIPE_SET(Vehicle veh, Hash recipeHash)
        {
            return invoke<int>(0x49332DB0E89E355Eull, veh, static_cast<int>(recipeHash)) != 0;
        }
        inline bool    IS_VEHICLE_SEAT_FREE(Vehicle veh, int seat)
        {
            return invoke<int>(0x355B131B1FAD3E4Eull, veh, seat) != 0;
        }
        inline void    SET_VEHICLE_EXTRA(Vehicle veh, int extraId, bool disable)
        {
            invoke<void>(0xADABD80B915ED8C2ull, veh, extraId, disable);
        }
        inline bool    SET_VEHICLE_ON_GROUND_PROPERLY(Vehicle veh, bool p1 = false, int p2 = 0, bool p3 = false)
        {
            return invoke<int>(0xFE1F80AD8D9CCCDAull, veh, p1, p2, p3) != 0;
        }
        inline void    SET_VEHICLE_FUEL_FRACTION(Vehicle veh, float frac01)
        {
            invoke<void>(0xF8608BD96BB7A1E7ull, veh, frac01);
        }
        inline bool    VEHICLE_HAS_FUEL_TANK(Vehicle veh)
        {
            return invoke<int>(0xCAC43A3DF62352DDull, veh) != 0;
        }
        inline void    SET_VEHICLE_CAN_BREAK(Vehicle veh, bool toggle)
        {
            invoke<void>(0x4B9B99EE3A1262A6ull, veh, toggle);
        }
        inline void    SET_DISABLE_VEHICLE_ENGINE_FIRES(Vehicle veh, bool disable)
        {
            invoke<void>(0xD4F946A12EB911A0ull, veh, disable);
        }
        inline void    SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(Vehicle veh, bool disable)
        {
            invoke<void>(0x5DFFE3EBA86A0418ull, veh, disable);
        }
        inline void    SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(Vehicle veh, bool disable)
        {
            invoke<void>(0xE64FB50048F67954ull, veh, disable);
        }
        inline void    SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(Vehicle veh, bool allow)
        {
            invoke<void>(0x12821C6072CDCF5Full, veh, allow);
        }
        inline void    SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(Vehicle veh, bool allow)
        {
            invoke<void>(0x989E1E5C5BFD6C63ull, veh, allow);
        }
        inline void    SET_TRAIN_SPEED(Vehicle train, float speed)    { invoke<void>(0x0833504420459440ull, train, speed); }
        inline void    SET_TRAIN_CRUISE_SPEED(Vehicle train, float speed)
        {
            invoke<void>(0x169486C3FEFDE14Dull, train, speed);
        }
        inline void    SET_TRAIN_DESTRUCTION_ENABLED(Vehicle train, bool enabled)
        {
            invoke<void>(0x866F7F5FF81D1DE1ull, train, enabled);
        }
        inline void    SET_TRAIN_STOPS_FOR_STATIONS(Vehicle train, bool toggle)
        {
            invoke<void>(0x55E0FF6EBE7D3FC8ull, train, toggle);
        }
        inline void    TRAIN_LEAVE_STATION(Vehicle train)             { invoke<void>(0x88B978908781BCB8ull, train); }
        inline Hash    GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(uint64_t model)
        {
            return static_cast<Hash>(invoke<int>(0x18E48FD30685E9FAull, model));
        }
        inline void    LOWER_CONVERTIBLE_ROOF(Vehicle veh, bool instant = false)
        {
            invoke<void>(0x2B04D92D74EB602Dull, veh, instant);
        }
        inline void    RAISE_CONVERTIBLE_ROOF(Vehicle veh, bool instant = false)
        {
            invoke<void>(0x7B979FB614C5499Eull, veh, instant);
        }
        inline void    SET_WHEELIE_ENABLED(Vehicle veh, bool toggle)
        {
            invoke<void>(0x8FB505306D7A104Cull, veh, toggle);
        }
        inline void    _SET_VEHICLE_LOWERED_SUSPENSION(Vehicle veh, bool lowered)
        {
            invoke<void>(0xC29302BCC12E9057ull, veh, lowered);
        }
        inline void    SET_CAN_ADJUST_GROUND_CLEARANCE(Vehicle veh, bool toggle)
        {
            invoke<void>(0x12BF570B582320B2ull, veh, toggle);
        }
        inline void    SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(Vehicle veh, bool toggle)
        {
            invoke<void>(0x313396396BBC68B5ull, veh, toggle);
        }
        inline void    SET_VEHICLE_ACT_AS_IF_HIGH_SPEED_FOR_FRAG_SMASHING(Vehicle veh, bool toggle)
        {
            invoke<void>(0x17DF6BE4854EEE0Aull, veh, toggle);
        }
        inline void    SET_ENABLE_VEHICLE_SLIPSTREAMING(bool enable)
        {
            invoke<void>(0x20D901CF8C0E1B09ull, enable);
        }
        inline void    _SET_VEHICLE_WET_LEVEL(Vehicle veh, float level01)
        {
            invoke<void>(0x9042E078A5544F60ull, veh, level01);
        }
        inline void    _SET_VEHICLE_ENVEFF_WEAR_LEVEL(Vehicle veh, float level01)
        {
            invoke<void>(0x5575CDEB38C8B5A0ull, veh, level01);
        }
        inline void    SUPPRESS_NEONS_ON_VEHICLE(Vehicle veh, bool suppress)
        {
            invoke<void>(0x2D3301DFFC5A2B99ull, veh, suppress);
        }
        inline void    SET_VEHICLE_BRAKE_LIGHTS(Vehicle veh, bool on)
        {
            invoke<void>(0x50DA6AD7E0691AF6ull, veh, on);
        }
        inline void    DETACH_VEHICLE_FROM_TRAILER(Vehicle veh)
        {
            invoke<void>(0xC2AA01AE86445C34ull, veh);
        }
        inline void    SET_DOOR_ALLOWED_TO_BE_BROKEN_OFF(Vehicle veh, int doorIdx, bool allow)
        {
            invoke<void>(0xBDD07FB3F7E04629ull, veh, doorIdx, allow);
        }
        inline void    SET_VEHICLE_STEER_BIAS(Vehicle veh, float bias)
        {
            invoke<void>(0x1611B03C7B2551EEull, veh, bias);
        }
        inline void    SET_VEHICLE_OUT_OF_CONTROL(Vehicle veh, bool killDriver, bool explodeOnImpact, Ped killer = Guid{})
        {
            invoke<void>(0x6F3C6EA75E7D4D13ull, veh, killDriver, explodeOnImpact, killer);
        }
        inline void    START_VEHICLE_ALARM(Vehicle veh)
        {
            invoke<void>(0x8CE5AE8F25EDCFF7ull, veh);
        }
        inline void    SET_HELI_BLADES_SPEED(Vehicle veh, float speed01)
        {
            invoke<void>(0xA8495F4E84092CC4ull, veh, speed01);
        }
        inline void    _RESET_WATERCRAFT_BUOYANCY(Vehicle veh)
        {
            invoke<void>(0x0FD5071A3B9FCF98ull, veh);
        }
        inline void    _SET_BOAT_STABILITY_SCALAR(Vehicle veh, float scalar)
        {
            invoke<void>(0xBDCF7852670F10D8ull, veh, scalar);
        }
        inline void    SET_BOAT_IGNORE_LAND_PROBES(Vehicle boat, bool ignore)
        {
            invoke<void>(0x5CFCF7E3AD0088EDull, boat, ignore);
        }
        inline void    _TRIGGER_TRAIN_WHISTLE(Vehicle train, Hash soundHash = 0x839504CBu, bool p2 = false, bool p3 = false)
        {
            invoke<void>(0x9CA33D4D301EDD13ull, train, soundHash, p2, p3);
        }
        inline void    _SET_ENTITY_MATERIAL_TINT_RGB(Vehicle veh, int r, int g, int b)
        {
            invoke<void>(0xF572D40E6E37C972ull, veh, r, g, b);
        }
        inline void    _SET_VEHICLE_SHADER_DIRT_LEVEL(Vehicle veh, float level01)
        {
            invoke<void>(0xAB0EAE71BC5183FCull, veh, level01);
        }
        inline void    REMOVE_DECALS_FROM_VEHICLE(Vehicle veh)
        {
            invoke<void>(0x28D1EA2EEAD34512ull, veh);
        }
        inline void    SET_VEHICLE_DOOR_CONTROL(Vehicle veh, int doorIdx, int speed, float angle)
        {
            invoke<void>(0x457EB1302A80EF14ull, veh, doorIdx, speed, angle);
        }
        inline void    REMOVE_VEHICLE_WINDOW(Vehicle veh, int windowIdx)
        {
            invoke<void>(0xEA0D220E8BA0EA5Dull, veh, windowIdx);
        }
        inline void    _SET_VEHICLE_FIXED_2(Vehicle veh, bool fixAttached = true)
        {
            invoke<void>(0xE645C63385285F13ull, veh, fixAttached);
        }
        inline void    SET_VEHICLE_BODY_HEALTH(Vehicle veh, float health01)
        {
            invoke<void>(0x0D73985FAA33551Bull, veh, health01);
        }
        inline void    SET_VEHICLE_WHEELS_CAN_BREAK_OFF_WHEN_BLOW_UP(Vehicle veh, bool toggle)
        {
            invoke<void>(0x8654434E3B9D386Cull, veh, toggle);
        }
        inline void    SET_VEHICLE_LOD_MULTIPLIER(Vehicle veh, float mult)
        {
            invoke<void>(0x615133F0A0A1D4E4ull, veh, mult);
        }
        inline void    _SET_VEHICLE_GEAR_RANGE(Vehicle veh, int maxGear, int minGear)
        {
            invoke<void>(0xAD1695F626AD9EE8ull, veh, maxGear, minGear);
        }
        inline void    BRING_VEHICLE_TO_HALT(Vehicle veh, float stopDistance, int durationSec, bool p3 = false, bool p4 = false)
        {
            invoke<void>(0x61CD95DFD9F4170Full, veh, stopDistance, durationSec, p3, p4);
        }
        inline void    STOP_BRINGING_VEHICLE_TO_HALT(Vehicle veh)
        {
            invoke<void>(0x0225E7D183F9CCF4ull, veh);
        }
        inline void    RESET_VEHICLE_WHEELS(Vehicle veh, bool resetAll = true)
        {
            invoke<void>(0x2D591A002FDD2F1Dull, veh, resetAll);
        }
        inline void    _SET_VEHICLE_BRAKE_LOCK(Vehicle veh, bool toggle)
        {
            invoke<void>(0x7DC679BC88D6D0F1ull, veh, toggle);
        }
        inline void    _SET_VEHICLE_REDUCE_GRIP(Vehicle veh, bool toggle)
        {
            invoke<void>(0x119635536CC86D8Eull, veh, toggle);
        }
        inline void    _SET_HELI_FLIGHT_ASSIST(Vehicle heli, bool enabled)
        {
            invoke<void>(0x214452E3787C9FCDull, heli, enabled);
        }
        inline void    SET_BOAT_REMAINS_ANCHORED_WHILE_PLAYER_IS_DRIVER(Vehicle boat, bool toggle, bool p2 = false)
        {
            invoke<void>(0xFA65C858D7988E0Cull, boat, toggle, p2);
        }
        inline bool GET_VEHICLE_DOORS_LOCKED_FOR_PLAYER(Vehicle veh, Ped ped)
        {
            return invoke<int>(0xBE533EC3A71E2B6Eull, veh, ped) != 0;
        }
        inline int  GET_NUMBER_OF_VEHICLE_DOORS(Vehicle veh)
        {
            return invoke<int>(0x187C68171888220Cull, veh);
        }
        inline int  GET_VEHICLE_INDIVIDUAL_DOOR_LOCK_STATUS(Vehicle veh, int doorIdx)
        {
            return invoke<int>(0xE972168150B97EF6ull, veh, doorIdx);
        }
        inline void SET_VEHICLE_INDIVIDUAL_DOORS_LOCKED(Vehicle veh, int doorIdx, int lockStatus)
        {
            invoke<void>(0x6A33BF09560E28AEull, veh, doorIdx, lockStatus);
        }
        inline void SET_DONT_ALLOW_PLAYER_TO_ENTER_VEHICLE_IF_LOCKED_FOR_PLAYER(Vehicle veh, bool toggle)
        {
            invoke<void>(0x36FC48F69C23E0DDull, veh, toggle);
        }
        inline bool IS_VEHICLE_ALARM_ACTIVATED(Vehicle veh)
        {
            return invoke<int>(0xBADBA0A62170658Bull, veh) != 0;
        }
        inline void SET_FORCE_VEHICLE_ENGINE_DAMAGE_BY_BULLET(Vehicle veh, bool toggle)
        {
            invoke<void>(0xE1E235938071D4ECull, veh, toggle);
        }
        inline void _SET_VEHICLE_EMERGENCY_LIGHT_STAGE(Vehicle veh, int stage, int mode = 0, int param = 0)
        {
            invoke<void>(0x23E82748BCEE97B8ull, veh, stage, mode, param);
        }
        inline void _SET_TAXI_LIGHTS(Vehicle veh, bool on)
        {
            invoke<void>(0x79C3A6DD968D5E7Bull, veh, on);
        }
        inline void SET_FORCE_HD_VEHICLE(Vehicle veh, bool forceHd)
        {
            invoke<void>(0xEDCA3A43F7A24C2Bull, veh, forceHd);
        }
        inline void SET_VEHICLE_CAN_BE_TARGETTED(Vehicle veh, bool toggle)
        {
            invoke<void>(0x4BB523E9FADAB45Full, veh, toggle);
        }
        inline void SET_VEHICLE_NOT_STEALABLE_AMBIENTLY(Vehicle veh, bool toggle)
        {
            invoke<void>(0xA654094DF6368F51ull, veh, toggle);
        }
        inline void SET_VEHICLE_FLIGHT_NOZZLE_POSITION(Vehicle plane, float pos01, bool instant = false)
        {
            invoke<void>(0x7BD652D27F35005Dull, plane, pos01, instant);
        }
        inline void SET_FORKLIFT_FORK_HEIGHT(Vehicle forklift, float height01)
        {
            invoke<void>(0xA44FA5AF6C1D21B8ull, forklift, height01);
        }
        inline void SET_BOAT_ANCHOR_EX(Vehicle boat, bool anchored)
        {
            invoke<void>(0xEE1A7C2D94AC0B47ull, boat, anchored);
        }
        inline void SET_BOAT_ANCHOR_FORCE(Vehicle boat, float force)
        {
            invoke<void>(0xF226BDE7A9A50C8Full, boat, force);
        }
        inline void EXPLODE_VEHICLE(Vehicle veh, bool isAudible = true, bool isInvisible = false, Entity killer = Guid{})
        {
            invoke<void>(0x13A896288A231261ull, veh, isAudible ? 1 : 0, isInvisible, killer);
        }
        inline void SET_VEH_HAS_NORMAL_RADIO(Vehicle veh)
        {
            invoke<void>(0xF407B85AD006F6F0ull, veh);
        }
        inline bool IS_VEHICLE_SIREN_ON(Vehicle veh)
        {
            return invoke<int>(0x2BD8340A7E0612F6ull, veh) != 0;
        }
        inline bool IS_VEHICLE_SIREN_AUDIO_ON(Vehicle veh)
        {
            return invoke<int>(0xC32047AEEAF9E21Bull, veh) != 0;
        }
        inline void ATTACH_VEHICLE_TO_TRAILER(Vehicle veh, Vehicle trailer, float radius = 10.0f)
        {
            invoke<void>(0x7423906E9A963923ull, veh, trailer, radius);
        }
        inline bool GET_VEHICLE_TRAILER_VEHICLE(Vehicle veh, Vehicle* outTrailer)
        {
            return invoke<int>(0x613CF8BE307985DCull, veh, outTrailer) != 0;
        }
        inline void _SET_VEHICLE_TOW_TRUCK_ARM_POSITION(Vehicle towTruck, float pos01)
        {
            invoke<void>(0x175210AED6D16017ull, towTruck, pos01);
        }
        inline void _ATTACH_VEHICLE_TO_TOW_WINCH(Vehicle towTruck, Vehicle targetVeh)
        {
            invoke<void>(0x0E6ECF1C245613A7ull, towTruck, targetVeh);
        }
        inline void DETACH_VEHICLE_FROM_TOW_TRUCK(Vehicle towTruck, Vehicle targetVeh)
        {
            invoke<void>(0x52217E13FD005437ull, towTruck, targetVeh);
        }
        inline void DETACH_VEHICLE_FROM_ANY_TOW_TRUCK(Vehicle veh)
        {
            invoke<void>(0xC6FD67CD328ED51Cull, veh);
        }
        inline Entity GET_ENTITY_ATTACHED_TO_TOW_TRUCK(Vehicle towTruck)
        {
            return invoke<Entity>(0xC0A55E5736330E13ull, towTruck);
        }
        inline void CREATE_PICK_UP_ROPE_FOR_CARGOBOB(Vehicle cargobob)
        {
            invoke<void>(0x47C77FC1BD0B5A74ull, cargobob);
        }
        inline void REMOVE_PICK_UP_ROPE_FOR_CARGOBOB(Vehicle cargobob)
        {
            invoke<void>(0xB556764C21EF8306ull, cargobob);
        }
        inline void SET_PICKUP_ROPE_LENGTH_FOR_CARGOBOB(Vehicle cargobob, float length1, float length2, bool state = true)
        {
            invoke<void>(0xB4CE654F54B6E26Bull, cargobob, length1, length2, state);
        }
        inline void DETACH_ENTITY_FROM_CARGOBOB(Vehicle cargobob, Entity ent)
        {
            invoke<void>(0x91753F641F5D1848ull, cargobob, ent);
        }
        inline bool DETACH_VEHICLE_FROM_ANY_CARGOBOB(Vehicle veh)
        {
            return invoke<int>(0xFDC3FF6D4426BD55ull, veh) != 0;
        }
        inline Entity GET_ENTITY_ATTACHED_TO_CARGOBOB(Vehicle cargobob)
        {
            return invoke<Entity>(0x6F01E9E1DD20E629ull, cargobob);
        }
    }

    namespace CAMERA
    {
        inline Vec3  GET_GAMEPLAY_CAM_COORD()                         { return invoke<Vec3>(0xF467A691A6ACDFDFull); }
        inline Vec3  GET_GAMEPLAY_CAM_ROT(int order = 2)              { return invoke<Vec3>(0xA7D6A859FDAD2D4Aull, order); }
        inline float GET_GAMEPLAY_CAM_FOV()                           { return invoke<float>(0x311391AF095691A5ull); }
        inline void  SHAKE_GAMEPLAY_CAM(Hash shakeHash, float amp)    { invoke<void>(0xAFADFAD6264CE4B9ull, static_cast<int>(shakeHash), amp); }
        inline bool  IS_GAMEPLAY_CAM_SHAKING()                        { return invoke<int>(0x5F5B241015B3A0B5ull) != 0; }
        inline void  REQUEST_CAM_AIM(float headingRad, float pitchRad, float rate = 1.0f, bool defer = false)
        {
            invoke<void>(0xE18B647351886512ull, headingRad, pitchRad, rate, defer);
        }
        inline void  SET_FIRST_PERSON_VIEW(bool enabled)              { invoke<void>(0xF800DCFF50A3EC2Bull, enabled); }
        inline void  SET_FOLLOW_CAM_DISTANCE(int dist)                { invoke<void>(0x9A7EE6A1D6661AD0ull, dist); }
        inline void  SET_HOOD_VIEW(bool enabled)                      { invoke<void>(0x1E41D470FA1C2965ull, enabled); }
        inline void  FORCE_HOOD_VIEW(bool enabled)                    { invoke<void>(0x71172154609F503Full, enabled); }
        inline void  CLEAR_HOOD_OVERRIDE()                            { invoke<void>(0x11563E280405C143ull); }
        inline void  STOP_GAMEPLAY_CAM_SHAKING(bool immediately = true) { invoke<void>(0x6F049A061F21BC2Dull, immediately); }
        inline void  STOP_SCRIPT_CAM_SHAKING(bool immediately = true)   { invoke<void>(0x06AE570AB66D82EBull, immediately); }
        inline bool  IS_GAMEPLAY_CAM_RENDERING()                        { return invoke<int>(0xB7CB1BED799F158Eull) != 0; }
        inline bool  IS_CINEMATIC_CAM_RENDERING()                       { return invoke<int>(0xCE552407408387F8ull) != 0; }
        inline bool  IS_AIM_CAM_ACTIVE()                                { return invoke<int>(0x46F61F889670BA90ull) != 0; }
        inline bool  IS_FIRST_PERSON_VIEW_MODE()                        { return invoke<int>(0x6BA55EF6A2A154F5ull) != 0; }
        inline Vec3  GET_FINAL_RENDERED_CAM_COORD()                     { return invoke<Vec3>(0x13D4BE90ACAD1FDAull); }
        inline Vec3  GET_FINAL_RENDERED_CAM_ROT(int order = 2)          { return invoke<Vec3>(0x7A22D9359FD97A42ull, order); }
        inline float GET_FINAL_RENDERED_CAM_FOV()                       { return invoke<float>(0xE1AF7095FB508868ull); }
        inline bool  IS_SPHERE_VISIBLE(Vec3 pos, float radius)          { return invoke<int>(0x05D67639D16BE4A0ull, pos, radius) != 0; }
        inline void  SET_GAMEPLAY_CAM_SHAKE_AMPLITUDE(float amp)        { invoke<void>(0x3B5BB7C7A8F1CA0Aull, amp); }
        inline bool  IS_SCREEN_FADED_IN()                               { return invoke<int>(0x0430B50DC8065BD9ull) != 0; }
        inline bool  BEGIN_TAKE_HIGH_QUALITY_PHOTO()                    { return invoke<int>(0x5FE4CB1E5EA4003Full) != 0; }
        inline int   GET_STATUS_OF_TAKE_HIGH_QUALITY_PHOTO()            { return invoke<int>(0xC334E8DAB5C258B3ull); }
        inline bool  SAVE_HIGH_QUALITY_PHOTO(int slot = 0)              { return invoke<int>(0x8949756EA89C6027ull, slot) != 0; }
        inline int   GET_STATUS_OF_SAVE_HIGH_QUALITY_PHOTO()            { return invoke<int>(0x8BF6DC7C2999C13Cull); }
        inline void  FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO()               { invoke<void>(0xC690FFD52BAAB827ull); }
        inline void  STOP_CINEMATIC_CAM_SHAKING(bool immediately = true) { invoke<void>(0xE785627253B5B4E5ull, immediately); }
        inline void  _REACTIVATE_PED_HEADSHOT_EXECUTE_SLOWCAM(Ped ped, bool p1 = true, bool p2 = false)
        {
            invoke<void>(0x11C1E06D679085AEull, ped, p1, p2);
        }
        inline bool  IS_SCREEN_FADED_OUT()                              { return invoke<int>(0x20D007B80AB8D37Full) != 0; }
        inline bool  IS_FIRST_PERSON_AIM_CAM_ACTIVE()                   { return invoke<int>(0xB4913DED09CECB3Aull) != 0; }
        inline void  _SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(float heading, float pitch, float smoothRate = 1.0f)
        {
            invoke<void>(0x9DE5429C2D9AB686ull, heading, pitch, smoothRate);
        }
        inline void  _SET_GAMEPLAY_CAM_WORLD_HEADING(float heading, float pitch = 0.0f, bool p2 = false)
        {
            invoke<void>(0x224E1DBA852E7778ull, heading, pitch, p2);
        }
        inline float GET_GAMEPLAY_CAM_RELATIVE_HEADING()                { return invoke<float>(0xFB7667553B540AC9ull); }
        inline float GET_GAMEPLAY_CAM_RELATIVE_PITCH()                  { return invoke<float>(0x57FC07D866552144ull); }
        inline void  _FORCE_FOLLOW_CAM_DISTANCE_OVERRIDE(int mode)      { invoke<void>(0x45F06CF45EEF51DAull, mode); }
        inline void  _CLEAR_FOLLOW_CAM_DISTANCE_OVERRIDE()              { invoke<void>(0x94C7B901D0D198CDull); }
        inline void  _FORCE_FIRST_PERSON_VIEW_WITH_ANGLES(bool enable, float heading, float pitch)
        {
            invoke<void>(0x85DD325BCE8D9E28ull, enable, heading, pitch);
        }
        inline void  _SET_ALLOW_CUSTOM_VEHICLE_DRIVE_BY_CAM_THIS_UPDATE(bool allow)
        {
            invoke<void>(0x808588301E24E772ull, allow);
        }
    }

    namespace SHAPETEST
    {
        inline int START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(Vec3 start, Vec3 end, int flags, Entity ignore, int p7 = 7)
        {
            return invoke<int>(0x5CE1AA79C886F927ull, start, end, flags, ignore, p7);
        }
        inline int START_SHAPE_TEST_LOS_PROBE(Vec3 start, Vec3 end, int flags, Entity ignore, int options = 3)
        {
            return invoke<int>(0xC22B06F181160A27ull, start, end, flags, ignore, options);
        }
        inline int GET_SHAPE_TEST_RESULT(int handle, int* hit, float* endPos4, float* normal4, Entity* hitEnt, bool filterTypes = true)
        {
            return invoke<int>(0xAEF704E212175383ull, handle, hit, endPos4, normal4, hitEnt, filterTypes);
        }
        inline int START_SHAPE_TEST_SWEPT_SPHERE(Vec3 startPos, Vec3 endPos, float radius, int flags, Entity ignoreEnt, int options = 4)
        {
            return invoke<int>(0xF608CDCF55A4837Cull, startPos, endPos, radius, flags, ignoreEnt, options);
        }
    }

    namespace WORLD
    {
        inline void SET_TIME_SCALE(float scale)                       { invoke<void>(0xAF7AB7A9697D509Full, scale); }
        inline void SET_GRAVITY_LEVEL(int level)                      { invoke<void>(0x469B4D7149A5CD26ull, level); }
        inline void SET_CREATE_RANDOM_COPS(bool toggle)               { invoke<void>(0xFDB2AC92EFD1974Dull, toggle); }
        inline void SET_RANDOM_TRAINS(bool toggle)                    { invoke<void>(0x817D5675EEA93911ull, toggle); }
        inline void SET_RANDOM_BOATS(bool toggle)                     { invoke<void>(0xB1C924780BB2BB92ull, toggle); }
        inline void SET_POLICE_DISPATCH_DISABLED(bool disabled)       { invoke<void>(0xBD98CF676638B3A1ull, disabled); }
        inline void SET_CRIME_REPORTS_DISABLED(bool disabled)         { invoke<void>(0xD41C3E867A5D4652ull, disabled); }
        inline void SUPPRESS_CRIME_REPORTS_THIS_FRAME()               { invoke<void>(0x6BB683296837DCDBull); }
        inline bool GET_IS_LOADING_SCREEN_ACTIVE()                    { return invoke<int>(0x6F9A64F38E2B40A7ull) != 0; }
        inline void SET_PED_DENSITY_MULTIPLIER(float mult)            { invoke<void>(0x20E10293D13ADD21ull, mult); }
        inline void SET_VEHICLE_DENSITY_MULTIPLIER(float mult)        { invoke<void>(0x03D84ECC9F9C8B14ull, mult); }
        inline void SET_PARKED_VEHICLE_DENSITY_CAP(float mult)        { invoke<void>(0xE0650B81A99AC517ull, mult); }
        inline void SET_AMBIENT_VEHICLE_DENSITY_CAP(float mult)       { invoke<void>(0xFA3FF61B2CBDA50Cull, mult); }
        inline void DOOR_SYSTEM_SET_DOOR_STATE(uint64_t doorHash, bool highPriority, uint32_t addMask, uint32_t valBits, uint32_t clearMask)
        {
            invoke<void>(0x395269F19E3F424Eull, doorHash, highPriority, static_cast<int>(addMask), static_cast<int>(valBits), static_cast<int>(clearMask));
        }
        inline void DOOR_SYSTEM_CLEAR_DOOR_STATE(uint64_t doorHash, bool highPriority)
        {
            invoke<void>(0xADC134C21B0AB75Dull, doorHash, highPriority);
        }
        inline bool IS_DOOR_LOCKED(uint64_t doorHash)                 { return invoke<int>(0x3ADEA79DDF95AD81ull, doorHash) != 0; }
        inline bool GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(Vec3 pos, float* outPos4, float* outHeading,
                                                          int nodeType = 1, float zMeasure = 3.0f, float zTol = 0.0f)
        {
            return invoke<int>(0x34DBCCABDC3002B3ull, pos, outPos4, outHeading, nodeType, zMeasure, zTol) != 0;
        }
        inline void SET_FAR_ARTIFICIAL_LIGHTS_DISABLED(bool disabled) { invoke<void>(0x953D811632D7B1D0ull, disabled); }
        inline void ADD_EXPLOSION(Vec3 pos, int type, float dmgScale = 1.0f, bool audible = true, bool invisible = false, float shake = 0.5f)
        {
            invoke<void>(0x6256DACF8290A709ull, pos, type, dmgScale, audible, invisible, shake);
        }
        inline void ADD_OWNED_EXPLOSION(Entity owner, Vec3 pos, int type, float dmgScale = 1.0f, bool audible = true, bool invisible = false, float shake = 0.35f)
        {
            invoke<void>(0x9B2B2FE927B56E85ull, owner, pos, type, dmgScale, audible, invisible, shake);
        }
        inline void REQUEST_COLLISION_AT_COORD(Vec3 pos)              { invoke<void>(0x9D5FCC36F5C8DF0Eull, pos); }
        inline bool GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vec3 pos, float* outZ, float* outNorm4)
        {
            return invoke<int>(0x9CE61954D5D63565ull, pos, outZ, outNorm4) != 0;
        }
        inline int  GET_GROUND_Z_FOR_3D_COORD(Vec3 pos, int flags, float* outZ)
        {
            return invoke<int>(0xE1CEBD1DD4CBAE05ull, pos, flags, outZ);
        }
        inline bool GET_SAFE_COORD_FOR_PED(Vec3 pos, bool onGround, float* outPos4, int flags = 0)
        {
            return invoke<int>(0x75BE663549E37178ull, pos, onGround, outPos4, flags) != 0;
        }
        inline void CLEAR_AREA(Vec3 pos, float radius, uint64_t clearFlags = 0xB5C0583ull)
        {
            invoke<void>(0x15882A4EC477D569ull, pos, radius, clearFlags);
        }
        inline void STOP_FIRE_IN_RANGE(Vec3 pos, float radius)        { invoke<void>(0x42BDE8F724C70DB8ull, pos, radius); }
        inline void REMOVE_DECALS_IN_RANGE(Vec3 pos, float radius)    { invoke<void>(0xFD6FD4BF7921A605ull, pos, radius); }
        inline void REMOVE_PARTICLE_FX_IN_RANGE(Vec3 pos, float radius) { invoke<void>(0x359DC497784A6FA1ull, pos, radius); }
        inline void SET_HD_AREA(Vec3 pos, float radius)               { invoke<void>(0x05CA34B247746FA5ull, pos, radius); }
        inline void CLEAR_HD_AREA()                                   { invoke<void>(0xB1AD8D7227C4DDBCull); }
        inline void SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME()             { invoke<void>(0xB1B1B1967B66B052ull); }
        inline void ACTIVATE_PHYSICS(Entity ent)                      { invoke<void>(0x0F1DF8CF8EFCEE52ull, ent); }
        inline float GET_FRAME_TIME()                                 { return invoke<float>(0xEB31C3C7A18DFDD6ull); }
        inline void  REMOVE_ALL_SHOCKING_EVENTS(bool scriptOnly = false)
        {
            invoke<void>(0xD546F23B2B85E973ull, scriptOnly);
        }
        inline void  INSTANTLY_FILL_PED_POPULATION()                  { invoke<void>(0xF06B837EB8A6338Cull); }
        inline void  INSTANTLY_FILL_VEHICLE_POPULATION()              { invoke<void>(0xCFD94ED0E00FF24Bull); }
        inline void  DELETE_ALL_TRAINS()                              { invoke<void>(0x7A0E80085CEDF5ECull); }
        inline void  DISABLE_AMBIENT_ROAD_POPULATION(bool disableTraffic = true, bool disablePeds = true)
        {
            invoke<void>(0x577DA37A39233D5Cull, disableTraffic, disablePeds);
        }
        inline void  ENABLE_AMBIENT_ROAD_POPULATION()                 { invoke<void>(0x1ADD715E436F420Bull); }
        inline void  DOOR_SYSTEM_SET_OPEN_RATIO(uint64_t doorHash, float ratio, bool requestDoor = false, bool forceUpdate = true)
        {
            invoke<void>(0x63A4C87D28A78ABDull, doorHash, ratio, requestDoor, forceUpdate);
        }
        inline int   ADD_VEG_MODIFIER_SPHERE(Vec3 pos, float radius, int flags, int mask = -1, Entity attachEnt = {})
        {
            return invoke<int>(0xA88BA18B05AF086Dull, pos, radius, flags, mask, attachEnt);
        }
        inline void  REMOVE_VEG_MODIFIER_SPHERE(int* vegHandle, bool defer = false)
        {
            invoke<void>(0xFC04985D630E7C93ull, vegHandle, defer);
        }
        inline void  START_WORLD_FIRE(Vec3 pos)                       { invoke<void>(0x59FEB2B005D13387ull, pos); }
        inline void  ADD_EXPLOSION_WITH_USER_VFX(Vec3 pos, int type, Hash vfxHash, float damageScale, bool isAudible, bool isInvisible, float camShake)
        {
            invoke<void>(0xC5985661AC45DA60ull, pos, type, static_cast<int>(vfxHash), damageScale, isAudible ? 1 : 0, isInvisible, camShake);
        }
        inline int   GET_NUMBER_OF_FIRES_IN_RANGE(Vec3 pos, float radius)
        {
            return invoke<int>(0x0519E1F7069E8439ull, pos, radius);
        }
        inline void  CREATE_MODEL_HIDE(Vec3 pos, float radius, uint64_t modelHash, bool p3 = true, int p4 = 0)
        {
            invoke<void>(0x04C3BBD9F967B74Cull, pos, radius, modelHash, p3, p4);
        }
        inline void  REMOVE_MODEL_HIDE(Vec3 pos, float radius, uint64_t modelHash, bool p3 = false)
        {
            invoke<void>(0x8909DEC5C0C7567Aull, pos, radius, modelHash, p3);
        }
        inline int   ADD_NAVMESH_BLOCKING_OBJECT(Vec3 pos, Vec3 size, float heading, int flags = 7)
        {
            return invoke<int>(0x91AFD0A5032A371Full, pos, size, heading, 0ull, flags);
        }
        inline void  UPDATE_NAVMESH_BLOCKING_OBJECT(int objId, Vec3 pos, Vec3 size, float heading, int flags = 7)
        {
            invoke<void>(0xC0D6F978EF6166C8ull, objId, pos, size, heading, flags);
        }
        inline void  REMOVE_NAVMESH_BLOCKING_OBJECT(int* objId)
        {
            invoke<void>(0x6A6A83F1B9C66587ull, objId);
        }
        inline int   _CREATE_VOLUME_BY_HASH(Hash shapeHash, Vec3 pos, Vec3 rot, Vec3 scale)
        {
            return invoke<int>(0xE5062379AFDFDD05ull, static_cast<int>(shapeHash), pos, rot, scale);
        }
        inline void  DELETE_VOLUME(int vol)
        {
            invoke<void>(0xA3B9C5ACBC079810ull, vol);
        }
        inline int   _ADD_DISPATCH_SPAWN_BLOCKING_AREA(int vol)
        {
            return invoke<int>(0xF7BDEBD95D2A5D9Dull, vol);
        }
        inline void  REMOVE_DISPATCH_SPAWN_BLOCKING_AREA(int handle)
        {
            invoke<void>(0x797223A4B608AE09ull, handle);
        }
        inline void  SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(float mult)
        {
            invoke<void>(0xC729E2B501205689ull, mult);
        }
        inline void  SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(float mult)
        {
            invoke<void>(0x6F1E15F3E06E2BBBull, mult);
        }
        inline void  SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(float mult)
        {
            invoke<void>(0x5E3FC76785AA9EBCull, mult);
        }
        inline void  SET_POP_CONTROL_SPHERE_THIS_FRAME(Vec3 pos, float radius)
        {
            invoke<void>(0xC8DA141170B917D8ull, pos, radius);
        }
        inline void  GET_STREET_NAME_AT_COORD(Vec3 pos, uint32_t* outStreetHash, uint32_t* outCrossingHash)
        {
            invoke<void>(0x4B3E1B3FD14BEF8Dull, pos, outStreetHash, outCrossingHash);
        }
        inline bool  IS_POINT_ON_ROAD(Vec3 pos)
        {
            return invoke<int>(0x03AC94F6EDA40B54ull, pos) != 0;
        }
        inline bool  GET_POSITION_BY_SIDE_OF_ROAD(Vec3 pos, int sideFlags, float* outPos4)
        {
            return invoke<int>(0x737FF61BE90B904Eull, pos, sideFlags, outPos4) != 0;
        }
        inline float GET_APPROX_HEIGHT_FOR_POINT(float x, float y)
        {
            return invoke<float>(0x12754704D63DB404ull, x, y);
        }
        inline float GET_CITY_DENSITY()
        {
            return invoke<float>(0x026AE368712401DAull);
        }
    }

    namespace CLOCK
    {
        inline int  GET_CLOCK_HOURS()                                 { return invoke<int>(0x3D4E6E6637D30DF7ull); }
        inline int  GET_CLOCK_MINUTES()                               { return invoke<int>(0x47DC2440B1E9DDCEull); }
        inline void SET_CLOCK_TIME(int h, int m, int s)               { invoke<void>(0x04D21127C5AD3A60ull, h, m, s, false); }
        inline void ADVANCE_CLOCK_TIME_TO(int h, int m, int s)        { invoke<void>(0x1772F4E2FE7B8AF5ull, h, m, s); }
        inline void PAUSE_CLOCK(bool toggle)                          { invoke<void>(0x6D40C881B2E5A6F3ull, toggle); }
        inline void SET_MILLISECONDS_PER_GAME_MINUTE(int ms)          { invoke<void>(0xB7253097FB1124C7ull, ms); }
        inline void SET_CLOCK_DATE(int day, int month, int year)      { invoke<void>(0xA9D6BE1DFD52CF6Dull, day, month, year); }
        inline void ADD_TO_CLOCK_TIME(int h, int m, int s)            { invoke<void>(0x88FE2CC95483DAE3ull, h, m, s); }
    }

    namespace WEATHER
    {
        inline void SET_WEATHER_TRANSITION(Hash prevType, Hash nextType, float blend, bool lock = true)
        {
            invoke<void>(0x5E2192A205C1C357ull, prevType, nextType, blend, lock);
        }
        inline void SET_WEATHER_LOCK(bool locked)                     { invoke<void>(0x247EEB5028B53208ull, locked); }
        inline void CLEAR_OVERRIDE_WEATHER()                          { invoke<void>(0x9001C33C7F5C670Eull); }
        inline void CLEAR_WEATHER_TYPE_PERSIST()                      { invoke<void>(0xECE1B51627A201A3ull); }
        inline void SET_WIND_SPEED(float speed)                       { invoke<void>(0x23FB56602FF3D27Dull, speed); }
        inline void SET_RAIN(float level)                             { invoke<void>(0xD97CF029E6C203FAull, level); }
        inline void SET_ROAD_WETNESS(float wetness01)                 { invoke<void>(0xA0A82DD5D52BBF6Eull, wetness01); }
        inline void RESET_ROAD_WETNESS()                              { invoke<void>(0xA117AF47CF2C2E11ull); }
        inline void SET_PUDDLES(float puddleLevel)                    { invoke<void>(0x6A9F030D8D984D25ull, puddleLevel); }
        inline void RESET_PUDDLES()                                   { invoke<void>(0x3A56D3FE817FF82Full); }
        inline void DRY_ROADS_AND_PUDDLES_NOW()                       { invoke<void>(0x35DECF1A3B15507Bull); }
        inline void SET_WATER_CALM_ZONE_ENTITY(Entity ent)            { invoke<void>(0x0FFFD09603F21411ull, ent); }
        inline void RESET_WATER_CALM_ZONE()                           { invoke<void>(0x0FFFB09603F21411ull); }
        inline void FORCE_LIGHTNING_FLASH()                           { invoke<void>(0xAEF05F7FC9624A4Dull); }
        inline void FORCE_LIGHTNING_FLASH_AT_COORDS(Vec3 pos)         { invoke<void>(0x2E86A683986BCAC8ull, pos); }
        inline void SET_SEA_LEVEL_OFFSET(float meters)                { invoke<void>(0x0E6AB09603F21411ull, meters); }
        inline void SET_OCEAN_BEAUFORT(int beaufort, bool immediate = true)
        {
            invoke<void>(0x077EC09603F21411ull, beaufort, immediate);
        }
        inline void SET_OCEAN_WAVE_CALM_SCALER(float scaler)          { invoke<void>(0x72311B09CC69CACFull, scaler); }
        inline void WATER_OVERRIDE_SET_STRENGTH(float strength)       { invoke<void>(0x4D39395F74FBE457ull, strength); }
        inline bool GET_WATER_HEIGHT(Vec3 pos, float* outZ)           { return invoke<int>(0xD77EC09603574DC0ull, pos, outZ) != 0; }
        inline bool GET_WATER_HEIGHT_NO_WAVES(Vec3 pos, float* outZ)  { return invoke<int>(0x5D9D3FC0230C96F5ull, pos, outZ) != 0; }
        inline void SET_RANDOM_WEATHER_TYPE(bool onlyValid = true)    { invoke<void>(0x1354C38D91A58041ull, onlyValid); }
        inline void SET_WEATHER_TYPE(Hash weatherHash, bool instant = false, bool persist = true,
                                     bool useTransition = true, float transitionSec = 8.0f,
                                     bool clearOverride = false, bool dryRoads = false)
        {
            invoke<void>(0x01F6A4A5A6E8B0E5ull, static_cast<int>(weatherHash), instant, persist, useTransition, transitionSec, clearOverride, dryRoads);
        }
        inline void  GET_CURR_WEATHER_STATE(Hash* w1, Hash* w2, float* blend)
        {
            invoke<void>(0xCBD0EB0DF539864Dull, w1, w2, blend);
        }
        inline float GET_WIND_SPEED()                                 { return invoke<float>(0xFBEEAF5B004818B1ull); }
        inline float GET_RAIN_LEVEL()                                 { return invoke<float>(0x3ECFDDB46CE4A0B3ull); }
    }

    namespace MAP
    {
        constexpr uint32_t kFowLayer = 0x36548962u;
        inline bool IS_WAYPOINT_ACTIVE()                              { return invoke<int>(0x3954A11BDFD4E440ull) != 0; }
        inline Vec3 GET_WAYPOINT_COORDS()                             { return invoke<Vec3>(0x3C0878C4D64CF2F8ull); }
        inline void SET_WAYPOINT_OFF()                                { invoke<void>(0xFDF2CBC60573BE17ull); }
        inline void SET_MINIMAP_FOW_REVEAL_COORDINATE(Vec3 pos, Hash layer = kFowLayer)
        {
            invoke<void>(0xA99134918CCB7BFDull, pos, layer);
        }
        inline bool IS_MINIMAP_FOW_REVEALED(Vec3 pos, Hash layer = kFowLayer)
        {
            return invoke<int>(0x7F9AA9034D23A7FBull, pos, layer) != 0;
        }
        inline void RESET_MINIMAP_FOW(Hash layer = kFowLayer)         { invoke<void>(0x9388A28D14C34CC7ull, layer); }
        inline void SET_MINIMAP_FOW_SHOULD_UPDATE(bool enable, Hash layer = kFowLayer)
        {
            invoke<void>(0x0815AC2C9CD55EF4ull, enable, layer);
        }
        inline bool GET_GPS_BLIP_ROUTE_FOUND()                        { return invoke<int>(0x41605FF979625534ull) != 0; }
        inline int  GET_GPS_BLIP_ROUTE_LENGTH()                       { return invoke<int>(0x0A37557A444BA3C3ull); }
        inline void UNLOCK_MINIMAP_ANGLE()                            { invoke<void>(0xE8643D5FAC8C2171ull); }
        inline void _SET_NEW_WAYPOINT(float x, float y, float z = 0.0f, int flags = 0)
        {
            invoke<void>(0x43D5F41AED047FF0ull, x, y, z, flags);
        }
        inline void _SET_PAUSEMAP_COORDS_WITH_RADIUS(Vec3 pos, float radius, bool clearInterior = false)
        {
            invoke<void>(0xB8D738A41F77B3E7ull, pos, radius, clearInterior);
        }
        inline void _CLEAR_PAUSEMAP_COORDS()                          { invoke<void>(0xBFD357D58360B320ull); }
        inline void _SET_PAUSEMAP_ZOOM_LOCK(bool locked)              { invoke<void>(0x93987664031AED3Full, locked); }
        inline void _SET_MINIMAP_ZOOM_OVERRIDE(bool enabled)          { invoke<void>(0xA1EA197B49682366ull, enabled); }
        inline void _SET_MINIMAP_ALTIMETER_HIDE(bool hide)            { invoke<void>(0x1B95E258670B3C14ull, hide); }
    }

    namespace AUDIO
    {
        struct alignas(8) RadioTuneReq
        {
            uint64_t header;
            int32_t  priority;
            uint32_t stationHash;
            uint32_t radioSetHash;
            uint32_t defaultStationHash;
            uint32_t emitterHash;
            uint32_t powerCmd;
            uint32_t auxPowerCmd;
            int32_t  field1C;
            int32_t  field20;
            uint8_t  flags[6];
            uint8_t  pad[6];
        };

        inline RadioTuneReq MakeRadioTuneReq(Hash stationHash, uint32_t powerCmd = 1u)
        {
            RadioTuneReq r{};
            r.priority    = 8;
            r.stationHash = stationHash;
            r.powerCmd    = powerCmd;
            r.auxPowerCmd = powerCmd;
            r.field1C     = -1;
            r.field20     = -1;
            r.flags[0]    = 1;
            r.flags[3]    = 1;
            r.flags[4]    = 1;
            r.flags[5]    = 1;
            return r;
        }

        inline void  SKIP_RADIO_FORWARD()                             { invoke<void>(0x71D163DA92244226ull); }
        inline void  SET_RADIO_ON(bool force = true)                  { invoke<void>(0x5F757FE3CEA9DC72ull, force); }
        inline void  SET_RADIO_OFF(bool force = true)                 { invoke<void>(0xCCF4C8D984F88D22ull, force); }
        inline void  SET_PED_MOBILE_RADIO(Ped ped, bool enabled)      { invoke<void>(0x04D0F85B323D4C0Bull, ped, enabled); }
        inline int   GET_PLAYER_RADIO_STATION_INDEX()                 { return invoke<int>(0x3F95236C1750883Bull); }
        inline Hash  GET_STATION_NAME(int idx)                        { return static_cast<Hash>(invoke<int>(0xFB9357464D7135EAull, idx)); }
        inline Hash  GET_PLAYER_RADIO_STATION()                       { return static_cast<Hash>(invoke<int>(0x0329D4DB2FC4C2D5ull)); }
        inline bool  IS_RADIO_ACTIVE(bool rawFlag = false)            { return invoke<int>(0x53342055DCF38688ull, rawFlag) != 0; }
        inline bool  TUNE_PLAYER_RADIO(Hash stationHash, uint32_t powerCmd = 1u)
        {
            RadioTuneReq req = MakeRadioTuneReq(stationHash, powerCmd);
            return invoke<int>(0x9D27516D9F8BE4F7ull, &req) != 0;
        }
        inline bool  TUNE_ENTITY_RADIO(Entity ent, Hash stationHash, uint32_t powerCmd = 1u)
        {
            RadioTuneReq req = MakeRadioTuneReq(stationHash, powerCmd);
            return invoke<int>(0x334FA1E99A0A0520ull, ent, &req) != 0;
        }
        inline bool  ADVANCE_STATION(Hash stationHash, float seconds) { return invoke<int>(0x26B0B99597630CA0ull, stationHash, seconds) != 0; }
        inline void  FREEZE_RADIO_STATION(Hash stationHash)           { invoke<void>(0xEC7A2C2F79854901ull, stationHash); }
        inline void  UNFREEZE_STATION(Hash stationHash)               { invoke<void>(0xC84DC8F4AF232CC2ull, stationHash); }
        inline Hash  GET_RADIO_TRACK_LABEL_HASH(Hash stationHash)     { return static_cast<Hash>(invoke<int>(0x82C12348BE8EF532ull, stationHash)); }
        inline void  SET_SIREN_WITH_NO_DRIVER(Vehicle veh, bool toggle) { invoke<void>(0x4691430DE010F97Cull, veh, toggle); }
        inline void  SET_HORN_ENABLED(Vehicle veh, bool toggle)       { invoke<void>(0xF7A6B2F189297C3Eull, veh, toggle); }
        inline void  ENABLE_STALL_WARNING_SOUNDS(Vehicle veh, bool enable) { invoke<void>(0x9808304D3EA6F829ull, veh, enable); }
        inline void  CANCEL_ALL_POLICE_REPORTS()                      { invoke<void>(0x898F4E904B06F050ull); }
        inline void  ACTIVATE_AUDIO_SLOWMO_MODE(Hash modeHash)        { invoke<void>(0x45D148872FEFFA2Dull, static_cast<int>(modeHash)); }
        inline void  DEACTIVATE_AUDIO_SLOWMO_MODE(Hash modeHash)      { invoke<void>(0x4CD9D3A92239CA2Aull, static_cast<int>(modeHash)); }
        inline bool  TRIGGER_MUSIC_EVENT_WITH_HASH(Hash eventHash)    { return invoke<int>(0x4B2BD70BFA29E6A0ull, static_cast<int>(eventHash)) != 0; }
        inline bool  AUDIO_IS_MUSIC_PLAYING()                         { return invoke<int>(0xB01105C17BA003C5ull) != 0; }
        inline bool  TURN_ENTITY_RADIO_ON(Entity ent, bool force = true) { return invoke<int>(0x31B01D2DA84EFE7Bull, ent, force) != 0; }
        inline bool  TURN_ENTITY_RADIO_OFF(Entity ent, bool force = true) { return invoke<int>(0xE762788D92177600ull, ent, force) != 0; }
        inline float GET_TRACK_DURATION(Hash stationHash)             { return invoke<float>(0xBD161DCEA2827A85ull, stationHash); }
        inline float GET_TRACK_ELAPSED(Hash stationHash)              { return invoke<float>(0x9F04FC8DDB7DC4CAull, stationHash); }
        inline float GET_TRACK_REMAINING(Hash stationHash)            { return invoke<float>(0xC5B48E0FBDE625BFull, stationHash); }
        inline void  SET_POLICE_SCANNER_ENABLED(bool enabled)         { invoke<void>(0x363CA2A4A1B8B6E3ull, enabled); }
        inline void  SET_ENTITY_RADIO_GAIN(Entity ent, float gain, bool force = true)
        {
            invoke<void>(0x3ABE57D595F9AD3Full, ent, gain, force);
        }
        inline void  UNLOCK_RADIO_STATION(Hash stationHash)
        {
            invoke<void>(0xEE3CB3E2D33ED8E3ull, static_cast<int>(stationHash));
        }
        inline bool  SEEK_RADIO_STATION_TRACK(Hash stationHash, float seconds)
        {
            return invoke<int>(0xB5F36A8274590B89ull, static_cast<int>(stationHash), seconds) != 0;
        }
        inline void  STOP_CURRENT_PLAYING_SPEECH(Ped ped, int p1 = 0) { invoke<void>(0x907E26F2862D0F19ull, ped, p1); }
        inline void  _STOP_ALL_SCRIPTED_CONVERSATIONS(bool thisScriptOnly = false, bool stopImmediately = true, bool p2 = false)
        {
            invoke<void>(0x4877AC4CC9AA6EB7ull, thisScriptOnly, stopImmediately, p2);
        }
        inline void  STOP_PED_SPEAKING(Ped ped, bool disable)         { invoke<void>(0xAADF1C2C629B28BFull, ped, disable); }
        inline void  SET_AMBIENT_VOICE_NAME(Ped ped, Hash voiceHash)  { invoke<void>(0x86D46EAE7127A875ull, ped, static_cast<int>(voiceHash)); }
        inline bool  PREPARE_MUSIC_EVENT(Hash eventHash)              { return invoke<int>(0x572591FA22E2583Cull, static_cast<int>(eventHash)) != 0; }
        inline bool  CANCEL_MUSIC_EVENT(Hash eventHash)               { return invoke<int>(0x07A9CA3BC0D587C8ull, static_cast<int>(eventHash)) != 0; }
        inline int   GET_MUSIC_PLAYTIME()                             { return invoke<int>(0x3BEBAF84185F2DC2ull); }
        inline void  SET_AUDIO_FLAG(int flagId, bool toggle)          { invoke<void>(0x0B980F3A6C922340ull, flagId, toggle); }
        struct alignas(8) AmbientSpeechParams
        {
            uint64_t header;
            uint64_t speechStrObj;
            uint32_t speechNameHash;
            uint32_t voiceNameHash;
            int32_t  variation;
            uint32_t speechParamsHash;
            int32_t  priority;
            int32_t  field1C;
            int32_t  field20;
            uint32_t listenerLo0;
            uint32_t listenerLo1;
            uint32_t listenerHi0;
            uint32_t listenerHi1;
            uint8_t  flags[12];
            int32_t  field40;
            uint32_t field44;
        };
        inline void  PLAY_POLICE_SCANNER_PLAYER_REPORT()              { invoke<void>(0x5F6457FA0A39DB7Full); }
        inline bool  PLAY_POLICE_SCANNER_VEHICLE_REPORT(Ped ped, bool priority = true)
        {
            return invoke<int>(0x30378601D0006082ull, ped, priority) != 0;
        }
        inline bool  PLAY_POLICE_SCANNER_COORD_REPORT(Vec3 pos)       { return invoke<int>(0x6BB578E4FC89D874ull, pos) != 0; }
        inline void  PLAY_SCANNER_DISPATCH_CHIRP()                    { invoke<void>(0x6E1B592683AFCE7Dull); }
        inline void  SET_VEHICLE_CONVERSATIONS_PERSIST(bool persist, bool p1 = true, bool p2 = true)
        {
            invoke<void>(0x13832A0BA744C884ull, persist, p1, p2);
        }
        inline void  SET_IS_SCRIPTED_SPEECH_DISABLED(Ped ped, bool disabled)
        {
            invoke<void>(0x1CEEAF1D4D21C514ull, ped, disabled ? 1 : 0);
        }
        inline bool  PLAY_PED_AMBIENT_SPEECH_NATIVE(Ped ped, const AmbientSpeechParams* params)
        {
            return invoke<int>(0xD72BDB9D71FB0122ull, ped, params) != 0;
        }
        inline void  STOP_CURRENT_PLAYING_AMBIENT_SPEECH(Ped ped, int p1 = 0)
        {
            invoke<void>(0x90F124F047413F35ull, ped, p1);
        }
        inline bool  DOES_PLAYER_VEH_HAVE_RADIO()                     { return invoke<int>(0x0045375EEF69681Dull) != 0; }
    }

    namespace TXD
    {

        constexpr uint64_t kTxdBlip           = 0x735E1F0B9E61F6ADull;
        constexpr uint64_t kTxdControlsCore   = 0x75C5206AEF67001Bull;
        constexpr uint64_t kTxdHud            = 0xF8BC25F8571FC0C1ull;

        constexpr uint32_t kBlipHeart         = 0x030615B8u;
        constexpr uint32_t kBlipWaypoint      = 0x9D9CBBA2u;
        constexpr uint32_t kBlipPistol        = 0xEF7FA428u;
        constexpr uint32_t kBlipCar           = 0x682549AAu;
        constexpr uint32_t kBlipSportsCar     = 0xA23926B0u;
        constexpr uint32_t kBlipUmbrella      = 0x6F6326BBu;
        constexpr uint32_t kBlipClock         = 0xFCB21626u;
        constexpr uint32_t kBlipMusic         = 0x38508032u;
        constexpr uint32_t kBlipToolbox       = 0x4C61354Bu;
        constexpr uint32_t kBlipWantedStar    = 0x17CE5DE0u;
        constexpr uint32_t kBlipSafehouse     = 0xFA79D23Fu;
        constexpr uint32_t kBlipPayNSpray     = 0x40523E2Eu;
        constexpr uint32_t kBlipWater         = 0x00CDC49Au;
        constexpr uint32_t kBlipTarget        = 0x4622D62Cu;
        constexpr uint32_t kBlipChest         = 0xB1CF5B6Cu;
        constexpr uint32_t kBlipCollectible   = 0x297869FBu;
        constexpr uint32_t kBlipBoat          = 0x525CC367u;
        constexpr uint32_t kBlipGunStore      = 0x1B10D40Cu;

        inline bool DOES_STREAMED_TXD_EXIST(uint64_t txdHash)          { return invoke<int>(0x883D2D2F45FE9C4Dull, txdHash) != 0; }
        inline void REQUEST_STREAMED_TXD(uint64_t txdHash, bool p1 = true) { invoke<void>(0x4B9BA7B224E42F80ull, txdHash, p1); }
        inline bool HAS_STREAMED_TXD_LOADED(uint64_t txdHash)          { return invoke<int>(0xEAF6001B418DA6E2ull, txdHash) != 0; }
        inline void SET_STREAMED_TXD_AS_NO_LONGER_NEEDED(uint64_t txdHash) { invoke<void>(0x089D534D7DCD0C82ull, txdHash); }
        inline bool IS_TEXTURE_IN_DICT(uint64_t txdHash, uint32_t texHash) { return invoke<int>(0x42128CC45D5AE796ull, txdHash, texHash) != 0; }
    }

    namespace STREAMING
    {
        inline bool DOES_ANIM_DICT_EXIST(Hash dictHash)               { return invoke<int>(0xF280EAF2AC80BB34ull, dictHash) != 0; }
        inline void REQUEST_ANIM_DICT(Hash dictHash)                  { invoke<void>(0xCDE06B4B579D5D52ull, dictHash); }
        inline bool HAS_ANIM_DICT_LOADED(Hash dictHash)               { return invoke<int>(0xFF64BF35D8009017ull, dictHash) != 0; }
        inline void REMOVE_ANIM_DICT(Hash dictHash)                   { invoke<void>(0xAC5CC2B9B89CEBAFull, dictHash); }
        inline void SET_FOCUS_POS_AND_VEL(Vec3 pos, Vec3 vel)         { invoke<void>(0x99BABF1DDA091077ull, pos, vel); }
        inline void CLEAR_FOCUS()                                     { invoke<void>(0x1B6C104179335083ull); }
        inline bool IS_PLAYER_SWITCH_IN_PROGRESS()                    { return invoke<int>(0xAD6886E212DF34E0ull) != 0; }
        inline int  GET_NUMBER_OF_STREAMING_REQUESTS()                { return invoke<int>(0x5E5F5D677AF55278ull); }
    }

    namespace GRAPHICS
    {
        inline void  GET_SCREEN_RESOLUTION(int* w, int* h)            { invoke<void>(0xB7AE79EB148BBA50ull, w, h); }
        inline float GET_ASPECT_RATIO()                               { return invoke<float>(0xF9F0FE6C20641BA6ull); }
        inline void  SET_NIGHTVISION(bool enabled)                    { invoke<void>(0x2F40D851A5AE175Eull, enabled); }
        inline bool  GET_USINGNIGHTVISION()                           { return invoke<int>(0x52ABE06D336CE110ull) != 0; }
        inline void  SET_ENTITY_MASK_ENABLED(bool enabled)            { invoke<void>(0xC9A1158E603136A2ull, enabled); }
        inline void  ENABLE_ENTITYMASK()                              { invoke<void>(0x85AB03EB0552DC21ull); }
        inline void  DISABLE_ENTITYMASK()                             { invoke<void>(0x5C23C2F2A366875Dull); }
        inline void  REMOVE_ENTITY_FROM_ENTITY_MASK(Entity ent)       { invoke<void>(0x800ACB87A9587917ull, ent); }
        inline void  SET_ENTITY_MASK_LAYER(Entity ent, int layer)     { invoke<void>(0xEACAFCDC3907E032ull, ent, layer); }
        inline void  SET_ENTITY_MASK_LAYER_VALUE(Entity ent, int layer, float val)
        {
            invoke<void>(0xCAC3F6CA6A721426ull, ent, layer, val);
        }
        inline void  SET_ENTITY_MASK_GLOW_PARAMS(float f0, float f1, float f2, float f3, float f4)
        {
            invoke<void>(0xF710FD0F34B47934ull, f0, f1, f2, f3, f4);
        }
        inline void  RESET_ENTITY_MASK_GLOW_PARAMS()                  { invoke<void>(0x453A5B27FB788D81ull); }
        inline void  ANIMPOSTFX_PLAY(Hash stackHash, int durationMs = 0)
        {
            invoke<void>(0x5EB9148687FC9B77ull, stackHash, durationMs);
        }
        inline void  ANIMPOSTFX_STOP(Hash stackHash)                  { invoke<void>(0x0A91EC79125A3413ull, stackHash); }
        inline void  ANIMPOSTFX_STOP_ALL()                            { invoke<void>(0xB39B02DE99A9F5F2ull); }
        inline void  _ANIMPOSTFX_SET_STRENGTH(Hash stackHash, float str)
        {
            invoke<void>(0xA4D48DB9354B22D2ull, static_cast<int>(stackHash), str);
        }
        inline void  WASH_DECALS_FROM_VEHICLE(Vehicle veh, float rate = 1.0f) { invoke<void>(0x4DBA312A4981EA48ull, veh, rate); }
        inline void  SET_TIMECYCLE_MODIFIER(Hash modifierHash)        { invoke<void>(0xDF6B189FEBC2F881ull, modifierHash); }
        inline void  SET_TIMECYCLE_MODIFIER_STRENGTH(float strength)  { invoke<void>(0x3AB3C0C80248B363ull, strength); }
        inline void  SET_TRANSITION_TIMECYCLE_MODIFIER(Hash modifierHash, float seconds)
        {
            invoke<void>(0x0B7E27F3006D85F6ull, static_cast<int>(modifierHash), seconds);
        }
        inline void  SET_TRANSITION_OUT_OF_TIMECYCLE_MODIFIER(float seconds)
        {
            invoke<void>(0xDF26AA2B44938F80ull, seconds);
        }
        inline void  CLEAR_TIMECYCLE_MODIFIER()                       { invoke<void>(0x29CB6E04F1C0B50Dull); }
        inline void  DRAW_LIGHT_WITH_RANGE(Vec3 pos, int r, int g, int b, float range, float intensity)
        {
            invoke<void>(0xF206D80B2D261FB3ull, pos, r, g, b, range, intensity);
        }
        inline bool  GET_SCREEN_COORD_FROM_WORLD_COORD(Vec3 worldPos, float* sx, float* sy)
        {
            return invoke<int>(0x3374F13934AF2850ull, worldPos, sx, sy) != 0;
        }
        inline void  SET_SCRIPT_GFX_DRAW_ORDER(int order)             { invoke<void>(0xE374C7EB303387C6ull, order); }
        inline void  DRAW_RECT_RT(int rtSlot, float x, float y, float w, float h, float heading, int r, int g, int b, int a)
        {
            invoke<void>(0xC55C0C33D58CEC75ull, rtSlot, x, y, w, h, heading, r, g, b, a);
        }
        inline void  DRAW_SPRITE_UV(uint64_t txdHash, uint32_t texHash, float x, float y, float w, float h,
                                    float heading, int r, int g, int b, int a,
                                    float u1 = 0.0f, float v1 = 0.0f, float u2 = 1.0f, float v2 = 1.0f)
        {
            invoke<void>(0x9F47B86CD5A28148ull, txdHash, texHash, x, y, w, h, heading, r, g, b, a, u1, v1, u2, v2);
        }
        inline void  _SET_TIMECYCLE_FADED_MODIFIER(Hash modifierHash, int slotId, float strength01)
        {
            invoke<void>(0x547E6D1C1BBD6D88ull, static_cast<int>(modifierHash), slotId, strength01);
        }
        inline bool  GET_USINGSEETHROUGH()                            { return invoke<int>(0x0B15CA92A2856813ull) != 0; }
        inline void  START_PETROL_TRAIL_DECALS(int decalType, float width)
        {
            invoke<void>(0xAFB0FFCEB90DB929ull, decalType, width);
        }
        inline void  ADD_PETROL_TRAIL_DECAL_INFO(Vec3 pos, float width)
        {
            invoke<void>(0x2FC2D1758CCAB049ull, pos, width);
        }
        inline void  END_PETROL_TRAIL_DECALS()                        { invoke<void>(0x6CC0C4A9F1ED9551ull); }
        inline void  BUSYSPINNER_OFF()                                { invoke<void>(0xF157B2F9A70BBE46ull); }
        inline void  SET_PARTICLE_FX_BULLET_IMPACT_SCALE(float scale) { invoke<void>(0xF0738B2F5AC37282ull, scale); }
        inline void  SET_PARTICLE_FX_OVERRIDE(Hash oldFx, Hash newFx)
        {
            invoke<void>(0x6163816A418EE5E9ull, static_cast<int>(oldFx), static_cast<int>(newFx));
        }
        inline void  RESET_PARTICLE_FX_OVERRIDE(Hash oldFx)
        {
            invoke<void>(0x0818D210D8B4C254ull, static_cast<int>(oldFx));
        }
        inline void  _ADD_BLOOD_POOLS_FOR_PED_WITH_PARAMS(Ped ped, float size, float spread, float depth, int flags = 0)
        {
            invoke<void>(0x9105B6B43CB611E1ull, ped, size, spread, depth, flags);
        }
        inline int   GET_TIMECYCLE_MODIFIER_INDEX()                   { return invoke<int>(0x6C1D4C2C58FAC6BDull); }
        inline void  _ANIMPOSTFX_SET_POTENCY(Hash fxHash, int channel, float potency)
        {
            invoke<void>(0xE923AD9F068D0F54ull, static_cast<int>(fxHash), channel, potency);
        }
    }

    namespace PAD
    {
        inline void  DISABLE_ALL_CONTROL_ACTIONS(int group)           { invoke<void>(0xEF835089D65467A5ull, group); }
        inline void  DISABLE_CONTROL_ACTION(int group, Hash actionHash, bool disableRelated = true)
        {
            invoke<void>(0xF863094301664992ull, group, static_cast<int>(actionHash), disableRelated);
        }
        inline void  SET_INPUT_EXCLUSIVE(int group, Hash actionHash)
        {
            invoke<void>(0x11D6124E121B891Aull, group, static_cast<int>(actionHash));
        }
        inline bool  SET_CONTROL_VALUE_NEXT_FRAME(int group, Hash actionHash, float value)
        {
            return invoke<int>(0x045C4FA1175DA798ull, group, static_cast<int>(actionHash), value) != 0;
        }
        inline bool  IS_CONTROL_JUST_PRESSED(int group, Hash action)  { return invoke<int>(0xE224B6D0A7FBE8EFull, group, action) != 0; }
        inline bool  IS_CONTROL_PRESSED(int group, Hash action)       { return invoke<int>(0x6A8DA5B50C5DE432ull, group, action) != 0; }
        inline int   GET_CONTROL_VALUE(int group, Hash actionHash)    { return invoke<int>(0x9792D3D826A18617ull, group, actionHash); }
        inline float GET_CONTROL_NORMAL(int group, Hash actionHash)   { return invoke<float>(0xACD84A9C13C36472ull, group, actionHash); }
        inline float GET_CONTROL_UNBOUND_NORMAL(int group, Hash actionHash)
        {
            return invoke<float>(0x13ADF63AA47B2F63ull, group, actionHash);
        }
        inline bool  IS_CONTROL_JUST_RELEASED(int group, Hash actionHash)
        {
            return invoke<int>(0x62C7BE19AF06BFDAull, group, actionHash) != 0;
        }
        inline bool  IS_CONTROL_RELEASED(int group, Hash actionHash)
        {
            return invoke<int>(0x0C7788229B711C18ull, group, actionHash) != 0;
        }
        inline void  ENABLE_CONTROL_ACTION(int group, Hash actionHash)
        {
            invoke<void>(0xA29B3EAACAEDDFDAull, group, actionHash);
        }
        inline void  STOP_CONTROL_SHAKE(int group = 0)
        {
            invoke<void>(0xA1732372C73E95CFull, group);
        }
        inline void  SET_CONTROL_SHAKE(int group, int durationMs, int frequency)
        {
            invoke<void>(0xECA72F2AB74C7793ull, group, durationMs, frequency);
        }
    }

    namespace INTERIOR
    {
        inline int      GET_INTERIOR_FROM_ENTITY(Entity ent)          { return invoke<int>(0xA89B909E4BE89767ull, ent); }
        inline int      GET_INTERIOR_AT_COORDS(Vec3 pos)              { return invoke<int>(0xA3B96F8F322C9361ull, pos); }
        inline bool     IS_VALID_INTERIOR(int interiorId)             { return invoke<int>(0xA6086093FE83E4CEull, interiorId) != 0; }
        inline uint32_t GET_ROOM_KEY_FROM_ENTITY(Entity ent)          { return static_cast<uint32_t>(invoke<int>(0x14AD5039F891B91Full, ent)); }
        inline void     FORCE_ROOM_FOR_ENTITY(Entity ent, int interiorId)
        {
            invoke<void>(0xB36896BA43D65676ull, ent, interiorId);
        }
        inline void     CLEAR_ROOM_FOR_ENTITY(Entity ent)             { invoke<void>(0x4035EC575E89D2A4ull, ent); }
        inline void     RETAIN_ENTITY_IN_INTERIOR(Entity ent, int interiorId)
        {
            invoke<void>(0xA0E940A3A429E98Cull, ent, interiorId);
        }
        inline bool     IS_COLLISION_MARKED_OUTSIDE(Entity ent)       { return invoke<int>(0xAE81DA4D0D6EC694ull, ent) != 0; }
    }

    namespace HUD
    {
        inline void SHUTDOWN_LOADING_SCREEN()                         { invoke<void>(0x7779252003E86281ull); }
        inline bool SHOULD_USE_24_HOUR_CLOCK()                        { return invoke<int>(0xCBA0BB22FE8830DFull) != 0; }
        inline bool SHOULD_USE_METRIC_MEASUREMENTS()                  { return invoke<int>(0x45ADEEF5A743238Aull) != 0; }
        inline void ENABLE_MOVIE_SUBTITLES(bool enabled)              { invoke<void>(0xCBF612621AD6D7E4ull, enabled); }
        inline bool _CLOSE_ALL_UIAPPS()                               { return invoke<int>(0xDCF3A5ED52848F08ull) != 0; }
        inline void _UILOG_CLEAR_CACHED_OBJECTIVE()                   { invoke<void>(0xD884BE07200F2BE8ull); }
        inline void _UILOG_PRINT_CACHED_OBJECTIVE(int p0 = 0)         { invoke<void>(0x2138E9FF1666FAADull, p0); }
        inline bool BUSYSPINNER_IS_ON()                               { return invoke<int>(0x209EC5DE7DC4084Eull) != 0; }
        inline void _SET_SHOW_INFO_CARD(Player playerIndex, bool show)
        {
            invoke<void>(0x4C0C8FDC23977D64ull, playerIndex, show);
        }
    }
}
