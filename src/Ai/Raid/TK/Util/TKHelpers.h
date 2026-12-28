/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TKHELPERS_H
#define PLAYERBOTS_TKHELPERS_H

#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include <array>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

class Creature;
class Item;
class Player;
class Unit;

namespace TkHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from the_eye.h, matching DungeonEncounter.dbc's encounterIndex.
enum class TkBosses : uint32
{
    DATA_ALAR                       = 0,
    DATA_VOID_REAVER                = 1,
    DATA_HIGH_ASTROMANCER_SOLARIAN  = 2,
    DATA_KAELTHAS_SUNSTRIDER        = 3,
};

enum class TkSpells : uint32
{
    // Crimson Hand Centurion
    SPELL_ARCANE_FLURRY             = 37268,

    // Bloodwarder Marshal
    SPELL_MARSHAL_WHIRLWIND         = 36132,

    // Al'ar
    SPELL_MODEL_INVISIBILITY        = 24401, // "Test Pet Passive" (what AC uses to hide a model)
    SPELL_REBIRTH_PHASE2            = 34342,
    SPELL_REBIRTH_DIVE              = 35369,
    SPELL_MELT_ARMOR                = 35410,

    // Void Reaver
    SPELL_ARCANE_ORB                = 34172,

    // High Astromancer Solarian
    SPELL_SOLARIAN_TRANSFORM        = 39117,
    SPELL_WRATH_OF_THE_ASTROMANCER  = 42783,

    // Kael'thas Sunstrider
    SPELL_PERMANENT_FEIGN_DEATH     = 29266,
    SPELL_EMBER_BLAST               = 34341, // For Phoenixes. Al'ar has this same aura.
    SPELL_GRAVITY_LAPSE             = 35941, // Kael's cast
    SPELL_SPEED_INFUSION            = 36479, // Warp Slicer and Devastation
    SPELL_MENTAL_PROTECTION_FIELD   = 36480, // Staff of Disintegration
    SPELL_ARCANE_BARRIER            = 36481, // Phaseshift Bulwark
    SPELL_FLAME_STRIKE_COUNTDOWN    = 36730, // On the marker for the 5s before the blast
    SPELL_KAELTHAS_MIND_CONTROL     = 36797,
    SPELL_SHOCK_BARRIER             = 36815,
    SPELL_PYROBLAST                 = 36819,
    SPELL_GRAVITY_LAPSE_AURA        = 39432, // The 30s flight aura on each player

    // Death Knight
    SPELL_BLOOD_STRIKE_RANK_1       = 45902,

    // Hunter
    SPELL_WING_CLIP                 = 2974,
    SPELL_FEIGN_DEATH               = 5384,

    // Mage
    SPELL_ICE_BLOCK                 = 45438,

    // Paladin
    SPELL_DIVINE_SHIELD             = 642,

    // Priest
    SPELL_FADE                      = 586,

    // Rogue
    SPELL_SHIV                      = 5938,

    // Shaman
    SPELL_TREMOR_TOTEM              = 8143,
    SPELL_STORMSTRIKE               = 17364,
    SPELL_SPIRIT_WALK               = 58875,
    SPELL_LAVA_LASH                 = 60103,

    // Warlock
    SPELL_SOULSHATTER               = 29858,

    // Warrior
    SPELL_SUNDER_ARMOR              = 7386,
};

enum class TkNpcs : uint32
{
    // Trash
    NPC_BLOODWARDER_MARSHAL         = 20035,
    NPC_CRIMSON_HAND_CENTURION      = 20048,

    // Al'ar
    NPC_EMBER_OF_ALAR               = 19551,
    NPC_FLAME_PATCH                 = 20602,

    // High Astromancer Solarian
    NPC_SOLARIUM_PRIEST             = 18806,

    // Kael'thas Sunstrider
    NPC_KAELTHAS_SUNSTRIDER         = 19622,
    NPC_LORD_SANGUINAR              = 20060,
    NPC_GRAND_ASTROMANCER_CAPERNIAN = 20062,
    NPC_MASTER_ENGINEER_TELONICUS   = 20063,
    NPC_THALADRED_THE_DARKENER      = 20064,
    NPC_NETHERSTRAND_LONGBOW        = 21268,
    NPC_DEVASTATION                 = 21269,
    NPC_COSMIC_INFUSER              = 21270,
    NPC_INFINITY_BLADES             = 21271,
    NPC_WARP_SLICER                 = 21272,
    NPC_PHASESHIFT_BULWARK          = 21273,
    NPC_STAFF_OF_DISINTEGRATION     = 21274,
    NPC_NETHER_VAPOR                = 21002,
    NPC_PHOENIX                     = 21362,
    NPC_PHOENIX_EGG                 = 21364,
    NPC_FLAME_STRIKE_TRIGGER        = 21369,
};

enum class TkItems : uint32
{
    // Kael'thas Sunstrider
    ITEM_WARP_SLICER                = 30311,
    ITEM_INFINITY_BLADE             = 30312,
    ITEM_STAFF_OF_DISINTEGRATION    = 30313,
    ITEM_PHASESHIFT_BULWARK         = 30314,
    ITEM_DEVASTATION                = 30316,
    ITEM_COSMIC_INFUSER             = 30317,
    ITEM_NETHERSTRAND_LONGBOW       = 30318,
    ITEM_NETHER_SPIKES              = 30319,
};

// Shared

inline constexpr uint32 TK_CACHE_INTERVAL_MS = 200;
inline constexpr float TK_ARRIVAL_DISTANCE = 2.0f;

Unit* GetTkBoss(Player* bot, TkBosses boss);
std::vector<Unit*> GetTkAdds(PlayerbotAI* botAI, TkNpcs npc);
std::pair<Unit*, Unit*> GetTargetUnitPair(PlayerbotAI* botAI, TkNpcs npc);
float GetChaseStopDistance(Player* bot, Unit* chaser);
Player* GetNearestNonTankPlayerInRadius(Player* bot, float radius);
bool IsTkFearCasterActive(Player* bot);

// Trash

// Bloodwarder Marshal's Whirlwind (36132) lasts 6s. Once a second, it hits everybody within 8 yd
// of the marshal, center to center, for weapon damage.
inline constexpr float MARSHAL_WHIRLWIND_HAZARD_RADIUS = 8.0f;
// The padding is greater than usual because when a bot can't move straight away from the marshal,
// MoveAway has it move the same distance at an angle, which leaves it closer to the marshal.
inline constexpr float MARSHAL_WHIRLWIND_CLEARANCE = MARSHAL_WHIRLWIND_HAZARD_RADIUS + 4.0f;
// During Whirlwind, non-tanks this close to the marshal don't move in to attack or execute other
// standard moves. It is wider than the clearance so bots that have moved out do not move back in.
inline constexpr float MARSHAL_WHIRLWIND_HOLD_DISTANCE = MARSHAL_WHIRLWIND_CLEARANCE + 3.0f;

Unit* GetCenturionCastingArcaneFlurry(PlayerbotAI* botAI);
Unit* GetMarshalCastingWhirlwind(PlayerbotAI* botAI);

// Al'ar <Phoenix God>

// Unscoped, because the platform values index the position arrays and the location functions
// return them as int8.
enum AlarLocationIndex
{
    PLATFORM_0_IDX, // west
    PLATFORM_1_IDX, // northwest
    PLATFORM_2_IDX, // northeast
    PLATFORM_3_IDX, // east
    POINT_QUILL_OR_DIVE_IDX,
    POINT_MIDDLE_IDX,
    LOCATION_NONE = -1,
};

// Measured from the center of Al'ar's room, for finding Embers and Flame Patches. Al'ar evades
// about 108 yd from the center, so 110 yd covers everywhere it can be fought.
inline constexpr float ALAR_ROOM_SEARCH_RADIUS = 110.0f;
// Bots above this height are up on a platform. It is a little below the platforms so that melee
// slightly down the ramps from platforms 0 and 3 still count.
inline constexpr float ALAR_PLATFORM_MIN_Z = 17.0f;

// DPS hold cooldowns only until Al'ar is below 99% health. Aggro is not an issue, and Al'ar is at
// the first platform for only 30s minus the time to fly to it from the pull, so DPS need to open
// fire right away. The 99% hold lets ranged who were on the platform at the pull jump down first.
inline constexpr float ALAR_DPS_COOLDOWN_HEALTH_PCT = 99.0f;
// Al'ar fakes its death only when a hit would kill it. From this health in phase 1, melee DPS jump
// down from the platforms and move away from the middle, which takes them a few seconds.
inline constexpr float ALAR_MELEE_JUMP_DOWN_HEALTH_PCT = 5.0f;

// A Flame Patch (35383) burns everybody within 6 yd of it, center to center, for 2,188 to 2,812
// fire damage every second and makes them take 10% more fire damage for 20s.
inline constexpr float FLAME_PATCH_HAZARD_RADIUS = 6.0f;
inline constexpr float FLAME_PATCH_CLEARANCE = FLAME_PATCH_HAZARD_RADIUS + 2.0f;
// When an Ember of Al'ar dies, its Ember Blast (34133) hits everybody within 15 yd of it, center to
// center, for 7,000 to 9,000 fire damage and knocks them back.
inline constexpr float EMBER_OF_ALAR_HAZARD_RADIUS = 15.0f;
inline constexpr float EMBER_OF_ALAR_CLEARANCE = EMBER_OF_ALAR_HAZARD_RADIUS + 5.0f;
// Dive Bomb (35181) hits everybody within 10 yd of its target, center to center, for 5,700 to 6,300
// fire damage.
inline constexpr float DIVE_BOMB_HAZARD_RADIUS = 10.0f;
inline constexpr float DIVE_BOMB_CLEARANCE = DIVE_BOMB_HAZARD_RADIUS + 5.0f;
// Rebirth (34342 at the phase change, 35369 after Dive Bomb) hits everybody within 15 yd of Al'ar,
// center to center, for 4,375 to 5,625 fire damage and knocks them back.
inline constexpr float ALAR_REBIRTH_HAZARD_RADIUS = 15.0f;
inline constexpr float ALAR_REBIRTH_CLEARANCE = ALAR_REBIRTH_HAZARD_RADIUS + 10.0f;
// At the phase change, the main tank waits this far from the middle, center to center. That is
// outside Rebirth and inside Al'ar's melee range of about 17.8 yd, so the tank can pick up Al'ar
// as soon as it becomes attackable. In phase 2, Al'ar casts Flame Buffet on the whole raid
// whenever its target is out of melee range.
inline constexpr float ALAR_REBIRTH_MAIN_TANK_RADIUS = 16.5f;
// The main tank moves back to its waiting distance only when it is farther off it than this, which
// keeps it at least 0.75 yd from Rebirth and from the edge of melee range.
inline constexpr float ALAR_REBIRTH_MAIN_TANK_TOLERANCE = 0.75f;

// In phase 1, ranged wait within this distance of the ground position under Al'ar's platform. With
// each Ember held 26 yd from that position, they stay at least 18 yd from it, outside Ember Blast.
inline constexpr float ALAR_RANGED_WAIT_RADIUS = 8.0f;
// In phase 1, the ember tank holds each Ember this far from the ground position under Al'ar's
// platform, toward the middle, so that ranged waiting within 8 yd of that position stay outside
// Ember Blast.
inline constexpr float ALAR_EMBER_HOLD_DISTANCE = 26.0f;
// With no Ember up in phase 1, the ember tank waits within this distance of the ground position
// under Al'ar's platform. The next Ember spawns 5 to 12 yd from that position when Al'ar leaves the
// platform, and the loose leash keeps the tank from moving more than it needs to.
inline constexpr float ALAR_EMBER_TANK_WAIT_RADIUS = 20.0f;
// During Flame Quills, ranged wait within this distance of the middle. The ember tank holds any
// Ember 25 yd north of the middle, so ranged stay at least 15 yd (Ember Blast's radius) from it.
inline constexpr float ALAR_FLAME_QUILLS_RANGED_RADIUS = 10.0f;

inline Position const ALAR_LANDING_PLATFORM_0 = { 335.638f,  59.4879f, 17.9319f }; // west
inline Position const ALAR_LANDING_PLATFORM_1 = { 388.751f,  31.7312f, 20.2636f }; // northwest
inline Position const ALAR_LANDING_PLATFORM_2 = { 388.791f, -33.1059f, 20.2636f }; // northeast
inline Position const ALAR_LANDING_PLATFORM_3 = { 332.723f, -61.1590f, 17.9791f }; // east
inline std::array const ALAR_LANDING_PLATFORM_POSITIONS = {
    ALAR_LANDING_PLATFORM_0,
    ALAR_LANDING_PLATFORM_1,
    ALAR_LANDING_PLATFORM_2,
    ALAR_LANDING_PLATFORM_3,
};

// Al'ar's combat reach is 15 yd, so players can melee it from up to 17.8 yd, center to center. The
// tank and melee DPS positions on each platform are within that distance of where Al'ar lands.
inline Position const ALAR_TANK_PLATFORM_0 = { 329.433f,  59.914f, 17.548f };
inline Position const ALAR_TANK_PLATFORM_1 = { 395.772f,  26.779f, 20.181f };
inline Position const ALAR_TANK_PLATFORM_2 = { 387.498f, -41.909f, 20.182f };
inline Position const ALAR_TANK_PLATFORM_3 = { 330.342f, -61.902f, 17.719f };
inline std::array const ALAR_TANK_PLATFORM_POSITIONS = {
    ALAR_TANK_PLATFORM_0,
    ALAR_TANK_PLATFORM_1,
    ALAR_TANK_PLATFORM_2,
    ALAR_TANK_PLATFORM_3,
};

inline Position const ALAR_MELEE_DPS_PLATFORM_0 = { 344.037f,  64.339f, 18.350f };
inline Position const ALAR_MELEE_DPS_PLATFORM_1 = { 387.558f,  40.300f, 20.182f };
inline Position const ALAR_MELEE_DPS_PLATFORM_2 = { 395.275f, -28.573f, 20.182f };
inline Position const ALAR_MELEE_DPS_PLATFORM_3 = { 346.427f, -69.361f, 18.750f };
inline std::array const ALAR_MELEE_DPS_PLATFORM_POSITIONS = {
    ALAR_MELEE_DPS_PLATFORM_0,
    ALAR_MELEE_DPS_PLATFORM_1,
    ALAR_MELEE_DPS_PLATFORM_2,
    ALAR_MELEE_DPS_PLATFORM_3,
};

inline std::array const ALAR_GROUND_POSITIONS = {
    Position{ 336.439f,  48.181f, -2.389f }, // Roughly under the west platform
    Position{ 379.122f,  25.146f, -2.385f }, // Roughly under the northwest platform
    Position{ 378.583f, -27.481f, -2.385f }, // Roughly under the northeast platform
    Position{ 331.631f, -49.716f, -2.389f }, // Roughly under the east platform
};

// During Flame Quills, the ember tank holds any Ember 25 yd north of where ranged wait. That is
// close enough for them to attack it and clear of their path to platform 0 or 3, where Al'ar always
// lands next.
inline Position const ALAR_FLAME_QUILLS_EMBER_POSITION = { 356.000f, 0.010f, -2.389f };
// After Flame Quills, ranged run from the middle straight to the ground position under platform 0
// or 3, which takes them through the usual Ember position. A leftover Ember goes to one of these
// instead: the usual position rotated 70° north around the ground position, still 26 yd from it
// and 24 yd clear of the path ranged take.
inline Position const ALAR_LEFTOVER_EMBER_PLATFORM_0 = { 359.719f,  36.603f, -2.389f };
inline Position const ALAR_LEFTOVER_EMBER_PLATFORM_3 = { 355.948f, -40.514f, -2.389f };

// The center of Al'ar's evade boundary, to within 0.5 yd. The Ember and Flame Patch searches are
// measured from here.
inline Position const ALAR_ROOM_CENTER         = { 330.611f,  -2.540f, -2.389f };
// Al'ar's points from the core. It flies up to the first for Flame Quills and Dive Bomb, and it
// casts Rebirth (34342) for the phase change on the second.
inline Position const ALAR_POINT_QUILL_OR_DIVE = { 332.000f,   0.010f, 43.000f };
inline Position const ALAR_POINT_MIDDLE        = { 331.000f,   0.010f, -2.380f };
inline Position const ALAR_SE_RAMP_BASE        = { 281.064f, -36.590f, -2.389f };
inline Position const ALAR_SW_RAMP_BASE        = { 281.064f,  36.590f, -2.389f };
inline Position const ALAR_ROOM_S_CENTER       = { 281.064f,   0.000f, -2.389f };

bool IsAlarInPhase2(uint32 instanceId);
int8 GetAlarCurrentLocationIndex(Unit* alar);
int8 GetAlarDestinationLocationIndex(Unit* alar);
bool IsAlarAtOrFlyingTo(Unit* alar, AlarLocationIndex location);
int8 GetAlarPlatformIndex(Unit* alar);
Position const& GetClosestGroundPosition(Position const& botPos);
bool IsFirstAlarTank(Player* bot);
bool IsSecondAlarTank(Player* bot);
bool IsPrimaryEmberTank(Player* bot);
Player* GetSecondaryEmberTank(Player* bot);
Unit* GetAlarEmberForTank(PlayerbotAI* botAI);
GuidVector FindAlarEmberGuids(Player* bot);
GuidVector FindFlamePatchGuids(Player* bot);

// Void Reaver

struct ArcaneOrbData
{
    Position destination;
    uint32 castMs;
};

// Void Reaver's Arcane Orb (34172) flies at 7 yd/s to where its target stood when he cast it. Bots
// count an orb as incoming for 7s, long enough for it to reach ranged at their farthest: 28 yd from
// him edge to edge, or 44.5 yd center to center with his 15 yd combat reach and a player's 1.5 yd.
inline constexpr uint32 ARCANE_ORB_DURATION_MS = 7 * IN_MILLISECONDS;
// Where the orb lands (34190), it hits everybody within 20 yd, center to center, for 4,675 to 6,325
// arcane damage and silences them for 6s.
inline constexpr float ARCANE_ORB_HAZARD_RADIUS = 20.0f;
inline constexpr float ARCANE_ORB_CLEARANCE = ARCANE_ORB_HAZARD_RADIUS + 2.0f;
// Ranged this close to an orb don't back off from Void Reaver or spread out, so that those moves
// don't take them back toward it.
inline constexpr float ARCANE_ORB_HOLD_DISTANCE = ARCANE_ORB_HAZARD_RADIUS + 10.0f;

// Arcane Orb targets players who are beyond this range, edge to edge. Ranged stay past it so the
// orbs go to them and land away from melee. If nobody is that far out, Void Reaver aims at somebody
// within 18 yd instead.
inline constexpr float ARCANE_ORB_MIN_TARGET_RANGE = 20.0f;
inline constexpr float VOID_REAVER_RANGED_MIN_DISTANCE = ARCANE_ORB_MIN_TARGET_RANGE + 2.0f;
// Based on generic ranged spell range of 30 yd, edge to edge. Ranged stay a little inside so they
// can always hit Void Reaver.
inline constexpr float VOID_REAVER_RANGED_MAX_DISTANCE = 28.0f;
// Bots start the pull in a clump, from whatever formation they were in. Spreading out right away is
// chaotic with so many bots close together, so ranged start keeping apart only below this health.
// By then, moving away from the first orbs has broken them into small groups.
inline constexpr float VOID_REAVER_BEGIN_SPREAD_HEALTH_PCT = 90.0f;
// Ranged keep this far from each other, center to center. When an orb is aimed at a clump, their
// band around Void Reaver leaves only about two clear positions, one each way along it, so the
// clump ends up in one or two piles that grow over the fight. A short spread is enough to fix that,
// and a longer one would only cost more time moving.
inline constexpr float VOID_REAVER_RANGED_SPREAD_DISTANCE = 3.0f;
// Melee moving away from an orb stay this far inside Void Reaver's melee range, so that rounding
// and drift can't leave them just out of reach.
inline constexpr float VOID_REAVER_MELEE_RANGE_INSET = 1.0f;

// The tank drags Void Reaver by backing out this far past the distance at which he stops chasing
// (17 yd, center to center). That's still in melee range, where he runs at the tank itself until he
// is back in range and the tank has stopped. He checks for that every 400ms, so at 20 yd/s, he
// moves up to about 8 yd each time.
inline constexpr float VOID_REAVER_DRAG_MARGIN = 0.3f;
// This must be more than 0.2 yd smaller than the margin, or the tank could stop before Void Reaver
// follows, because he ignores a victim until it is more than 0.2 yd from where he last reacted
// to it.
inline constexpr float VOID_REAVER_DRAG_ARRIVAL_DISTANCE = 0.05f;
// The tank stops dragging once Void Reaver is this close to the center. If this were much smaller,
// he could run past the center and out the other side, and the tank would drag him back and forth.
inline constexpr float VOID_REAVER_BOSS_ARRIVAL_DISTANCE = 5.0f;

// Center of the room: the point with the most open floor (57 yd to the nearest navmesh edge).
inline Position const VOID_REAVER_TANKING_POSITION = { 433.545f, 370.833f, 14.975f };

std::vector<Position> GetActiveArcaneOrbs(uint32 instanceId);
bool IsNearArcaneOrb(Position const& position, std::vector<Position> const& orbs, float radius);
bool IsNearActiveArcaneOrb(Player* bot, float radius);
bool MustHealInsideVoidReaverRangedDistance(PlayerbotAI* botAI, Unit* voidReaver);

// High Astromancer Solarian

// Measured from Solarian's spawn point, for her Solarium Priests. She evades about 104 yd from
// it, so 105 yd covers everywhere she can be fought.
inline constexpr float SOLARIAN_ROOM_SEARCH_RADIUS = 105.0f;

// Wrath of the Astromancer (42783) goes off 6s after Solarian puts it on a player. The blast
// (42787) hits everybody within 10 yd of that player, center to center, for 5,400 to 6,600 arcane
// damage and knocks them back. She stops casting it when she turns into a voidwalker, but one cast
// just before then still goes off.
inline constexpr float WRATH_OF_THE_ASTROMANCER_HAZARD_RADIUS = 10.0f;
inline constexpr float WRATH_OF_THE_ASTROMANCER_CLEARANCE =
    WRATH_OF_THE_ASTROMANCER_HAZARD_RADIUS + 5.0f;

inline Position const SOLARIAN_SPAWN_POSITION = { 432.740f, -373.645f, 18.014f };

bool IsSolarianTank(Player* player);
bool HasWrathOfTheAstromancer(Player* bot);
GuidVector FindSolariumPriestGuids(Player* bot);
bool IsSolarianVanished(Unit* astromancer);
bool IsInVoidwalkerForm(Unit* astromancer);

// Kael'thas Sunstrider <Lord of the Blood Elves>

// Matches the phase enum of the core's boss_kaelthas.cpp. Reading the phase means casting the
// boss AI to a mirror of that class (TKKaelthasBossAI.h).
enum KTPhases
{
    PHASE_NONE           = 0,
    PHASE_SINGLE_ADVISOR = 1,
    PHASE_WEAPONS        = 2,
    PHASE_TRANSITION     = 3,
    PHASE_ALL_ADVISORS   = 4,
    PHASE_FINAL          = 5, // What players refer to as phases 4 and 5 (before/after 50%)
};

enum class KaelthasAdvisorDpsHold : uint8
{
    None,
    Sanguinar,
    Capernian,
    Telonicus,
};

// What the raid fights next, from when an advisor falls in phase 1 until the next one activates or
// the legendary weapons spawn, and during Kael's roleplay scene at 50% health.
enum class KaelthasNextEnemy : uint8
{
    None,
    Sanguinar,
    Capernian,
    Telonicus,
    LegendaryWeapons,
    Kaelthas,
};

struct NextEnemyWaitingPosition
{
    Position position;
    float arrivalDistance;
};

// The area around an advisor that kiting bots and the tank healers stay out of.
struct AdvisorHazard
{
    Position position;
    float radius;
};

struct LegendaryWeapon
{
    TkNpcs npc;
    TkItems item;
};

// Measured from Kael's spawn point, for finding his adds and the legendary weapons. His room goes
// on past its doors, about 125 yd away, to the south wall, about 169 yd away.
inline constexpr float KAELTHAS_ROOM_SEARCH_RADIUS = 170.0f;
// The standard forward step, as in GetStepToPosition: five 100ms AI ticks at the base run speed of
// 7 yd/s, which allows for speed boosts, latency, and longer configured ticks.
inline constexpr float PATH_STEP_DISTANCE = 3.5f;

// In phase 1, DPS and pets hold for this long after the advisor first takes damage (from the tank).
inline constexpr uint32 SANGUINAR_DPS_HOLD_MS = 10 * IN_MILLISECONDS;
inline constexpr uint32 CAPERNIAN_TELONICUS_DPS_HOLD_MS = 8 * IN_MILLISECONDS;

inline constexpr EncounterHelpers::ClassRole CAPERNIAN_TANK_ROLE = {
    .playerClass = CLASS_WARLOCK,
    .preferredSpec = WARLOCK_TAB_DEMONOLOGY,
    .role = { "class_role_capernian_warlock_tank", "Capernian warlock tank" },
    .candidate = { "class_role_class_warlock", "Warlock" },
    .preferredCandidate = { "class_role_class_demonology_warlock", "Demonology Warlock" },
};
inline constexpr EncounterHelpers::ClassRole SANGUINAR_DEBUFF_HUNTER_ROLE = {
    .playerClass = CLASS_HUNTER,
    .role = { "class_role_sanguinar_debuff_hunter", "Sanguinar debuff hunter" },
    .candidate = { "class_role_class_hunter", "Hunter" },
};
// 125 yd is about the distance from Kael to the doors to his room.
inline constexpr float KAELTHAS_CLASS_ROLE_ANNOUNCE_DISTANCE = 125.0f;
// 200 yd extends to the tops of the ramps leading to Kael's room's entrances.
inline constexpr float KAELTHAS_CLASS_ROLE_REARM_DISTANCE = 200.0f;

// Sanguinar's and Telonicus's tanks wait this far in front of them. Much farther, and Telonicus's
// tank risks running into the west statue.
inline constexpr float ADVISOR_TANK_WAIT_DISTANCE = 10.0f;
// In phase 1, bots without a position of their own spread out within this distance of where they
// wait for Sanguinar, Capernian, and Telonicus. Any larger, and more bots would be in reach of
// Sanguinar's fear or out of sight of Telonicus's tank.
inline constexpr float ADVISOR_WAIT_RADIUS = 4.0f;
// The raid spreads out within this distance of where it waits for the legendary weapons.
inline constexpr float WEAPONS_WAIT_RADIUS = 10.0f;
// During Kael's scene at 50% health, the raid spreads out within this distance of where it waits.
inline constexpr float KAELTHAS_SCENE_WAIT_RADIUS = 10.0f;
// Bots stop this close to their own positions within the waiting areas. Any farther, and a bot
// waiting for Thaladred to revive could stop inside the 25 yd at which his target runs from him.
// The first bot he gazes at should get one cast off before it runs.
inline constexpr float WAITING_POSITION_ARRIVAL_DISTANCE = 1.0f;

// Silence (30225) hits everybody within 10 yd of Thaladred, center to center. He casts it only if
// the player he is chasing is casting or channeling.
inline constexpr float THALADRED_SILENCE_HAZARD_RADIUS = 10.0f;
// The bot that Thaladred is chasing runs until it is this far from him. He runs at 5.5 yd/s, so it
// can then finish a 2.5s cast before he is close enough to silence it.
inline constexpr float THALADRED_SILENCE_CLEARANCE = THALADRED_SILENCE_HAZARD_RADIUS + 15.0f;
// Ranged bots that Thaladred isn't chasing stay this far away so they don't get silenced either.
inline constexpr float THALADRED_BYSTANDER_CLEARANCE = THALADRED_SILENCE_HAZARD_RADIUS + 5.0f;
// Kiting bots aim for a circle this far from the loop center, unless another direction keeps them
// safer from Thaladred.
inline constexpr float THALADRED_KITE_LOOP_RADIUS = 25.0f;
// Thaladred hits a running bot within 10 yd of him, center to center: 4.5 + 1.5 + 4/3 yd of
// melee range, plus 8/3 yd because both are moving.
inline constexpr float THALADRED_MELEE_REACH = 10.0f;
// A kiting bot treats any direction that keeps Thaladred at least this far away for the next 5s
// as safe. It goes into Sanguinar's fear range only if staying out would let Thaladred closer.
inline constexpr float THALADRED_KITE_SAFE_DISTANCE = THALADRED_MELEE_REACH + 2.0f;
// In phase 1, the raid spreads out within this distance of where it waits for Thaladred.
inline constexpr float THALADRED_APPROACH_WAIT_RADIUS = 8.0f;
// Thaladred gazes at a new target as he engages and every 10s after that. Bots stop waiting right
// after the second gaze, when he is about 33 yd away. Ranged can already reach him from there, and
// melee get to him with most of the 10s left before he can pick one of them.
inline constexpr uint32 THALADRED_APPROACH_WAIT_MS = 10500;
// In phase 3, while Kael resurrects the advisors, the raid waits this far from where Thaladred
// lies. Ranged can reach him from there without talents that add range. Every bot waits outside
// the 25 yd at which his target starts to run, so the first one he gazes at gets a cast off.
inline constexpr float THALADRED_REVIVAL_WAIT_DISTANCE = 29.0f;
// The raid spreads out within this distance of where it waits for Thaladred to revive.
inline constexpr float THALADRED_REVIVAL_WAIT_RADIUS = 3.0f;

// Capernian picks Conflagration targets within 36 yd, center to center: 30 yd + her 4.5 yd combat
// reach + a player's 1.5 yd.
inline constexpr float CONFLAGRATION_TARGET_RANGE = 36.0f;
inline constexpr float CONFLAGRATION_TARGET_CLEARANCE = CONFLAGRATION_TARGET_RANGE + 2.0f;
// Conflagration (37018) hits everybody within 8 yd of its target, center to center, and disorients
// them for 10s. In phase 3, the staff's Mental Protection Field makes players within 30 yd of its
// holder immune to the disorient, and the mace's Infernal Protection halves the fire damage taken
// by players its wielder heals. Therefore, bots deprioritize Conflagration avoidance in phase 3.
inline constexpr float CONFLAGRATION_HAZARD_RADIUS = 8.0f;
inline constexpr float CONFLAGRATION_CLEARANCE = CONFLAGRATION_HAZARD_RADIUS + 2.0f;
// Every second for 10s, a player with Conflagration deals splash damage (37019) to everybody within
// 5 yd, center to center.
inline constexpr float CONFLAGRATION_SPLASH_HAZARD_RADIUS = 5.0f;
inline constexpr float CONFLAGRATION_SPLASH_CLEARANCE = CONFLAGRATION_SPLASH_HAZARD_RADIUS + 1.0f;

// Capernian casts Arcane Burst (36970) if anybody is within 14 yd of her, center to center: 8 yd +
// her 4.5 yd combat reach + a player's 1.5 yd. It hits everybody within 10 yd. If the warlock tank
// is close enough to set it off, it moves out to the clearance.
inline constexpr float ARCANE_BURST_TARGET_RANGE = 14.0f;
inline constexpr float ARCANE_BURST_TARGET_CLEARANCE = ARCANE_BURST_TARGET_RANGE + 2.0f;
// How far healers and ranged DPS stand from Capernian in phase 1, center to center. Healers are out
// of Conflagration's target range. Ranged DPS stay in it, so that the warlock tank is only one of
// many targets. The outer row is 28 yd away edge to edge, a little inside the usual 30 yd spell
// range. The inner row is far enough inside it that a Conflagration on one doesn't reach the other.
inline constexpr float CAPERNIAN_HEALER_DISTANCE = 44.0f;
inline constexpr float CAPERNIAN_RANGED_DPS_DISTANCE = 34.0f;
inline constexpr float CAPERNIAN_RANGED_DPS_INNER_DISTANCE =
    CAPERNIAN_RANGED_DPS_DISTANCE - CONFLAGRATION_CLEARANCE;
// Ranged DPS past this many form the inner row. If they all stood in the outer one, Conflagration
// would hit several of them at once.
inline constexpr size_t CAPERNIAN_OUTER_ROW_SIZE = 7;
// The middle of the arcs that healers and ranged DPS form. Any farther east, and the last healer
// would stand against the east statue.
inline constexpr float CAPERNIAN_ARC_CENTER_ANGLE = 2.7f;
// How far around Capernian the healers' arc and each row of ranged DPS reach: 90° and 100°, which
// fits the room.
inline constexpr float CAPERNIAN_HEALER_ARC_SPAN = static_cast<float>(M_PI / 2.0);
inline constexpr float CAPERNIAN_RANGED_DPS_ARC_SPAN = static_cast<float>(5.0 * M_PI / 9.0);
// In phase 3, Capernian's warlock tank waits for her to revive this far from her in this
// direction, the distance of its place in the phase 1 arc.
inline constexpr float CAPERNIAN_TANK_WAIT_ANGLE = 2.9f;
inline constexpr float CAPERNIAN_TANK_WAIT_DISTANCE = CAPERNIAN_RANGED_DPS_DISTANCE;
// Bots stop closer than usual to their places in the arcs, and Capernian's warlock tank to its
// phase 3 waiting position. A bot that stopped 2 yd beyond the outer row would be 30 yd from her
// edge to edge, the limit of Searing Pain and most other spells.
inline constexpr float CAPERNIAN_ARC_ARRIVAL_DISTANCE = 1.0f;
// In phase 1, melee have no reason to be anywhere near Capernian. They move a little past their
// clearance so that they don't keep making tiny moves.
inline constexpr float CAPERNIAN_MELEE_CLEARANCE = 50.0f;
inline constexpr float CAPERNIAN_MELEE_DISTANCE = CAPERNIAN_MELEE_CLEARANCE + 2.0f;

// The active warlock tank uses Life Tap when below this percent mana and above this percent health.
inline constexpr float CAPERNIAN_LIFE_TAP_MANA_PCT = 20.0f;
inline constexpr float CAPERNIAN_LIFE_TAP_HEALTH_PCT = 75.0f;

// Bellowing Roar (44863) fears everybody within 35 yd of Sanguinar, center to center, for 4s.
inline constexpr float BELLOWING_ROAR_HAZARD_RADIUS = 35.0f;
inline constexpr float BELLOWING_ROAR_CLEARANCE = BELLOWING_ROAR_HAZARD_RADIUS + 1.0f;
// Sanguinar's and Telonicus's tanks use no AoE threat while the other tank's advisor is this close
// to the tank or its target, edge to edge. Tanks' AoE threat spells reach 10 yd or less from one
// of them, except Pestilence with its glyph (15 yd) and bounces through a third enemy.
inline constexpr float ADVISOR_AOE_THREAT_CLEARANCE = 10.0f;
// In phase 3, Sanguinar's, Telonicus's, and Capernian's tanks each get a healer. If the healer is
// farther than the maximum from its tank, it moves in to 40 yd. Heals reach 43 yd center to center
// (43.9 yd with Bloodlust). Sanguinar often stands about 7 yd in front of his tank, so if the
// maximum were any lower, that tank's healer would have few places to stand outside of his fear.
inline constexpr float ADVISOR_HEALER_DISTANCE = 40.0f;
inline constexpr float ADVISOR_HEALER_MAX_DISTANCE = 42.0f;
// If a tank healer's standard heals fail, it heals its tank directly while the tank's health is
// below this percent.
inline constexpr float ADVISOR_TANK_HEAL_PCT = 70.0f;

// Listed in kill order, as required by KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction.
inline constexpr std::array LEGENDARY_WEAPONS = {
    LegendaryWeapon{ TkNpcs::NPC_STAFF_OF_DISINTEGRATION, TkItems::ITEM_STAFF_OF_DISINTEGRATION },
    LegendaryWeapon{ TkNpcs::NPC_COSMIC_INFUSER,          TkItems::ITEM_COSMIC_INFUSER },
    LegendaryWeapon{ TkNpcs::NPC_NETHERSTRAND_LONGBOW,    TkItems::ITEM_NETHERSTRAND_LONGBOW },
    LegendaryWeapon{ TkNpcs::NPC_DEVASTATION,             TkItems::ITEM_DEVASTATION },
    LegendaryWeapon{ TkNpcs::NPC_INFINITY_BLADES,         TkItems::ITEM_INFINITY_BLADE },
    LegendaryWeapon{ TkNpcs::NPC_WARP_SLICER,             TkItems::ITEM_WARP_SLICER },
    LegendaryWeapon{ TkNpcs::NPC_PHASESHIFT_BULWARK,      TkItems::ITEM_PHASESHIFT_BULWARK },
};

// The slots that can hold a legendary weapon. The main hand comes first, so that when bots put
// their own weapons back on, a two-hander leaves the off hand empty.
inline constexpr std::array WEAPON_SLOTS = {
    EQUIPMENT_SLOT_MAINHAND,
    EQUIPMENT_SLOT_OFFHAND,
    EQUIPMENT_SLOT_RANGED,
};

// Devastation's Whirlwind (36981) hits everybody within 8 yd of the axe, center to center, every 2s
// for 6s.
inline constexpr float DEVASTATION_HAZARD_RADIUS = 8.0f;
inline constexpr float DEVASTATION_CLEARANCE = DEVASTATION_HAZARD_RADIUS + 4.0f;
// The main tank holds the axe farther from the raid than bots have to stay from it. Any closer, and
// the axe tends to be in the way of melee DPS's path to the bow.
inline constexpr float DEVASTATION_TANK_CLEARANCE = DEVASTATION_CLEARANCE + 3.0f;
// The main tank also holds the axe this far from the bow. Melee stand up to 6 yd from the bow, so
// they can attack it from any side without getting too close to the axe.
inline constexpr float DEVASTATION_BOW_CLEARANCE = DEVASTATION_CLEARANCE + 6.0f;

// Pyroblast (36819) is a 4s cast that hits Kael's victim for 45,000 to 55,000 fire damage. The
// Phaseshift Bulwark's Arcane Barrier (36481) absorbs 100,000 damage for 4s. Kael's tank uses the
// shield with 3s or less of the cast left so the barrier can absorb Pyroblast.
inline constexpr int32 PYROBLAST_TIME_LEFT_FOR_ARCANE_BARRIER_MS = 3 * IN_MILLISECONDS;
// Hunters check every 10s how many Nether Spikes they have left. If they have fewer than 200, they
// use the Netherstrand Longbow to make a Bundle of Nether Spikes, then open it for 200 more.
inline constexpr int32 NETHER_SPIKES_CHECK_INTERVAL_MS = 10 * IN_MILLISECONDS;
inline constexpr uint32 NETHER_SPIKES_REFILL_COUNT = 200;

// Assist tanks hold threat until this long after Kael first targets a player, so the main tank can
// build threat.
inline constexpr uint32 ASSIST_TANK_PULL_HOLD_MS = 8 * IN_MILLISECONDS;

// Flame Strike (36731) goes off 5s after its marker appears. The blast hits everybody within 6 yd
// of the marker, center to center, for 115,625 to 134,375 fire damage. The fire it leaves burns
// everybody within 10 yd plus their 1.5 yd combat reach (1.95 yd with Bloodlust) for 3,000 a
// second, until the marker despawns 2s later.
inline constexpr float FLAME_STRIKE_HAZARD_RADIUS = 11.5f;
inline constexpr float FLAME_STRIKE_CLEARANCE = FLAME_STRIKE_HAZARD_RADIUS + 2.0f;
// Melee move a little past the clearance so that they don't keep making tiny moves.
inline constexpr float FLAME_STRIKE_MELEE_EXIT_DISTANCE = FLAME_STRIKE_CLEARANCE + 0.5f;
// Melee moving away from a Flame Strike stay this far inside Kael's melee range if they can, so
// that rounding and drift can't leave them just out of reach.
inline constexpr float KAELTHAS_MELEE_RANGE_INSET = 1.0f;
// Bots this close to a Flame Strike don't move away from a Phoenix, and melee DPS don't move toward
// or around Kael. The Flame Strike blast is a one-shot, so the margin is generous to keep any move
// from taking a bot back into the Flame Strike.
inline constexpr float FLAME_STRIKE_HOLD_DISTANCE = FLAME_STRIKE_HAZARD_RADIUS + 7.0f;

// A Phoenix's Burn (36720) hits everybody within 8 yd of it, center to center, every 2s.
inline constexpr float PHOENIX_HAZARD_RADIUS = 8.0f;
inline constexpr float PHOENIX_CLEARANCE = PHOENIX_HAZARD_RADIUS + 4.0f;
// Ranged bots attack the nearest Phoenix Egg within this distance of them. An egg is unlikely to be
// any farther away, and it wouldn't be worth running any farther to kill it.
inline constexpr float PHOENIX_EGG_SEARCH_DISTANCE = 75.0f;

// At 50% health, Kael enters what is typically called phase 5. The boss script combines it with
// what is typically called phase 4 (Kael active and above 50% health) into PHASE_FINAL.
inline constexpr float KAELTHAS_GRAVITY_LAPSE_PHASE_HEALTH_PCT = 50.0f;
inline constexpr uint32 GRAVITY_LAPSE_DURATION_MS = 30 * IN_MILLISECONDS;
// During Gravity Lapse, Kael casts Nether Beam (35873) on five random players every 3.6s. Each beam
// hits up to 10 players, jumping to the next within 10 yd plus both players' combat reach, or 13 yd
// center to center.
inline constexpr float NETHER_BEAM_HAZARD_RADIUS = 13.0f;
inline constexpr float NETHER_BEAM_CLEARANCE = NETHER_BEAM_HAZARD_RADIUS + 2.0f;
// During Gravity Lapse, bots push away from anybody this close to them, measured flat.
inline constexpr float GRAVITY_LAPSE_SPREAD_DISTANCE = 18.0f;
// Bots hover between these heights above the floor. Any player within 4 yd of the floor during
// Gravity Lapse is thrown back up (35938), so bots stay well above that. The max is low enough that
// fall damage would be reasonable if bots took any.
inline constexpr float GRAVITY_LAPSE_MIN_HOVER_HEIGHT = 10.0f;
inline constexpr float GRAVITY_LAPSE_MAX_HOVER_HEIGHT = 28.0f;
// The raid spreads out around a line this long, running south from Kael. A bot that drifts farther
// than the max distance from the line, measured flat, is pulled back toward it. With Kael at his
// tank position, that keeps bots about as far north as the giant crystals on either side of the
// dais, while leaving them room to spread out.
inline constexpr float GRAVITY_LAPSE_ANCHOR_LINE_LENGTH = 40.0f;
inline constexpr float GRAVITY_LAPSE_MAX_ANCHOR_DISTANCE = 35.0f;
// Bots lean toward a healer farther away than this. Healing spells reach 40 yd plus both players'
// combat reach, or 43 yd center to center.
inline constexpr float GRAVITY_LAPSE_HEALER_DISTANCE = 38.0f;
// Nether Vapor (35859) hits everybody within 8 yd of the object, center to center in 3D, every 2s.
// Each hit deals 875 to 1,125 shadow damage and cuts max health by 10% for 60s, up to 9 stacks.
// Vapors fly at random players at 3 yd/s, so the margin gives bots time to move in lieu of a
// spell interrupt.
inline constexpr float NETHER_VAPOR_HAZARD_RADIUS = 8.0f;
inline constexpr float NETHER_VAPOR_CLEARANCE = NETHER_VAPOR_HAZARD_RADIUS + 4.0f;
// Vapors despawn about 6s after Gravity Lapse ends. Until then, melee bots this close to one,
// measured in 2D, don't move toward Kael.
inline constexpr float NETHER_VAPOR_MELEE_HOLD_DISTANCE = NETHER_VAPOR_HAZARD_RADIUS + 2.0f;

// The doors to Kael's room (184324 and 184325), facing out of it. They are closed during the
// encounter, but bots can path through them into the halls because they're gameobjects.
inline std::array const KAELTHAS_DOOR_POSITIONS = {
    Position{ 676.698f,  43.164f, 48.281f, 2.182f }, // southwest
    Position{ 676.517f, -44.523f, 48.281f, 4.102f }, // southeast
};
inline Position const KAELTHAS_SPAWN_POSITION =    { 795.408f, -1.605f, 48.812f };
inline Position const SANGUINAR_SPAWN_POSITION =   { 785.782f, -20.400f, 48.812f };
inline Position const CAPERNIAN_SPAWN_POSITION =   { 792.408f, -13.242f, 48.812f };
inline Position const TELONICUS_SPAWN_POSITION =   { 792.725f,  12.775f, 48.812f };

// In phase 1, bots without a position of their own wait here for Sanguinar, Capernian, and
// Telonicus. Sanguinar casts Bellowing Roar within 2s of activating and can run 24 yd by then, and
// this is 60 yd from his spawn point. It's also just out of the fear's range once he is tanked, and
// the statue doesn't block line of sight to either tank position.
inline Position const ADVISOR_WAIT_POSITION =      { 742.000f,  20.000f, 46.780f };
// The raid gathers here in the 3s between Telonicus falling and the legendary weapons spawning. The
// weapons spawn in a half circle around the front of Kael, 22 to 42 yd from here, with Devastation
// the closest.
inline Position const WEAPONS_WAIT_POSITION =      { 756.000f,   0.000f, 46.780f };
// At 50% health, Kael goes back to his spawn point and can't be attacked for about 45s. Once every
// Phoenix and egg is dead, the raid waits here, 29 yd in front of him, so that nobody is under him
// when he lands. Ranged can reach him from here. The main tank waits at its usual position.
inline Position const KAELTHAS_SCENE_WAIT_POSITION = { 766.000f, -1.000f, 48.530f };

// In phase 1, the raid waits here for Thaladred, so that he dies and later revives far from the
// other advisors. He activates about 28s into the encounter, 88 yd away.
inline Position const THALADRED_APPROACH_WAIT_POSITION = { 700.0f, 0.0f, 46.8f };
// Bots kite Thaladred around a loop centered here, in the south half of the room, away from the
// other advisors.
inline Position const THALADRED_KITE_LOOP_CENTER = { 680.0f, 0.0f, 46.8f };

// To the left of the advisors' starting position (when facing them), up against the wall. Capernian
// often runs toward the raid at the start of phase 3. Any closer to her, and Conflagration would
// hit Sanguinar's melee more often. Farther south, and Telonicus's Bombs could hit them.
inline Position const SANGUINAR_TANK_POSITION    = { 788.000f,  40.000f, 46.780f };
// After his fear, Sanguinar can end up between his tank and the west wall, with little room behind
// him for melee. His tank then pulls him toward this position, 15 yd east, until he is east of the
// tank position again, and then returns to it.
inline Position const SANGUINAR_TURN_POSITION    = { 784.000f,  26.000f, 48.729f };
// Next to Sanguinar, but 15 yd from his tank, outside the 5 yd radius of Telonicus's Bomb (37036).
// Any farther south, and the statue would block line of sight to more of the raid.
inline Position const TELONICUS_TANK_POSITION    = { 773.717f,  44.091f, 46.780f };
// After Sanguinar's fear, Telonicus can end up between his tank and the west wall. Melee may then
// have to run through his Bombs to get behind him, so his tank pulls him toward this position,
// 15 yd into the room, until he is east of the tank position again, and then returns to it.
inline Position const TELONICUS_TURN_POSITION    = { 762.000f,  34.000f, 46.780f };

// Toward the front-center of the platform to ensure an open area for Gravity Lapse.
inline Position const KAELTHAS_TANK_POSITION     = { 774.008f,  -0.631f, 48.729f };

uint32 GetKaelthasTkPhase(Unit* kaelthas);
Unit* GetKaelthasAdvisor(Player* bot, TkNpcs advisor);
bool IsAdvisorActive(Unit* advisor);
bool IsAnyAdvisorAlive(Player* bot);
bool AreAdvisorsReviving(Player* bot, Unit* kaelthas);
float GetKaelthasDoorDepth(float x, float y);
bool IsBearTank(PlayerbotAI* botAI);

KaelthasAdvisorDpsHold GetKaelthasAdvisorDpsHold(PlayerbotAI* botAI, Unit* kaelthas);
bool IsKaelthasAdvisorDpsHoldActive(PlayerbotAI* botAI, Unit* kaelthas);
bool IsKaelthasAdvisorPetHoldActive(PlayerbotAI* botAI, Unit* kaelthas);

bool UpdateTkClassRoles(PlayerbotAI* botAI);
bool UpdateKaelthasClassRoleAnnouncement(PlayerbotAI* botAI);
Player* GetCapernianTank(Player* bot);
bool IsCapernianTank(Player* bot);
bool IsSanguinarDebuffHunter(Player* bot);
bool IsKaelthasTank(Player* bot);
bool IsTelonicusTank(Player* bot);

bool IsOnlyKaelthasLeftDuringScene(PlayerbotAI* botAI, Unit* kaelthas);
KaelthasNextEnemy GetKaelthasNextEnemy(PlayerbotAI* botAI, Unit* kaelthas);
Position GetPositionAround(Player* bot, Position const& center, float angle, float distance);
Position GetScatteredWaitingPosition(Player* bot, Position const& center, float radius);
Position GetAdvisorTankWaitingPosition(Player* bot, Position const& advisor);
std::optional<NextEnemyWaitingPosition> GetNextEnemyWaitingPosition(
    PlayerbotAI* botAI, Unit* kaelthas);

bool ShouldWaitForThaladredToApproach(Unit* kaelthas);
bool ShouldWaitForThaladredToRevive(PlayerbotAI* botAI, Unit* kaelthas);
std::optional<Position> GetThaladredRevivalWaitPosition(Player* bot, Unit* thaladred);
bool ShouldKiteThaladred(Player* bot, Unit* kaelthas);
float GetClearRunDistance(
    Player* bot, float angle, float maxDistance, std::vector<AdvisorHazard> const& hazards);

std::optional<Position> GetCapernianArcPosition(Player* bot, Position const& capernian);

std::optional<AdvisorHazard> GetBellowingRoarHazard(Player* bot);
std::vector<AdvisorHazard> GetAdvisorHazards(Player* bot);
bool HasPhase3AdvisorJob(Player* bot);
bool ShouldHoldPhase3Position(Player* bot, Unit* kaelthas);
Player* GetHealerAssignedTank(Player* bot);

GuidVector FindLegendaryWeaponGuids(Player* bot);
Unit* GetLegendaryWeapon(PlayerbotAI* botAI, uint32 weaponEntry);
Creature* GetDeadLegendaryWeapon(PlayerbotAI* botAI, uint32 weaponEntry);
bool HasDeadLegendaryWeapon(PlayerbotAI* botAI);
bool HasLivingLegendaryWeapon(PlayerbotAI* botAI);
bool IsLegendaryWeaponItem(uint32 itemId);
bool CanFillEmptyWeaponSlot(Player* bot);
bool FillEmptySlotFromBags(Player* bot, uint8 slot);
Item* GetEquippedItemInSlot(Player* bot, uint8 slot, uint32 itemId);
bool IsLegendaryWeaponForBot(PlayerbotAI* botAI, TkNpcs weaponEntry);
uint8 GetLegendaryWeaponSlot(Player* bot, TkItems weaponItem);
Item* GetLegendaryWeaponToEquip(PlayerbotAI* botAI, LegendaryWeapon const& weapon);

bool IsKaelthasAssistTankPullHoldActive(Player* bot, Unit* kaelthas);
GuidVector FindFlameStrikeGuids(Player* bot);
Creature* GetNearestFlameStrikeInRadius(Player* bot, float radius, Unit* center = nullptr);
bool CouldLandInFlameStrike(Player* bot, Unit* target);
GuidVector FindPhoenixGuids(Player* bot);
std::vector<Unit*> GetActivePhoenixes(PlayerbotAI* botAI);
GuidVector FindPhoenixEggGuids(Player* bot);
Creature* GetPhoenixEgg(Player* bot);
Player* GetNearestMindControlledPlayer(Player* bot);
GuidVector FindNetherVaporGuids(Player* bot);
bool ShouldHoldMeleeForNetherVapor(PlayerbotAI* botAI, Unit* kaelthas);
bool ShouldHoldCooldownsForGravityLapse(Unit* kaelthas);

// Shared encounter state

struct TkInstanceState
{
    bool wasAlarCastingRebirth = false;
    bool wasAlarPassive = false;
    bool isAlarInPhase2 = false;
    EncounterHelpers::InstanceObjectList alarEmbers;
    EncounterHelpers::InstanceObjectList alarFlamePatches;
    // Every Ember alive during Flame Quills.
    GuidSet alarFlameQuillsEmbers;
    // The Ember each ember tank has in phase 2: the primary ember tank's, then the secondary's.
    std::array<ObjectGuid, 2> alarPhase2EmberClaims;
    std::vector<ArcaneOrbData> voidReaverArcaneOrbs;
    EncounterHelpers::InstanceObjectList solariumPriests;
    // When the active phase 1 advisor first took damage.
    std::optional<uint32> advisorDpsHoldStartMs;
    ObjectGuid thaladredTarget;
    std::optional<uint32> thaladredEngagedMs;
    // Worked out once in phase 3, because Thaladred doesn't move until he revives. Unset if no
    // direction has room for the raid to wait.
    bool isThaladredRevivalWaitChecked = false;
    std::optional<float> thaladredRevivalWaitAngle;
    EncounterHelpers::InstanceObjectList kaelthasLegendaryWeapons;
    // When Kael first targeted a player after joining the fight.
    std::optional<uint32> kaelthasPullMs;
    // When Kael last finished casting Gravity Lapse.
    std::optional<uint32> kaelthasGravityLapseMs;
    EncounterHelpers::InstanceObjectList kaelthasFlameStrikes;
    EncounterHelpers::InstanceObjectList kaelthasPhoenixes;
    EncounterHelpers::InstanceObjectList kaelthasPhoenixEggs;
    EncounterHelpers::InstanceObjectList kaelthasNetherVapors;
    EncounterHelpers::ClassRoleAssignment capernianTank;
    EncounterHelpers::ClassRoleAssignment sanguinarDebuffHunter;
};

TkInstanceState& TkState(uint32 instanceId);
TkInstanceState* FindTkState(uint32 instanceId);
bool TkResetInstance(uint32 instanceId);

}

#endif
