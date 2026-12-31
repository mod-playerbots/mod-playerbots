/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BTHELPERS_H
#define PLAYERBOTS_BTHELPERS_H

#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include <array>
#include <cmath>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

class Aura;
class Creature;
class Player;
class Spell;
class SpellInfo;
class Unit;

namespace BtHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from black_temple.h, matching DungeonEncounter.dbc's encounterIndex.
enum class BtBosses : uint32
{
    DATA_HIGH_WARLORD_NAJENTUS = 0,
    DATA_SUPREMUS              = 1,
    DATA_SHADE_OF_AKAMA        = 2,
    DATA_TERON_GOREFIEND       = 3,
    DATA_GURTOGG_BLOODBOIL     = 4,
    DATA_RELIQUARY_OF_SOULS    = 5,
    DATA_MOTHER_SHAHRAZ        = 6,
    DATA_ILLIDARI_COUNCIL      = 7,
    DATA_ILLIDAN_STORMRAGE     = 8,
};

enum class BtSpells : uint32
{
    // Trash
    SPELL_SHARED_BONDS                    = 41363,
    SPELL_SHELL_OF_PAIN                   = 41371,
    SPELL_SPELL_ABSORPTION                = 41034,

    // High Warlord Naj'entus
    SPELL_IMPALING_SPINE                  = 39837,
    SPELL_TIDAL_SHIELD                    = 39872,
    SPELL_HURL_SPINE                      = 39948,

    // Supremus
    SPELL_SNARE_SELF                      = 41922,
    SPELL_VOLCANIC_ERUPTION               = 40276,
    SPELL_VOLCANIC_GEYSER                 = 42055,
    SPELL_MOLTEN_FLAME_PATCH              = 40253,

    // Teron Gorefiend
    SPELL_SHADOW_OF_DEATH                 = 40251,
    SPELL_SPIRITUAL_VENGEANCE             = 40268,

    SPELL_SPIRIT_LANCE                    = 40157,
    SPELL_SPIRIT_CHAINS                   = 40175,
    SPELL_SPIRIT_VOLLEY                   = 40314,
    SPELL_SPIRIT_STRIKE                   = 40325,
    SPELL_SPIRIT_SHIELD                   = 40322,

    // Gurtogg Bloodboil
    SPELL_BOSS_FEL_RAGE                   = 40594, // Dropped for the final 2s of phase 2
    SPELL_PLAYER_FEL_RAGE                 = 40604, // Lasts the entirety of phase 2 (30s)
    SPELL_INSIGNIFICANCE                  = 40618,
    SPELL_BLOODBOIL                       = 42005,

    // Reliquary of Souls
    SPELL_DEADEN                          = 41410,
    SPELL_RUNE_SHIELD                     = 41431,

    // Mother Shahraz
    SPELL_FATAL_ATTRACTION                = 41001,

    // Gathios the Shatterer
    SPELL_GATHIOS_BLESSING_OF_PROTECTION  = 41450,
    SPELL_GATHIOS_SPELL_WARDING           = 41451,
    SPELL_GATHIOS_JUDGEMENT               = 41467,
    SPELL_GATHIOS_SEAL_OF_COMMAND         = 41469,
    SPELL_GATHIOS_CONSECRATION            = 41541,

    // Lady Malande
    SPELL_MALANDE_CIRCLE_OF_HEALING       = 41455,

    // Veras Darkshadow
    SPELL_VERAS_VANISH                    = 41476,

    // High Nethermancer Zerevor
    SPELL_ZEREVOR_DAMPEN_MAGIC            = 41478,
    SPELL_ZEREVOR_FLAMESTRIKE             = 41481,
    SPELL_ZEREVOR_BLIZZARD                = 41482,

    // Illidan Stormrage <The Betrayer>
    SPELL_DEMON_TRANSFORM_1               = 40511,
    SPELL_DEMON_TRANSFORM_2               = 40398,
    SPELL_DEMON_TRANSFORM_3               = 40510,
    SPELL_DEMON_FORM                      = 40506,
    SPELL_DARK_BARRAGE                    = 40585,
    SPELL_AGONIZING_FLAMES                = 40932,
    SPELL_PARASITIC_SHADOWFIEND_PRIMARY   = 41917, // primary infection, cast by Illidan
    SPELL_PARASITIC_SHADOWFIEND_SECONDARY = 41914, // secondary infection, from a Shadowfiend
    SPELL_PARALYZE                        = 41083,
    SPELL_SHADOW_PRISON                   = 40647,
    SPELL_SHADOW_BLAST                    = 41078,

    // Death Knight
    SPELL_MIND_FREEZE                     = 47528,

    // Druid
    SPELL_BARKSKIN                        = 22812,
    SPELL_TREE_OF_LIFE                    = 33891,

    // Hunter
    SPELL_FEIGN_DEATH                     = 5384,
    SPELL_FROST_TRAP                      = 13809,
    SPELL_FROST_TRAP_AURA                 = 13810,

    // Mage
    SPELL_COUNTERSPELL                    = 2139,
    SPELL_EVOCATION                       = 12051,
    SPELL_SPELLSTEAL                      = 30449,

    // Paladin
    SPELL_AVENGING_WRATH                  = 31884,
    SPELL_DIVINE_SHIELD                   = 642,
    SPELL_JUDGEMENT_OF_LIGHT              = 20271,

    // Priest
    SPELL_DISPERSION                      = 47585,

    // Rogue
    SPELL_KICK                            = 1766,

    // Shaman
    SPELL_TOTEMIC_RECALL                  = 36936,
    SPELL_WIND_SHEAR                      = 57994,

    // Warlock (Felhunter)
    SPELL_SPELL_LOCK_1                    = 19244,
    SPELL_SPELL_LOCK_2                    = 19647,

    // Warrior
    SPELL_SHIELD_BASH                     = 72,
    SPELL_BERSERKER_STANCE                = 2458,
    SPELL_PUMMEL                          = 6552,
    SPELL_SPELL_REFLECTION                = 23920,
    SPELL_VIGILANCE                       = 50720,
};

enum class BtNpcs : uint32
{
    // Trash
    NPC_SISTER_OF_PAIN            = 22956,
    NPC_SISTER_OF_PLEASURE        = 22964,
    NPC_SHADOWMOON_REAVER         = 22879,

    // Supremus
    NPC_SUPREMUS_VOLCANO          = 23085,

    // Shade of Akama
    NPC_SHADE_OF_AKAMA            = 22841,
    NPC_ASHTONGUE_CHANNELER       = 23421,
    NPC_ASHTONGUE_SORCERER        = 23215,

    // Teron Gorefiend
    NPC_SHADOWY_CONSTRUCT         = 23111,

    // Gurtogg Bloodboil
    NPC_GURTOGG_BLOODBOIL         = 22948,

    // Reliquary of Souls
    NPC_ESSENCE_OF_SUFFERING      = 23418,
    NPC_ESSENCE_OF_DESIRE         = 23419,
    NPC_ESSENCE_OF_ANGER          = 23420,

    // Illidari Council
    NPC_GATHIOS_THE_SHATTERER     = 22949,
    NPC_HIGH_NETHERMANCER_ZEREVOR = 22950,
    NPC_LADY_MALANDE              = 22951,
    NPC_VERAS_DARKSHADOW          = 22952,

    // Illidan Stormrage <The Betrayer>
    NPC_ILLIDAN_STORMRAGE         = 22917,
    NPC_FLAME_OF_AZZINOTH         = 22997,
    NPC_DEMON_FIRE                = 23069,
    NPC_ILLIDAN_DB_TARGET         = 23070,
    NPC_BLAZE                     = 23259,
    NPC_FLAME_CRASH               = 23336,
    NPC_SHADOW_DEMON              = 23375,
    NPC_PARASITIC_SHADOWFIEND     = 23498,
};

enum class BtItems : uint32
{
    // High Warlord Naj'entus
    ITEM_NAJENTUS_SPINE = 32408,
};

enum class BtObjects : uint32
{
    // High Warlord Naj'entus
    GO_NAJENTUS_SPINE = 185584,

    // Hunter
    GO_FROST_TRAP     = 164639, // dropped by 13809, despawns once sprung
};

// Shared

// The standard forward step, as in GetStepToPosition: five 100ms AI ticks at the base run speed of
// 7 yd/s, which allows for speed boosts, latency, and longer configured ticks.
inline constexpr float PATH_STEP_DISTANCE = 3.5f;
inline constexpr float BT_ARRIVAL_DISTANCE = 2.0f;

struct BtPullHold
{
    BtBosses boss;
    uint32 assistTankMs; // 0 for no hold
    uint32 dpsMs; // also for healers' attacks and every bot's pets
};

// Pull holds last until this long after the boss first targets a player, so the main tank can build
// threat while moving the boss to its position. Assist tanks don't hold on two bosses:
// - Gurtogg: DPS have to stay below the second tank's threat (see GURTOGG_THREAT_HOLD_RATIO), so
//   assist tanks need to build threat immediately.
// - Shahraz: Her first Saber Lash comes only 4s into the fight, and all non-tanks start out stacked
//   under one statue, so a tank has to pick her up right away. If the main tank fails to, an
//   assist tank that is already attacking can get aggro instead.
inline constexpr std::array BT_PULL_HOLDS = {
    BtPullHold{ BtBosses::DATA_HIGH_WARLORD_NAJENTUS, 8 * IN_MILLISECONDS, 5 * IN_MILLISECONDS },
    BtPullHold{ BtBosses::DATA_SUPREMUS, 8 * IN_MILLISECONDS, 5 * IN_MILLISECONDS },
    BtPullHold{ BtBosses::DATA_TERON_GOREFIEND, 8 * IN_MILLISECONDS, 8 * IN_MILLISECONDS },
    BtPullHold{ BtBosses::DATA_GURTOGG_BLOODBOIL, 0, 8 * IN_MILLISECONDS },
    BtPullHold{ BtBosses::DATA_MOTHER_SHAHRAZ, 0, 8 * IN_MILLISECONDS },
};

Unit* GetBtBoss(Player* bot, BtBosses boss);
std::optional<BtPullHold> GetBtPullHold(Player* bot);
bool IsAssistTankPullHoldActive(Player* bot);
bool IsDpsPullHoldActive(Player* bot);
bool IsPetPullHoldActive(Player* bot);
uint8 GetHunterBotIndex(Player* bot);
uint32 GetAuraElapsedMs(Aura const* aura);
void FaceUnit(Player* bot, Unit* unit);

// Trash

enum class ChaoticChargeReach : uint8
{
    None,
    Target,
    Area,
};

// The search is around each bot, so it has to reach a pair the raid is fighting from wherever the
// bot stands. Reaching farther does no harm, because Sisters are linked only in combat.
inline constexpr float SISTER_OF_PLEASURE_SEARCH_RADIUS = 100.0f;
inline constexpr uint32 SISTER_OF_PLEASURE_CACHE_INTERVAL_MS = 1000;

// Spell Absorption lasts 15s and is recast 30 to 40s after the last one began. Magic is held
// starting 5s before the earliest possible recast, so pending casts and channels land before it.
inline constexpr uint32 REAVER_ABSORPTION_DURATION_MS = 15 * IN_MILLISECONDS;
inline constexpr uint32 REAVER_ABSORPTION_MIN_RECAST_MS = 30 * IN_MILLISECONDS;
inline constexpr uint32 REAVER_MAGIC_MARGIN_MS = 5 * IN_MILLISECONDS;
inline constexpr uint32 SHADOWMOON_REAVER_CACHE_INTERVAL_MS = 1000;

GuidVector FindSisterOfPleasureGuids(Player* bot);
Unit* GetLinkedSisterOfPain(Unit* pleasure);
Unit* FindLinkedSisterOfPleasure(PlayerbotAI* botAI, Unit* pain = nullptr);
Unit* GetSkulledSisterOfPain(Player* bot);
Unit* FindEngagedSisterOfPain(PlayerbotAI* botAI);
bool IsSisterOfPainHeld(PlayerbotAI* botAI, Unit* unit);
Unit* GetSisterOfPainPetTarget(PlayerbotAI* botAI, Unit* pain, Creature* pet);

GuidVector FindShadowmoonReaverGuids(PlayerbotAI* botAI);
bool IsShadowmoonReaverUnsafeForMagic(Unit* unit);
bool IsAnyShadowmoonReaverUnsafeForMagic(PlayerbotAI* botAI);
bool PruneShadowmoonReaverAbsorptionStarts(Player* bot);
ChaoticChargeReach GetChaoticChargeReach(SpellInfo const* spellInfo);
bool IsChargeBuildingPet(Unit* unit);
Unit* FindPetTargetOtherThanReaver(PlayerbotAI* botAI);

// High Warlord Naj'entus

// Impales can overlap (every 20s, 30s stun), so use one entry per impaled player.
struct NajentusSpineAssignment
{
    ObjectGuid impaled;
    ObjectGuid remover;
};

// Needle Spine Explosion hits allies within 6 yd of each player struck.
inline constexpr float NAJENTUS_NEEDLE_SPINE_HAZARD_RADIUS = 6.0f;
inline constexpr float NAJENTUS_RANGED_SPREAD_DISTANCE = NAJENTUS_NEEDLE_SPINE_HAZARD_RADIUS + 1.0f;
// Hurl Spine (39948) counts both combat reaches.
inline constexpr float NAJENTUS_HURL_SPINE_RANGE = 25.0f;
// How far inside Hurl Spine range a thrower moves to before throwing.
inline constexpr float NAJENTUS_HURL_SPINE_APPROACH_MARGIN = 2.0f;
// A spine flies up to 1.25s and breaks the shield on impact, and the throw is a queued packet,
// so no spine is thrown within 2s after the last one to avoid wasting them.
inline constexpr uint32 NAJENTUS_HURL_SPINE_FLIGHT_MS = 2 * IN_MILLISECONDS;

inline Position const NAJENTUS_TANK_POSITION = { 438.515f, 772.436f, 11.931f };

bool IsNajentusImpaled(Player* player);
Player* FindNajentusUnassignedImpaledPlayer(Player* bot);
Player* FindNajentusSpineRemover(Player* bot, Player* impaled);
Player* GetNajentusImpaledPlayerToFree(Player* bot);
bool IsNajentusSpineThrower(Player* bot);
Player* GetNajentusSpineThrower(Player* bot);
Player* FindNajentusSpineThrower(Player* bot, Unit* najentus);
bool IsNajentusSpineInFlight(Player* bot);

// Supremus

// Ground fire: an erupting volcano or one patch of a Molten Flame trail.
struct SupremusHazard
{
    Position position;
    float damageRadius;
    float safeRadius;
    bool isVolcano;
};

enum class SupremusHazardZone : uint8
{
    Damage,
    Safe,
};

// The search is around each bot. A bot looks for a safe position up to 40 yd away, and a volcano's
// clearance reaches 18 yd past that.
inline constexpr float SUPREMUS_HAZARD_SEARCH_RADIUS = 60.0f;
inline constexpr uint32 SUPREMUS_HAZARD_CACHE_INTERVAL_MS = 200;
inline constexpr float SUPREMUS_VOLCANO_HAZARD_RADIUS = 15.0f;
// The extra 3 yd let a bot turn back before it burns when an action that doesn't check for fire,
// such as moving behind Supremus, takes it toward a volcano.
inline constexpr float SUPREMUS_VOLCANO_CLEARANCE = SUPREMUS_VOLCANO_HAZARD_RADIUS + 3.0f;
// 5 yd plus a player's 1.5 yd combat reach (1.95 yd with Bloodlust).
inline constexpr float SUPREMUS_MOLTEN_FLAME_HAZARD_RADIUS = 6.5f;
// Bots step out of the way once the fire is within 3 yd of reaching them.
inline constexpr float SUPREMUS_MOLTEN_FLAME_CLEARANCE =
    SUPREMUS_MOLTEN_FLAME_HAZARD_RADIUS + 3.0f;
// In the tank phase, a bot moving away from fire stays this close to its nearest healer, center to
// center.
inline constexpr float SUPREMUS_MAX_HEALER_DISTANCE = 35.0f;
// Supremus follows his victim when it is more than 26 yd from his center and backs away from it
// when it is less than 12.75 yd from his center. When his tank steps out of Molten Flame, it stays
// between the two so that he doesn't move.
inline constexpr float SUPREMUS_TANK_MIN_DISTANCE = 14.0f;
inline constexpr float SUPREMUS_TANK_MAX_DISTANCE = 25.0f;

// Ranged spread in the tank phase so a Molten Flame trail chasing one of them doesn't run through
// the rest.
inline constexpr float SUPREMUS_RANGED_SPREAD_DISTANCE = 6.0f;

// Supremus fixates on a new target every 10s from the start of the kite phase.
inline constexpr int64 SUPREMUS_FIXATE_INTERVAL_SECONDS = 10;
// The safety margin is added to Supremus's melee range, which is ~27 yd (combat reach of 24 yd).
// Melee range grows by 2.66 yd while he and the bot are both running, and GetMeleeRange doesn't
// include that, so the margin has to cover it.
inline constexpr float SUPREMUS_KITE_SAFETY_MARGIN = 3.0f;
// The part of the courtyard where the fixated bot kites Supremus. The Y boundaries run from the top
// of the ramp leading up into the temple to just before reaching the vestibule inside the courtyard
// gate. The X boundaries are pretty close to spanning the entire width of the courtyard.
inline constexpr float SUPREMUS_KITE_BOUNDARY_MIN_X = 587.0f;
inline constexpr float SUPREMUS_KITE_BOUNDARY_MAX_X = 820.0f;
inline constexpr float SUPREMUS_KITE_BOUNDARY_MIN_Y = 590.0f;
inline constexpr float SUPREMUS_KITE_BOUNDARY_MAX_Y = 970.0f;

inline Position const SUPREMUS_INITIAL_TANK_POSITION = { 700.678f, 698.270f, 71.514f };

bool IsSupremusKitePhase(Unit* supremus);
float GetSupremusFixateTimeRemaining(Unit* supremus);
float GetSupremusCatchDistance(Player* bot, Unit& supremus);
bool CanSupremusCatchStandingBot(Player* bot, Unit* supremus);
bool IsSupremusVolcanoErupting(Unit* volcano);
std::vector<SupremusHazard> FindSupremusHazards(Player* bot);
std::vector<SupremusHazard> const& GetSupremusHazards(PlayerbotAI* botAI);
bool IsInSupremusHazard(
    std::vector<SupremusHazard> const& hazards, float x, float y, SupremusHazardZone zone,
    float margin = 0.0f);
bool GetSupremusHazardCrossing(
    SupremusHazard const& hazard, SupremusHazardZone zone, Position const& from, float dx,
    float dy, float& entryDistance, float& exitDistance);
float GetLineLengthInSupremusHazards(
    std::vector<SupremusHazard> const& hazards, Position const& from, Position const& to,
    SupremusHazardZone zone);
bool CanMoveThroughSupremusFire(Player* bot);
bool IsSupremusReachBlockedByFire(PlayerbotAI* botAI, Unit* target, float range);
Unit* GetSupremusFireBlockedReachTarget(PlayerbotAI* botAI);

// Shade of Akama

// Shade of Akama's evade boundary (instance_black_temple.cpp), a rectangle around his room.
inline constexpr float SHADE_OF_AKAMA_BOUNDARY_MIN_X = 406.8f;
inline constexpr float SHADE_OF_AKAMA_BOUNDARY_MAX_X = 564.0f;
inline constexpr float SHADE_OF_AKAMA_BOUNDARY_MIN_Y = 327.9f;
inline constexpr float SHADE_OF_AKAMA_BOUNDARY_MAX_Y = 473.5f;
// Measured from Shade's spawn point. The evade boundary's far corners are 136 yd away.
inline constexpr float SHADE_OF_AKAMA_ADD_SEARCH_RADIUS = 140.0f;
inline constexpr uint32 SHADE_OF_AKAMA_ADD_CACHE_INTERVAL_MS = 1000;
// The move onto the platform takes a bot no closer to its target than this. Once the bot can see
// the target, it attacks, and melee move in from there. Channelers stand 5.75 yd above the lower
// floor, so a greater distance than that could stop a bot before it gets onto the platform.
inline constexpr float SHADE_OF_AKAMA_ADD_APPROACH_STOP_DISTANCE = 5.0f;

inline Position const SHADE_OF_AKAMA_SPAWN_POSITION = { 449.595f, 401.194f, 118.621f };

GuidVector FindShadeOfAkamaAddGuids(Player* bot);
GuidVector const& GetShadeOfAkamaAdds(Player* bot);
Unit* GetShadeOfAkamaKillTarget(PlayerbotAI* botAI);
bool ShouldFocusShadeOfAkamaAdds(Player* bot);

// Teron Gorefiend

// The ranged arc is centered on the tank position.
inline constexpr float GOREFIEND_RANGED_ARC_RADIUS = 12.0f;
inline constexpr float GOREFIEND_RANGED_ARC_CENTER = 0.0f; // due north
inline constexpr float GOREFIEND_RANGED_ARC_SPAN = 2.0f * static_cast<float>(M_PI) / 5.0f; // 72°

// The run from the balcony to a far corner takes about 12.5s.
inline constexpr int32 GOREFIEND_SHADOW_OF_DEATH_MOVE_MS = 15 * IN_MILLISECONDS;
// Spirit Chains and Spirit Volley hit within 12 yd of the spirit. The spirit moves to this close
// before casting (the buffer is for reaction delay and movement of Constructs).
inline constexpr float GOREFIEND_SPIRIT_AOE_DISTANCE = 10.0f;
// Spirit Lance's lowest damage. Constructs within one Lance of the highest health count as even.
inline constexpr uint32 GOREFIEND_SPIRIT_LANCE_MIN_DAMAGE = 6175;
inline constexpr uint32 GOREFIEND_CONSTRUCT_CACHE_INTERVAL_MS = 200;
// From Gorefiend's tank position, about 90 yd reaches the far corners.
inline constexpr float GOREFIEND_CONSTRUCT_SEARCH_RADIUS = 100.0f;

inline Position const GOREFIEND_TANK_POSITION  = { 597.653f, 402.284f, 187.090f };
inline Position const GOREFIEND_DEATH_POSITION = { 525.709f, 377.177f, 193.203f };

bool CastVengefulSpiritSpell(Unit* spirit, Unit* target, uint32 spellId);
GuidVector FindShadowyConstructGuids(Player* bot);
GuidVector const& GetShadowyConstructGuids(Player* bot);

// Gurtogg Bloodboil

// Bloodboil hits the 5 farthest players, and it stacks, so 3 groups of 5 ranged rotate to soak it.
// The timing allows each group's debuff to lapse by the time its turn comes again.
inline constexpr size_t GURTOGG_ROTATION_GROUP_COUNT = 3;
inline constexpr size_t GURTOGG_ROTATION_GROUP_SIZE = 5;
// Each ranged group stands in a rectangle, with its depth axis pointing toward the tank position.
// Width is across that axis and, obviously, depth along it.
inline constexpr float GURTOGG_RANGED_HALF_WIDTH = 5.0f;
inline constexpr float GURTOGG_RANGED_HALF_DEPTH = 2.0f;
// Rotation groups wait until this long after a Bloodboil lands to swap. Mostly for realism.
inline constexpr uint32 GURTOGG_ROTATION_DELAY_MS = 2 * IN_MILLISECONDS;
// During Fel Rage, Arcing Smash is a cone about 11.5 yd deep in front of Gurtogg (10 yd radius plus
// the victim's reach). He faces the Fel Rage target and chases it to 14 yd, so no part of the cone
// is more than about 14 yd from that player. Everyone else in front of him steps off his line to
// that player to keep this far away.
inline constexpr float GURTOGG_FEL_RAGE_AVOID_DISTANCE = 15.0f;
// The step goes 1 yd farther than the distance the trigger fires at, so small rounding and
// imprecision don't leave the bot just inside it, firing the trigger again.
inline constexpr float GURTOGG_FEL_RAGE_AVOID_MARGIN = 1.0f;
// Melee stand this far behind Gurtogg during Fel Rage, opposite the Fel Rage target. A bot in front
// first goes to a point this far around to his side, so it doesn't cut across his front.
inline constexpr float GURTOGG_FEL_RAGE_MELEE_DISTANCE = 5.0f;
inline constexpr float GURTOGG_FEL_RAGE_MELEE_TOLERANCE = 2.0f;
inline constexpr float GURTOGG_FEL_RAGE_MELEE_SIDE_ANGLE = 2.0f * static_cast<float>(M_PI) / 3.0f;
// For this long into Fel Rage, bots behind Gurtogg keep away too, to allow the Fel Rage target to
// reach the tank position.
inline constexpr uint32 GURTOGG_FEL_RAGE_EARLY_AVOID_MS = 5 * IN_MILLISECONDS;
// Bewildering Strike confuses his victim for 8s and switches his target to second on his threat
// list (threat is not dropped). DPS stay below 80% of the second highest tank's threat to ensure
// that a tank is targeted upon Bewildering Strike.
inline constexpr float GURTOGG_THREAT_HOLD_RATIO = 0.8f;
inline constexpr uint32 GURTOGG_TANK_THREAT_CACHE_INTERVAL_MS = 1000;

inline Position const GURTOGG_TANK_POSITION   = { 735.987f, 272.451f, 63.554f };
inline Position const GURTOGG_RANGED_POSITION = { 762.265f, 277.183f, 63.781f };
inline Position const GURTOGG_SOAKER_POSITION = { 769.348f, 280.116f, 63.780f };

Position const& GetGurtoggBloodboilPosition(Player* bot);
Player* GetGurtoggFelRageTarget(Unit* gurtogg);
bool IsGurtoggFelRageTarget(Player* player);
Position GetGurtoggFelRageMeleePosition(Player* bot, Unit& gurtogg, Unit& felRageTarget);
float FindGurtoggSecondTankThreat(Player* bot);
bool IsGurtoggThreatHoldActive(PlayerbotAI* botAI, Unit* gurtogg);
bool IsInGurtoggRectangle(Position const& point, Position const& center);
Position GetBotPointInGurtoggRectangle(Player* bot, Position const& center);

// Reliquary of Souls

// Essence of Suffering fixates the nearest enemy every 5s, so tanks above 25% HP stand closer to it
// than other melee and pets (about 10 yd). Suffering backs away from a victim within about 1.4 yd
// and chases one beyond about 10 yd, so the tank distance stays between the two.
inline constexpr float SUFFERING_TANK_MIN_HEALTH_PCT = 25.0f;
inline constexpr float SUFFERING_TANK_DISTANCE = 6.0f;
inline constexpr float SUFFERING_TANK_MAX_DISTANCE = 7.0f;
inline constexpr float SUFFERING_MELEE_DISTANCE = 10.0f;
inline constexpr float SUFFERING_MELEE_MIN_DISTANCE = 9.0f;
inline constexpr float SUFFERING_RANGED_DISTANCE = 15.0f;

// Hunters and shamans don't dispel Rune Shield until this long after each cast, so mages have a
// chance to Spellsteal it first.
inline constexpr uint32 RUNE_SHIELD_MAGE_PRIORITY_MS = 2 * IN_MILLISECONDS;

Unit* GetReliquaryEssence(Player* bot, BtNpcs essence);
bool IsReliquaryEssenceAttackable(Unit* essence);
Unit* GetReliquaryMisdirectTarget(Player* bot);
std::optional<float> GetSufferingMoveDistance(Player* bot, Unit* suffering);

// Mother Shahraz

// The tank arrives from the north statue's side, so stopping short would leave Shahraz nearer it.
inline constexpr float SHAHRAZ_TANK_POSITION_TOLERANCE = 0.5f;
// Each of the tank's steps ends at most this far past the distance at which Shahraz stops chasing
// (5.75 yd, center to center). If the tank went farther before stopping, she could run past it or
// get stuck evading. This must be more than 0.2 yd, or she might not follow, because she ignores a
// victim until it is more than 0.2 yd from where she last reacted to it.
inline constexpr float SHAHRAZ_DRAG_MARGIN = 0.3f;
// Shahraz counts as positioned, so melee DPS join the fight, once her victim is this close to the
// tank position.
inline constexpr float SHAHRAZ_POSITIONED_DISTANCE = 3.0f;
// Below this HP percent, Shahraz is considered positioned regardless of whether she is at the tank
// position. This exists so that a human tank who does not take her to the designated position
// does not cause melee DPS to wait out of range the whole fight.
inline constexpr float SHAHRAZ_MELEE_ENGAGE_HEALTH_PCT = 90.0f;
// Tanks other than Shahraz's victim stand this close to her victim to split Saber Lash. It hits her
// victim and up to two more players or pets, who have to be in front of her and within 11.5 yd of
// her victim (10 yd plus a player's 1.5 yd combat reach, 11.95 yd with Bloodlust).
inline constexpr float SHAHRAZ_ASSIST_TANK_DISTANCE = 2.0f;
// The south statue is over a bot this close to the position, but not over one much farther away.
inline constexpr float SHAHRAZ_SOUTH_STATUE_POSITION_TOLERANCE = 1.0f;
// The north statue is over a bot up to about 1 yd from the position.
inline constexpr float SHAHRAZ_NORTH_STATUE_POSITION_TOLERANCE = 0.75f;

inline Position const SHAHRAZ_TANK_POSITION         = { 960.250f, 181.750f, 192.829f };
// The tank goes through this position first so that Shahraz ends up with her back to the north
// statue, where melee DPS stand.
inline Position const SHAHRAZ_TRANSITION_POSITION   = { 948.000f, 174.000f, 193.053f };
inline Position const SHAHRAZ_SOUTH_STATUE_POSITION = { 935.020f, 175.710f, 192.821f };
inline Position const SHAHRAZ_NORTH_STATUE_POSITION = { 957.300f, 174.500f, 192.820f };

bool IsShahrazBeingPositioned(Unit* shahraz);

// Illidari Council

struct IllidariCouncilMembers
{
    Unit* gathios = nullptr;
    Unit* malande = nullptr;
    Unit* zerevor = nullptr;
    Unit* veras = nullptr;
};

inline constexpr EncounterHelpers::ClassRole ZEREVOR_MAGE_TANK_ROLE = {
    .playerClass = CLASS_MAGE,
    .role = { "class_role_zerevor_mage_tank", "Zerevor mage tank" },
    .candidate = { "class_role_class_mage", "Mage" },
};
// 125 yd extends to the outer entrance to the Council's room.
inline constexpr float COUNCIL_CLASS_ROLE_ANNOUNCE_DISTANCE = 125.0f;
// 175 yd extends to the top of the steps leading to the courtyard outside the Council's room.
inline constexpr float COUNCIL_CLASS_ROLE_REARM_DISTANCE = 175.0f;
// The Sanctuary of Shadows is below the Council's room (Z 132 at most, against 272), so nothing is
// announced below this height.
inline constexpr float COUNCIL_CLASS_ROLE_ANNOUNCE_MIN_Z = 150.0f;

inline constexpr uint32 COUNCIL_DPS_WAIT_MS = 5 * IN_MILLISECONDS; // on pull
// Tanks don't use AoE threat abilities if a council member they aren't attacking is this close to
// them or their target. None of them reach farther than 10 yd, including Death and Decay and each
// jump of Avenger's Shield.
inline constexpr float COUNCIL_AOE_THREAT_CLEARANCE = 15.0f;

// A patch hits a player whose center is within its radius plus the player's 1.5 yd combat reach
// (1.95 yd with Bloodlust), and we add another yard for good measure.
inline constexpr float COUNCIL_PATCH_MARGIN = 2.5f;
// Arcane Explosion (41524) hits everybody within 10 yd of Zerevor, center to center. His trigger to
// cast it adds both combat reaches, meaning he casts whenever anyone is within 14.65 yd (15.1 yd
// with Bloodlust). This seems like a bug, but in any case, players farther than 10 yd are not hit.
inline constexpr float ZEREVOR_ARCANE_EXPLOSION_CLEARANCE = 12.0f;
// Non-tanks closer to Zerevor than ZEREVOR_ARCANE_EXPLOSION_CLEARANCE move out to this distance.
// Bots that need to get past him also circle him at this distance.
inline constexpr float ZEREVOR_AVOID_DISTANCE = 14.0f;
// Bots go around Zerevor if a straight move would take them this close to him. This is larger than
// ZEREVOR_ARCANE_EXPLOSION_CLEARANCE because otherwise a bot's move can end right at the clearance,
// and the bot gets sent back out over and over.
inline constexpr float ZEREVOR_DETOUR_DISTANCE = 13.0f;
// Melee DPS leave Malande if Zerevor is closer to her than this, because they can be about 6 yd
// from her on the side facing him.
inline constexpr float MALANDE_ZEREVOR_CLEARANCE = 16.0f;
// A minor spread is maintained by ranged when clear of hazards to avoid the next one hitting too
// many bots at once.
inline constexpr float COUNCIL_RANGED_SPREAD_DISTANCE = 4.0f;

inline constexpr float SPELLSTEAL_RANGE = 30.0f;
// The mage tank casts Evocation only with this much time left on Dampen Magic, which reduces all
// magic damage taken by 75%. Evocation lasts 8s without haste, and the extra second covers AI ticks
// and lag.
inline constexpr int32 EVOCATION_MIN_DAMPEN_MAGIC_MS = 9 * IN_MILLISECONDS;
// The mage tank doesn't cast a spell that would leave it without mana for this many Spellsteals.
// One isn't enough because it can miss. Free spells are always allowed, so the mage tank can still
// use Evocation and its wand.
inline constexpr int32 SPELLSTEAL_RESERVE_CASTS = 2;
// HealDistance is 38.5 yd by default. This is the mage tank healer's manually imposed version.
inline constexpr float MAGE_TANK_HEALER_MAX_DISTANCE = 38.0f;
// Far enough that a Blizzard centered on the mage tank can't reach the healer: 11.5 yd (10 yd
// radius plus a player's 1.5 yd combat reach, 11.95 yd with Bloodlust), with another yard of
// margin. Flamestrike reaches no farther.
inline constexpr float MAGE_TANK_HEALER_MIN_DISTANCE = 12.5f;
// A step toward the mage tank stops here, not at MAGE_TANK_HEALER_MIN_DISTANCE, because path steps
// stop a little inside their stop distance, which would put the healer just inside the minimum. The
// extra half yard also covers path steps measured in 3D against this 2D minimum.
inline constexpr float MAGE_TANK_HEALER_STEP_STOP_DISTANCE = MAGE_TANK_HEALER_MIN_DISTANCE + 0.5f;
// If the healer's standard heals fail, it heals the mage tank directly while the mage tank's health
// is below this percent.
inline constexpr float MAGE_TANK_HEAL_PCT = 70.0f;

// Measured from Malande to find Gathios and Zerevor when she starts casting Circle of Healing. The
// Council's evade boundary is an ellipse 190 yd long, so they are never farther from her than that.
inline constexpr float COUNCIL_MEMBER_SEARCH_RADIUS = 190.0f;
// Manual delay to interrupt a Circle of Healing cast in progress.
inline constexpr int32 CIRCLE_OF_HEALING_REACTION_MS = 200;
// A ranged interrupter casting at the same time that Malande is casting Circle of Healing will stop
// its cast if it would end with less than this time left on Circle of Healing's cast.
inline constexpr int32 CIRCLE_OF_HEALING_CASTER_MARGIN_MS = 500;
inline constexpr float COUNTERSPELL_RANGE = 30.0f;
inline constexpr float WIND_SHEAR_RANGE = 25.0f;
// Mages and elemental shamans aim this far inside their interrupt's range of Malande.
inline constexpr float CIRCLE_INTERRUPTER_RANGE_MARGIN = 2.0f;
// The strategy needs extra spacing and thus assumes all elemental shamans have taken Elemental
// Reach, which is part of the standard "ele pve" bot build.
inline constexpr float ELEMENTAL_REACH_BONUS_RANGE = 6.0f;

inline std::array const GATHIOS_TANK_POSITIONS = {
    Position{ 662.977f, 296.246f, 271.688f },
    Position{ 636.238f, 283.719f, 271.629f },
    Position{ 655.571f, 261.377f, 271.687f },
    Position{ 673.789f, 274.139f, 271.689f },
};
inline Position const ZEREVOR_SPAWN_POSITION = { 700.792f, 307.192f, 277.526f };
inline std::array const ZEREVOR_TANK_POSITIONS = {
    Position{ 654.854f, 352.502f, 271.689f },
    Position{ 644.597f, 338.875f, 271.688f },
};

Unit* GetIllidariCouncilMember(Player* bot, BtNpcs member);
IllidariCouncilMembers GetIllidariCouncilMembers(Player* bot);
bool IsVerasVanished(Unit* veras);

bool UpdateIllidariCouncilClassRoleAnnouncement(PlayerbotAI* botAI);
Player* GetZerevorMageTank(Player* bot);
bool IsZerevorMageTank(Player* player);
bool IsZerevorOnMageTank(Player* bot, Unit* zerevor);
int32 GetSpellCost(Player* bot, uint32 spellId);
bool WouldSpendSpellstealReserve(Player* bot, uint32 spellId);
bool IsMageTankHealer(Player* player);
bool IsGathiosTank(Player* player);
bool IsMalandeTank(Player* player);
bool IsVerasTank(Player* player);

bool IsIllidariCouncilDpsHoldActive(Player* bot);
bool IsIllidariCouncilPetHoldActive(Player* bot);
bool IsAnotherCouncilMemberWithin(PlayerbotAI* botAI, Unit* target, float range);

bool IsTooCloseToZerevorForMelee(Player* bot, Unit* target, Unit* zerevor);
bool HasDangerousCouncilAura(Player* bot);
bool IsInZerevorPatch(Unit* zerevor, Position const& point, float margin = 0.0f);
bool IsInCouncilPatch(Position const& point, Unit* gathios, Unit* zerevor, float margin = 0.0f);
bool IsMalandeUnsafeForMelee(Unit* malande, Unit* gathios, Unit* zerevor);
bool FindZerevorAvoidPosition(Player* bot, Unit* gathios, Unit* zerevor, Position& destination);
bool IsZerevorInBotsWay(PlayerbotAI* botAI, Unit* malande, Unit* zerevor);
bool FindWayAroundZerevor(
    PlayerbotAI* botAI, IllidariCouncilMembers const& members, Position& destination);
bool IsMageTankHealerPositionSafe(Position const& point, Player* mageTank, Unit* zerevor);
bool FindMageTankHealerPosition(
    Player* bot, Player* mageTank, Unit* zerevor, Position& destination);
bool FindMalandeTankPosition(
    Player* bot, Unit* malande, Unit* gathios, Unit* zerevor, Position& destination);

bool CanInterruptCircleOfHealing(Unit* malande);
bool ShouldRangedInterruptCircleOfHealing(Unit* malande, Unit* gathios, Unit* zerevor);
bool IsCircleRangedInterrupter(Player* bot);
bool IsInMalandeInterruptPosition(PlayerbotAI* botAI, Unit* malande);
bool FindMalandeInterruptPosition(
    PlayerbotAI* botAI, IllidariCouncilMembers const& members, Position& destination);
uint32 GetReadySpellLock(Creature* pet, Unit* target);

Unit* GetCouncilPetTarget(PlayerbotAI* botAI, Creature* pet);

// Illidan Stormrage <The Betrayer>

enum class IllidanPhase : uint8
{
    None, // no Illidan, or no phase recorded
    Initial, // phase 1
    Flying, // phase 2
    Landing, // transition from Illidan flying to his landing point until he is again selectable
    Grounded, // phase 3
    Demon, // phase 4
    MaievArrival, // the scene at 30% HP, from Shadow Prison until he attacks again
    Maiev, // phase 5
    Dying, // the 1 HP death scene
};

// Damage on Illidan is held around threat resets to facilitate clean pickups, and near 30% HP in
// Demon Form (see ILLIDAN_DEMON_FORM_NO_PUSH_HEALTH_PCT).
enum class IllidanDpsHold : uint8
{
    None,
    AfterReset,      // phase 1, 3, and 5 starts: everyone but the main tank
    DemonFormStart,  // the start of Demon Form: everyone but the warlock tank
    DemonFormEnd,    // the last seconds of Demon Form: everyone
    DemonFormNoPush, // just above 30% HP in Demon Form: everyone but the warlock tank
};

// Where the main tank is dragging Illidan to in phases 1, 3, and 5.
enum class IllidanTankLead : uint8
{
    None,
    Pickup,    // straight out from near the grate center
    Opening,   // once at the pull, straight out and then clockwise 62°
    Step,      // on a Flame Crash
    StepAgain, // a second time on a Flame Crash if Illidan stops short (casting Draw Soul)
};

// The order in which ranged DPS attack Shadow Demons.
enum class ShadowDemonRank : uint8
{
    FixatedOnWarlockTank,
    Moving,
    Idle,
};

// Phase 4 positions, calculated from where Demon Form roots Illidan and the line from him through
// the grate center. Ranged DPS slots are in spell reach of him and healer and melee slots behind
// them, with healer slots on the warlock tank's side. All rows fill from the warlock tank's side
// first, to keep the raid close together and concentrate DPS on Shadow Demons.
struct DemonFormLayout
{
    Position warlockTankPosition;
    Position mainTankPickupPosition;
    Position mainTankStepInPosition;
    std::vector<Position> rangedDpsSlots;
    std::vector<Position> healerSlots;
    std::vector<Position> meleeSlots;
};

// One Shadowfiend infection, recorded by the mechanic tracker. Once the trap is assigned, hunter is
// empty if a Frost Trap already covered the position, or once the hunter has laid its trap.
struct IllidanInfection
{
    Position position;
    ObjectGuid hunterGuid = ObjectGuid::Empty;
    bool isTrapAssigned = false;
};

// The part of an Eye Blast beam's path that is still ahead of it. The clearance is how far bots
// keep from that line, or 0 if there is no beam.
struct EyeBlastDangerArea
{
    Position start;
    Position end;
    float clearance;
};

// A Shadow Demon and the player it has paralyzed and is moving to.
struct ShadowDemon
{
    ObjectGuid demonGuid = ObjectGuid::Empty;
    ObjectGuid targetGuid = ObjectGuid::Empty;
};

// EncounterHelpers::InstanceObjectList for Shadow Demons, which are kept with their targets.
struct ShadowDemonList
{
    std::optional<uint32> refreshedAt;
    std::vector<ShadowDemon> demons;
};

inline constexpr EncounterHelpers::ClassRole ILLIDAN_WARLOCK_TANK_ROLE = {
    .playerClass = CLASS_WARLOCK,
    .preferredSpec = WARLOCK_TAB_DEMONOLOGY,
    .role = { "class_role_illidan_warlock_tank", "Illidan warlock tank" },
    .candidate = { "class_role_class_warlock", "Warlock" },
    .preferredCandidate = { "class_role_class_demonology_warlock", "Demonology Warlock" },
};
// The raid has to get closer than 100 yd to Illidan to talk to Akama.
inline constexpr float ILLIDAN_CLASS_ROLE_ANNOUNCE_DISTANCE = 100.0f;
// The height of the second landings of the double stairs leading to the Temple summit.
inline constexpr float ILLIDAN_STAIRWELL_Z = 341.0f;
// Illidan's XY position is nearly identical to Zerevor's.
inline constexpr float ILLIDAN_CLASS_ROLE_REARM_DISTANCE = COUNCIL_CLASS_ROLE_REARM_DISTANCE;

inline constexpr uint32 ILLIDAN_UNIT_CACHE_INTERVAL_MS = 200;
inline constexpr uint32 ILLIDAN_INFECTED_PLAYER_CACHE_INTERVAL_MS = 200;
inline constexpr uint32 ILLIDAN_TRAP_HUNTER_CACHE_INTERVAL_MS = 1000;
inline constexpr uint32 ILLIDAN_SHADOW_DEMON_CACHE_INTERVAL_MS = 200;
// Covers the whole summit, because Shadowfiends go wherever players do. The summit's doors, its
// farthest points from the grate center, are 94 yd away. The search is around the grate center.
inline constexpr float ILLIDAN_ADD_SEARCH_RADIUS = 100.0f;
// Bots this close to Illidan move to their pull positions during his speech. Akama stands 81 yd
// from him when the raid talks to Akama to start it.
inline constexpr float ILLIDAN_SPEECH_GATHER_DISTANCE = 100.0f;

// The main tank stands only 6 yd out from Illidan, so its sideways error turns his facing (4.8° at
// most here). An infected bot that stopped short would stop nearer the raid.
inline constexpr float ILLIDAN_POSITION_TOLERANCE = 0.5f;
inline constexpr float ILLIDAN_MIN_SEGMENT_LENGTH = 0.1f;

// Phases and holds

inline constexpr float ILLIDAN_PHASE_2_HEALTH_PCT = 65.0f;
inline constexpr float ILLIDAN_PHASE_5_HEALTH_PCT = 30.0f;
inline constexpr float ILLIDAN_DPS_COOLDOWN_RELEASE_HEALTH_PCT = 62.0f;

// At the start of each humanoid phase, the main tank gets up to 3s to grab Illidan. Hunters
// misdirect onto the main tank in that time.
inline constexpr uint32 ILLIDAN_MAIN_TANK_PICKUP_MS = 3 * IN_MILLISECONDS;
// Threat resets do not drop the victim. Thus, rather than considering the tank to have aggro when
// it is the victim, require the tank to have built at least a bit of threat. This is most relevant
// for the phase 2 to 3 transition, as Illidan keeps the main tank as his victim from phase 1.
inline constexpr float ILLIDAN_TANK_AGGRO_THREAT = 2000.0f;
// Hold DPS for this long from the West Flame spawning (~0.7s before the East). This is especially
// important for the first 2s after spawn because the Flame is defensive, so it goes after whoever
// hits it first. The hold is longer than for main tank phases because Flame tanks need lots of fire
// resistance, which hurts threat generation.
inline constexpr uint32 ILLIDAN_FLAME_DPS_WAIT_MS = 6 * IN_MILLISECONDS;

// Demon Form ends, with a threat reset, this long after the transform starts (active for 60s).
inline constexpr uint32 ILLIDAN_DEMON_FORM_DURATION_MS = 72230;
// Threat is reset as the transform starts. This is an arbitrary wait that gives the warlock tank
// time to get into position and build aggro.
inline constexpr uint32 ILLIDAN_DEMON_FORM_DPS_WAIT_MS = 13 * IN_MILLISECONDS;
inline constexpr uint32 ILLIDAN_DEMON_FORM_END_HOLD_MS = 3 * IN_MILLISECONDS;
// Hunters stop misdirecting to the warlock tank this long before Demon Form ends, so Misdirection
// (30s cooldown) is ready for the main tank's pickup at the start of the next phase 3 or 5.
inline constexpr uint32 ILLIDAN_SAVE_MISDIRECTION_MS = 35 * IN_MILLISECONDS;
// Between 30% and 33% HP in Demon Form, only the warlock tank damages Illidan. Pushing him into
// phase 5 while in Demon Form is very bad because he will return to humanoid form without a threat
// wipe and will proceed to kill the warlock tank and then other ranged from phase 4 threat.
inline constexpr float ILLIDAN_DEMON_FORM_NO_PUSH_HEALTH_PCT = 33.0f;

// Immunities

// The imposed delay for bots to remove Dark Barrage, so they don't unrealistically remove it before
// the visual appears. This does cause bots to take one tick of damage (3000).
inline constexpr uint32 ILLIDAN_DARK_BARRAGE_REACTION_MS = 1500;
// If a bot is below this health, assume that an immunity move is being used to survive an imminent
// danger and thus do not cancel it.
inline constexpr float ILLIDAN_KEEP_SELF_IMMUNITY_HEALTH_PCT = 50.0f;

// Main tank

// The tank ring has a radius of 25 yd from the grate center and is where Illidan is positioned
// throughout the encounter (moving around the ring to avoid Flame Crashes).
inline constexpr float ILLIDAN_RING_RADIUS = 25.0f;
// The main tank stands 6 yd outward of Illidan for him to face away from the raid.
inline constexpr float ILLIDAN_TANK_OFFSET = 6.0f;
// After the raid is freed from Shadow Prison, Illidan is passive for another 2.83s. During that
// time, the main tank moves 6 yd inward of Illidan to be between him and the raid.
inline constexpr float ILLIDAN_MAIEV_SCENE_TANK_OFFSET = 6.0f;
// Creatures step back from a victim whose center passes inside the distance from the creature's
// center that is equal to half of the combined combat reaches. Creatures check for that distance
// every 2 to 6s (random). Illidan's combat reach is 7.5 yd, so he backs off at (7.5 + 1.5) / 2 =
// 4.5 yd, or 4.73 yd with Bloodlust. 5 yd covers both.
inline constexpr float ILLIDAN_BACK_OFF_DISTANCE = 5.0f;
// If the closest point of a main tank movement through Illidan is within ILLIDAN_BACK_OFF_DISTANCE,
// the tank aims at a point 6 yd from him instead, one 60° leg round toward its destination, so the
// tank never triggers the back step, which can cause Illidan to step past the ring and screw up the
// positioning (including leaving some ranged out of spell range).
inline constexpr float ILLIDAN_ROUND_STEP_ANGLE = 60.0f * static_cast<float>(M_PI) / 180.0f;

// At the pull, the main tank leads Illidan 62° clockwise of due north at 27 yd. This starting
// position allows phase 1 Flame Crashes to land in positions that leave phase 2 Flame tanking loops
// clear of residual Flame Crashes (which last for 2 min).
inline constexpr float ILLIDAN_OPENING_LEAD_ANGLE = -62.0f * static_cast<float>(M_PI) / 180.0f;
inline constexpr float ILLIDAN_OPENING_LEAD_RADIUS = 27.0f;
// A generous duration that stands for the pull still being in progress. The lead should be done
// well in advance, and the first Flame Crash is not cast until 25 to 30s in.
inline constexpr uint32 ILLIDAN_OPENING_LEAD_MS = 15 * IN_MILLISECONDS;
// The lead that moves Illidan away from the grate center. With Illidan under 15 yd from the center
// and no lead running, the main tank moves out to 28 yd on its own bearing (due north after a
// landing), and he follows to 22 to 28 yd out.
inline constexpr float ILLIDAN_PICKUP_DISTANCE = 15.0f;
inline constexpr float ILLIDAN_PICKUP_LEAD_RADIUS = 28.0f;
inline constexpr float ILLIDAN_LANDING_LEAD_ANGLE = 0.0f;

// A Flame Crash this close to the main tank is considered cast on it, triggering a ring move. The
// fire burns everybody within 7 yd, and the other 2 yd are a margin.
inline constexpr float ILLIDAN_FLAME_CRASH_ON_TANK_DISTANCE = 9.0f;
// On each Flame Crash, the main tank moves to the ring point this far counterclockwise of Illidan.
// Illidan chases once the main tank gets about 9.5 yd away, and the net result is that each move
// is about 25° counterclockwise around the ring.
inline constexpr float ILLIDAN_RING_LEAD_ANGLE = 35.0f * static_cast<float>(M_PI) / 180.0f;
// A cast (Draw Soul often follows a Flame Crash) can freeze him while the tank moves to the lead
// point and stops. Once the cast ends, he closes only to 9.5 yd of it, moving only about 13°
// along the tank ring and facing incorrectly as a result. Thus, a step that moves less than the
// correct case (recall about 25°) is a failure, and the main tank moves again.
inline constexpr float ILLIDAN_RING_SHORT_STEP_ANGLE = 20.0f * static_cast<float>(M_PI) / 180.0f;

// 10s before the end of phase 4, the main tank moves to the pickup position in front of the raid,
// just outside Aura of Dread and 22.5 yd from the warlock tank, to prepare for the phase 3/5
// pickup. The move from a melee slot is 23 to 43 yd. There is no Flame Burst possible within the
// final 14s of phase 4, and Shadow Demons are cleared by then, so this should be safe.
inline constexpr uint32 ILLIDAN_MAIN_TANK_MOVE_IN_MS = 10 * IN_MILLISECONDS;
inline constexpr float ILLIDAN_PICKUP_POSITION_DISTANCE = 17.0f;
inline constexpr float ILLIDAN_PICKUP_POSITION_ANGLE = 30.0f * static_cast<float>(M_PI) / 180.0f;
// For the last 1.3s of phase 4, the main tank moves in on the same bearing to 9 yd from Illidan to
// be in melee range as soon as he transforms back. This does eat one Aura of Dread tick.
inline constexpr uint32 ILLIDAN_MAIN_TANK_STEP_IN_MS = 1300;
inline constexpr float ILLIDAN_STEP_IN_POSITION_DISTANCE = 9.0f;

// Ranged, healer, and melee positions

// Phases 3 and 5: a ranged position at the grate center, 6 at 6 yd from it, and 12 at 12 yd, in
// that fill order.
inline constexpr size_t ILLIDAN_GRATE_INNER_SLOT_COUNT = 6;
inline constexpr size_t ILLIDAN_GRATE_OUTER_SLOT_COUNT = 12;
inline constexpr float ILLIDAN_GRATE_INNER_RADIUS = 6.0f;
inline constexpr float ILLIDAN_GRATE_OUTER_RADIUS = 12.0f;
inline constexpr size_t ILLIDAN_RANGED_SLOT_COUNT =
    1 + ILLIDAN_GRATE_INNER_SLOT_COUNT + ILLIDAN_GRATE_OUTER_SLOT_COUNT;

// Phase 4: 15 ranged DPS positions, 8 healer positions, and 13 melee positions.
inline constexpr size_t ILLIDAN_DEMON_RANGED_DPS_SLOT_COUNT = 15;
inline constexpr size_t ILLIDAN_HEALER_SLOT_COUNT = 8;
inline constexpr size_t ILLIDAN_MELEE_SLOT_COUNT = 13;

// Shadowfiends

// If a bot without the debuff is this close to a live Shadowfiend, the Shadowfiend is treated as
// having just spawned from that bot. Drawing its aggro would re-infect the bot, so the bot does not
// attack it, cast AoE, heal, or send a pet at it.
inline constexpr float ILLIDAN_NEW_SHADOWFIEND_DISTANCE = 8.0f;
// Below 50% HP, a Shadowfiend is considered to have built aggro on a target, reducing the risk of
// immediately infecting an adjacent bot. Thus, the bot it spawned from can act again, and melee can
// attack it if it moves into melee range.
inline constexpr float ILLIDAN_SHADOWFIEND_FINISH_HEALTH_PCT = 50.0f;
// Ranged attack a Shadowfiend only if it is farther away than this, edge to edge (its combat reach
// is 1 yd), because a closer one would reach and infect a bot that drew its aggro almost at once.
// The distance is shorter in phase 2 because the north grate stack is only about 9 yd edge to edge
// from the other two, and ranged need to attack Shadowfiends that spawn there.
inline constexpr float ILLIDAN_SHADOWFIEND_RANGED_MIN_DISTANCE = 10.0f;
inline constexpr float ILLIDAN_SHADOWFIEND_RANGED_MIN_DISTANCE_PHASE_2 = 5.0f;

// Phases 1, 3, and 5 position: on the main tank's ring, 135° counterclockwise of Illidan, past
// Draw Soul's reach along the ring (110° at 31 yd). Also far enough to be out of Shadow Blast range
// for a bot waiting out a residual phase 3/5 infection at the beginning of phase 4.
inline constexpr float ILLIDAN_INFECTION_POSITION_DISTANCE = 31.0f;
inline constexpr float ILLIDAN_INFECTION_POSITION_ANGLE =
    135.0f * static_cast<float>(M_PI) / 180.0f;
// Phase 4 position, for secondary infections (phase 4 has no primary infections): 53 yd from
// Illidan and 10° off his inward line away from the warlock tank, behind the melee.
inline constexpr float ILLIDAN_DEMON_INFECTION_POSITION_DISTANCE = 53.0f;
inline constexpr float ILLIDAN_DEMON_INFECTION_POSITION_ANGLE =
    -10.0f * static_cast<float>(M_PI) / 180.0f;

// A sprung trap at the infection position covers an infection if it outlasts the debuff by 5s. This
// essentially is the minimum acceptable duration of the slow on the Shadowfiends (design choice).
inline constexpr int32 ILLIDAN_FROST_TRAP_SLOW_MS = 5 * IN_MILLISECONDS;
// An unsprung Frost Trap within 3 yd of the infection position is considered to cover it.
inline constexpr float ILLIDAN_FROST_TRAP_DISTANCE = 3.0f;
// How far from the infection position to search for a sprung trap that covers it. The ice has a
// radius of 10 yd, or 12 yd with Glyph of Frost Trap.
inline constexpr float ILLIDAN_FROST_TRAP_ICE_SEARCH_RADIUS = 12.0f;

// Flames of Azzinoth and Eye Blast

// Assist tank indices for the Flames of Azzinoth, as numbered by IsAssistTankOfIndex, which counts
// dead tanks too. Thus, a tank keeps its own Flame if the other tank dies, and takes the dead
// tank's Flame only after its own is dead.
inline constexpr uint8 ILLIDAN_WEST_FLAME_TANK_INDEX = 0;
inline constexpr uint8 ILLIDAN_EAST_FLAME_TANK_INDEX = 1;
// The Eye Blast beam's radius, which bots keep clear of by an extra 3 yd.
inline constexpr float ILLIDAN_EYE_BLAST_HAZARD_RADIUS = 6.0f;
inline constexpr float ILLIDAN_EYE_BLAST_CLEARANCE = ILLIDAN_EYE_BLAST_HAZARD_RADIUS + 3.0f;
// A Flame tank reacts to a beam within 18 yd of it: it moves out of the beam's path, or it does not
// take a Blaze step into the path.
inline constexpr float ILLIDAN_EYE_BLAST_REACT_DISTANCE = 18.0f;
// A tank whose Flame is dead reacts from farther away, because its move back to the grate stack is
// a single long one that is not held once it has started.
inline constexpr float ILLIDAN_EYE_BLAST_GRATE_RETURN_REACT_DISTANCE = 30.0f;
// A Flame tank moving out of a beam's path avoids ending closer than this to a grate stack, so that
// a Blaze, which spawns on the tank and burns everybody within 8 yd, does not reach the stack.
inline constexpr float ILLIDAN_EYE_BLAST_GRATE_STACK_DISTANCE = 10.0f;
// To avoid the stack, the tank crosses to the other side of the path if the beam's edge is still at
// least this far from where the tank would cross, which gives it enough time to get across.
inline constexpr float ILLIDAN_EYE_BLAST_CROSSING_DISTANCE = 7.0f;

// Blaze burns everybody within 8 yd, center to center. A Flame tank on one of its steps moves to
// the next if a Blaze is within 1 yd more than that.
inline constexpr float ILLIDAN_BLAZE_HAZARD_RADIUS = 8.0f;
inline constexpr float ILLIDAN_BLAZE_CLEARANCE = ILLIDAN_BLAZE_HAZARD_RADIUS + 1.0f;

// Demon Form

// Aura of Dread hits everybody within 15 yd of Illidan every 2s, and Shadow Blast hits everybody
// within 20 yd of his victim.
inline constexpr float ILLIDAN_AURA_OF_DREAD_HAZARD_RADIUS = 15.0f;
inline constexpr float ILLIDAN_AURA_OF_DREAD_CLEARANCE =
    ILLIDAN_AURA_OF_DREAD_HAZARD_RADIUS + 2.0f;
inline constexpr float ILLIDAN_SHADOW_BLAST_HAZARD_RADIUS = 20.0f;
inline constexpr float ILLIDAN_SHADOW_BLAST_CLEARANCE = ILLIDAN_SHADOW_BLAST_HAZARD_RADIUS + 2.0f;

// The warlock tank's phase 4 position, 31 yd from Illidan and off his inward line. His reach is
// only 1.5 yd in Demon Form, so a standard 30 yd spell (like Searing Pain) has a 33 yd range.
inline constexpr float ILLIDAN_WARLOCK_POSITION_DISTANCE = 31.0f;
inline constexpr float ILLIDAN_WARLOCK_POSITION_ANGLE = 75.0f * static_cast<float>(M_PI) / 180.0f;
// When the Seed of Corruption and/or warlock tank Searing Pain action is active, use Life Tap when
// below 20% mana and above 75% HP to ensure enough mana to cast the applicable spell.
inline constexpr float ILLIDAN_LIFE_TAP_MANA_PCT = 20.0f;
inline constexpr float ILLIDAN_LIFE_TAP_HEALTH_PCT = 75.0f;

// Melee hold their chase on a Shadow Demon until it is 10 yd from Illidan, so they meet it outside
// Aura of Dread's clearance even at +15% run speed (Ret, Assassination, Unholy). Gap closers wait
// until the Demon is 3 yd past that clearance. Sprint, Dash, and Spirit Walk are blocked.
inline constexpr float ILLIDAN_SHADOW_DEMON_CHASE_DISTANCE = 10.0f;
inline constexpr float ILLIDAN_SHADOW_DEMON_GAP_CLOSER_DISTANCE =
    ILLIDAN_AURA_OF_DREAD_CLEARANCE + 3.0f;

// The actual position of an NPC_WORLD_TRIGGER (22515).
inline Position const ILLIDAN_GRATE_CENTER =           { 676.021f, 305.455f, 353.582f };

// Illidan's starting position where he kneels, holding the Skull of Gul'dan, then stands to chat.
inline Position const ILLIDAN_SPEECH_POSITION =        { 705.732f, 304.988f, 353.925f };
// The main tank waits here at the pull, 15.5 yd north of the center.
inline Position const ILLIDAN_PULL_TANK_POSITION =     { 691.521f, 305.455f, 353.790f };

inline Position const ILLIDAN_LANDING_POSITION =       { 676.648f, 304.761f, 354.189f };
// As Illidan lands, everyone waits south of the landing position (6 yd away for the main tank and
// about 23 yd away for everybody else).
inline Position const ILLIDAN_LANDING_TANK_POSITION =  { 670.648f, 304.761f, 353.920f };
inline Position const ILLIDAN_LANDING_STACK_POSITION = { 654.021f, 305.455f, 353.790f };

inline Position const ILLIDAN_N_GRATE_POSITION =       { 682.100f, 306.000f, 353.192f };
inline Position const ILLIDAN_E_GRATE_POSITION =       { 673.500f, 298.500f, 353.192f };
inline Position const ILLIDAN_W_GRATE_POSITION =       { 672.400f, 312.500f, 353.192f };
inline std::array const ILLIDAN_GRATE_POSITIONS = {
    ILLIDAN_N_GRATE_POSITION,
    ILLIDAN_E_GRATE_POSITION,
    ILLIDAN_W_GRATE_POSITION,
};

// The Flame tanks' Blaze steps, one per Flame Blast, in order. The Flame follows its tank in, so
// the tank moves from each step to the next on a line that turns the Flame Blast cone away from
// the grate stacks.
inline Position const ILLIDAN_E_GLAIVE_WAITING_POSITION = { 677.656f, 294.066f, 353.192f };
inline std::array const ILLIDAN_E_GLAIVE_TANK_POSITIONS = {
    Position{ 657.100f, 291.200f, 354.000f },
    Position{ 658.600f, 280.700f, 354.000f },
    Position{ 672.100f, 277.700f, 354.000f },
    Position{ 682.600f, 279.200f, 354.000f },
    Position{ 685.600f, 289.700f, 354.000f },
    Position{ 669.100f, 288.200f, 354.000f },
};

// The West tank starts on its inner steps to allow maximum time for phase 1 Flame Crashes to
// despawn and to ensure maximum time in range of the West stack position (so melee there can hit
// the West Flame).
inline Position const ILLIDAN_W_GLAIVE_WAITING_POSITION = { 676.102f, 316.305f, 353.192f };
inline std::array const ILLIDAN_W_GLAIVE_TANK_POSITIONS = {
    Position{ 695.700f, 311.700f, 354.000f },
    Position{ 685.200f, 320.700f, 354.000f },
    Position{ 668.700f, 323.700f, 354.000f },
    Position{ 674.700f, 332.700f, 354.000f },
    Position{ 685.200f, 331.200f, 354.000f },
    Position{ 695.700f, 325.200f, 354.000f },
};

bool UpdateIllidanClassRoleAnnouncement(PlayerbotAI* botAI);
ObjectGuid GetIllidanWarlockTankGuid(Player* player);
Player* GetIllidanWarlockTank(Player* player);
bool IsIllidanWarlockTank(Player* player);
bool IsIllidanTank(Player* player);

GuidVector FindIllidanUnitGuids(Player* bot);
GuidVector const& GetIllidanUnits(Player* bot);
Creature* GetLivingIllidanUnit(Player* bot, BtNpcs npc);
bool IsIllidanAdd(Unit* unit);

bool IsIllidanSpeechInProgress(Player* bot);
IllidanPhase GetIllidanPhase(Unit* illidan);
bool IsIllidanHumanoid(IllidanPhase phase);
bool RecordIllidanPhase(uint32 instanceId, IllidanPhase phase);
bool IsIllidanPhaseStartWithin(Unit& illidan, IllidanPhase phase, uint32 durationMs);
IllidanPhase GetIllidanPhaseBefore(Unit* illidan, IllidanPhase phase);
bool IsIllidanDemonFormEnding(Unit* illidan, uint32 durationMs);

IllidanDpsHold GetIllidanHoldWindow(Unit* illidan);
IllidanDpsHold GetIllidanDpsHold(Player* bot, Unit* illidan);
bool IsFlameOfAzzinothDpsHeld(Unit* illidan);
bool DoIllidanTanksHaveAggro(Player* bot, Unit* illidan, IllidanPhase phase);
bool IsIllidanTankAggroPending(Unit* illidan, IllidanPhase phase);
bool IsIllidanPickupPending(Player* bot, Unit* illidan);
bool IsIllidanPickupExemptTarget(Unit* target, bool isAoe);
bool IsIllidanPickupChannelHeld(Player* bot, Unit* illidan, Spell* channel);
bool ShouldIllidanPetsBePassive(Player* bot, Unit* illidan);

bool CanCastSelfImmunity(Player* bot);

bool IsOnlineOnIllidanThreatList(Unit* illidan, Player* bot);
float GetGrateAngle(Position const& position);
Position GetRingPoint(float angle, float radius);
Position GetIllidanSettlePosition(Unit& illidan);
Position GetClosestPointOnSegment(
    Position const& start, Position const& end, Position const& point);

Position GetGrateSlot(size_t slot);
DemonFormLayout GetDemonFormLayout(Unit& illidan);
int32 GetIllidanRangedIndex(Player* player, size_t slotCount, bool inDemonForm);
int32 GetIllidanHealerIndex(Player* bot, size_t slotCount);
int32 GetIllidanMeleeIndex(Player* bot, size_t slotCount);
int32 GetIllidanGrateIndex(Player* bot, Unit* illidan);
int32 GetIllidanGrateStackIndex(Player* bot);

Aura const* GetParasiticShadowfiendAura(Player* player);
bool HasParasiticShadowfiend(Player* player);
Unit* GetNearestParasiticShadowfiend(PlayerbotAI* botAI, Unit* unit);
bool IsNearNewParasiticShadowfiend(PlayerbotAI* botAI);
GuidVector FindInfectedPlayerGuids(Player* bot);

std::unordered_map<ObjectGuid, IllidanInfection> const* FindIllidanInfections(uint32 instanceId);
Position GetIllidanInfectionPosition(Unit& illidan, IllidanPhase phase);
Position GetIllidanRecordedInfectionPosition(Player* bot, Unit& illidan, IllidanPhase phase);
bool IsExemptFromIllidanInfectionRun(Unit* illidan, Player* player);
bool IsIllidanInfectionPositionKeptInFlight(Player* bot);
GuidVector FindIllidanTrapHunterGuids(Player* bot);
bool IsIllidanTrapHunterReady(Player* hunter);
bool IsIllidanTrapHunterOnDuty(Player* bot);
bool IsFrostTrapAt(Player* bot, Position const& infectionPosition, int32 minDurationMs);

bool IsWestFlameOfAzzinothTank(Player* player);
bool IsEastFlameOfAzzinothTank(Player* player);
bool IsFlameOfAzzinothTank(Player* player);
std::pair<Unit*, Unit*> GetFlamesOfAzzinoth(Player* bot);
Unit* GetAssignedFlameOfAzzinoth(Player* bot);

EyeBlastDangerArea GetEyeBlastDangerArea(Player* bot);
bool IsPositionInEyeBlastDangerArea(Position const& pos, EyeBlastDangerArea const& area);
bool IsPathInEyeBlastDangerArea(
    Position const& from, Position const& to, EyeBlastDangerArea const& area);

std::vector<ShadowDemon> FindShadowDemons(Player* bot);
std::vector<ShadowDemon> const& GetShadowDemons(Player* bot);
Unit* GetShadowDemonForRangedToAttack(PlayerbotAI* botAI, Unit* from);
Unit* GetShadowDemonMovingToWarlockTank(PlayerbotAI* botAI);
Unit* GetShadowDemonForMeleeToAttack(PlayerbotAI* botAI, Unit* from);
Unit* GetShadowDemonForPetToAttack(PlayerbotAI* botAI, Creature* pet);
bool IsTargetingShadowDemon(PlayerbotAI* botAI);
bool CastIllidanLifeTapIfLow(PlayerbotAI* botAI);

// Shared encounter state

struct BtInstanceState
{
    std::optional<uint32> bossPullMs;
    std::optional<std::vector<NajentusSpineAssignment>> najentusSpineAssignments;
    std::optional<ObjectGuid> najentusSpineThrower;
    std::optional<uint32> najentusSpineThrowMs;
    EncounterHelpers::InstanceObjectList shadeOfAkamaAdds;
    EncounterHelpers::InstanceObjectList gorefiendConstructs;
    std::optional<uint32> councilDpsWaitStartMs;
    std::optional<IllidanPhase> illidanLastPhase;
    std::optional<IllidanPhase> illidanPreviousPhase;
    std::optional<uint32> illidanPhaseStartMs;
    std::optional<uint32> illidanFlamePhaseStartMs;
    std::optional<ObjectGuid> eastFlameGuid;
    std::optional<ObjectGuid> westFlameGuid;
    std::optional<IllidanPhase> illidanTankAggroPhase;
    std::optional<std::unordered_map<ObjectGuid, IllidanInfection>> illidanInfections;
    EncounterHelpers::InstanceObjectList illidanUnits;
    ShadowDemonList illidanShadowDemons;
    EncounterHelpers::ClassRoleAssignment zerevorMageTank;
    EncounterHelpers::ClassRoleAssignment illidanWarlockTank;
};

bool UpdateBtClassRoles(PlayerbotAI* botAI);
BtInstanceState& BtState(uint32 instanceId);
BtInstanceState* FindBtState(uint32 instanceId);
bool BtResetInstance(uint32 instanceId);

}

#endif
