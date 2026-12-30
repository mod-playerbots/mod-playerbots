/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPSHARED_H
#define PLAYERBOTS_SWPSHARED_H

#include "Common.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <optional>
#include <type_traits>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace SwpHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from sunwell_plateau.h, matching DungeonEncounter.dbc's encounterIndex.
enum class SwpBosses : uint32
{
    DATA_KALECGOS                   = 0,
    DATA_BRUTALLUS                  = 1,
    DATA_FELMYST                    = 2,
    DATA_EREDAR_TWINS               = 3,
    DATA_MURU                       = 4,
    DATA_KILJAEDEN                  = 5,
};

// Object data keys from sunwell_plateau.h, under which the instance script records objects.
enum class SwpObjectData : uint32
{
    // Kil'jaeden <The Deceiver>
    DATA_DRAGON_ORB_1               = 14,
    DATA_DRAGON_ORB_2               = 15,
    DATA_DRAGON_ORB_3               = 16,
    DATA_DRAGON_ORB_4               = 17,
};

enum class SwpSpells : uint32
{
    // Trash - Apocalypse Guard
    SPELL_INFERNAL_DEFENSE              = 46287, // At 20% health; immune to all but holy damage

    // Kalecgos
    SPELL_KALECGOS_BANISH               = 44836, // Kalecgos and Sathrovarr at 1%
    SPELL_SPECTRAL_BLAST_PORTAL         = 44866,
    SPELL_SPECTRAL_EXHAUSTION           = 44867,
    SPELL_ARCANE_BUFFET                 = 45018,
    SPELL_CURSE_OF_BOUNDLESS_AGONY      = 45032,
    SPELL_CURSE_OF_BOUNDLESS_AGONY_JUMP = 45034, // Cast on the next player when the curse ends
    SPELL_TELEPORT_SPECTRAL             = 46019,
    SPELL_SPECTRAL_REALM                = 46021,

    // Brutallus
    SPELL_BERSERK                       = 26662, // Enrage after 6 minutes
    SPELL_METEOR_SLASH                  = 45150, // 120° cone
    SPELL_BURN                          = 46394, // Spread radius is 2 yd, no combat reaches added

    // Felmyst
    SPELL_SUMMON_DEMONIC_VAPOR          = 45391,
    SPELL_FELMYST_SPEED_BURST           = 45495,
    SPELL_ENCAPSULATE                   = 45661,
    SPELL_FOG_OF_CORRUPTION_CHARM       = 45717,
    SPELL_GAS_NOVA                      = 45855,

    // Eredar Twins
    SPELL_SHADOWFURY                    = 45270, // Shadow Image; the stun is magic and dispellable
    SPELL_CONFLAGRATION                 = 45342,
    SPELL_FLAME_TOUCHED                 = 45348,
    SPELL_EMPOWER                       = 45366,
    SPELL_FLAME_SEAR                    = 46771,

    // M'uru
    SPELL_DARKNESS                      = 45996,
    SPELL_DARKNESS_PRE_EFFECT           = 45999,
    SPELL_SHADOW_BOLT_VOLLEY            = 46082,
    SPELL_FEL_FIREBALL                  = 46101,
    SPELL_SPELL_FURY                    = 46102,
    SPELL_FLURRY                        = 46160,
    SPELL_VOID_ZONE_VISUAL              = 46265,

    // Kil'jaeden <The Deceiver>
    SPELL_FIRE_BLOOM                    = 45641,
    SPELL_VENGEANCE_OF_THE_BLUE_FLIGHT  = 45839,
    SPELL_SHIELD_OF_THE_BLUE            = 45848,
    SPELL_DRAGON_BREATH_HASTE           = 45856,
    SPELL_DRAGON_BREATH_REVITALIZE      = 45860,
    SPELL_DARKNESS_OF_A_THOUSAND_SOULS  = 46605,
    SPELL_SHADOW_SPIKE                  = 46680,

    // Death Knight
    SPELL_STRANGULATE                   = 47476,
    SPELL_MIND_FREEZE                   = 47528,

    // Hunter
    SPELL_SILENCING_SHOT                = 34490,

    // Mage
    SPELL_COUNTERSPELL                  = 2139,
    SPELL_SPELLSTEAL                    = 30449,

    // Paladin
    SPELL_CLEANSE                       = 4987,

    // Priest
    SPELL_DISPEL_MAGIC_RANK_1           = 527,
    SPELL_SHADOWFORM                    = 15473,
    SPELL_SILENCE                       = 15487,
    SPELL_MASS_DISPEL                   = 32375,

    // Rogue
    SPELL_KICK                          = 1766,
    SPELL_VANISH_RANK_1                 = 1856, // All ranks share one category cooldown
    SPELL_DISMANTLE                     = 51722,

    // Shaman
    SPELL_PURGE_RANK_1                  = 370,
    SPELL_CLEANSE_SPIRIT                = 51886, // Restoration talent; removes curses
    SPELL_WIND_SHEAR                    = 57994,

    // Warlock
    SPELL_SHADOWFURY_RANK_1             = 30283,
    SPELL_METAMORPHOSIS                 = 47241,

    // Warlock (Felhunter)
    SPELL_SPELL_LOCK_RANK_1             = 19244,
    SPELL_SPELL_LOCK_RANK_2             = 19647,

    // Warrior
    SPELL_SHIELD_BASH                   = 72,
    SPELL_DISARM                        = 676,
    SPELL_BERSERKER_STANCE              = 2458,
    SPELL_PUMMEL                        = 6552,
    SPELL_CONCUSSION_BLOW               = 12809,

    // Tauren
    SPELL_WAR_STOMP                     = 20549,
};

enum class SwpNpcs : uint32
{
    // Trash
    NPC_APOCALYPSE_GUARD         = 25593,
    NPC_VOLATILE_FIEND           = 25851,

    // Kalecgos
    NPC_KALECGOS_DRAGON          = 24850,
    NPC_KALECGOS_HUMANOID        = 24891,

    // Brutallus
    NPC_BRUTALLUS                = 24882,

    // Felmyst
    NPC_FELMYST                  = 25038,
    NPC_DEMONIC_VAPOR            = 25265, // The beam targets this trigger NPC as it chases a player
    NPC_DEMONIC_VAPOR_TRAIL      = 25267,
    NPC_UNYIELDING_DEAD          = 25268,

    // Eredar Twins
    NPC_GRAND_WARLOCK_ALYTHESS   = 25166,

    // M'uru
    NPC_MURU                     = 25741,
    NPC_DARK_FIEND               = 25744,
    NPC_VOID_SENTINEL            = 25772,
    NPC_SHADOWSWORD_BERSERKER    = 25798,
    NPC_SHADOWSWORD_FURY_MAGE    = 25799,
    NPC_VOID_SPAWN               = 25824,
    NPC_ENTROPIUS                = 25840,
    NPC_SINGULARITY              = 25855,
    NPC_DARKNESS                 = 25879,

    // Kil'jaeden <The Deceiver>
    NPC_KILJAEDEN                = 25315,
    NPC_SHIELD_ORB               = 25502,
    NPC_HAND_OF_THE_DECEIVER     = 25588,
    NPC_KILJAEDEN_CONTROLLER     = 25608,
    NPC_POWER_OF_THE_BLUE_FLIGHT = 25653,
    NPC_SINISTER_REFLECTION      = 25708,
    NPC_ARMAGEDDON_TARGET        = 25735,

    // Pets that PetAI keeps at spell range while they have mana to cast
    NPC_IMP                      = 416,
    NPC_WATER_ELEMENTAL_TEMP     = 510,
    NPC_WATER_ELEMENTAL_PERM     = 37994,
};

enum class SwpObjects : uint32
{
    // Kalecgos
    GO_SPECTRAL_RIFT = 187055,

    // Eredar Twins
    GO_BLAZE         = 187366,
};

// Shared

inline constexpr float PATH_STEP_DISTANCE = 3.5f;
inline constexpr float PATH_BACKWARD_STEP_DISTANCE = 2.25f;
inline constexpr float SWP_ARRIVAL_DISTANCE = 2.0f;
inline constexpr uint32 MIN_GLOBAL_COOLDOWN_MS = 1000; // Spell.cpp MIN_GCD
// If a non-tank bot is below this health, assume that an immunity move is being used to survive an
// imminent danger and thus do not cancel it.
inline constexpr float KEEP_SELF_IMMUNITY_HEALTH_PCT = 50.0f;
inline constexpr float SHOCKWAVE_CONE_ARC = static_cast<float>(M_PI) / 2.0f;
// Brutallus and Felmyst are fought within this 2D distance of DEAD_SCAR_CENTER; Felmyst's vapor
// routes reach 57 yd from it.
inline constexpr float DEAD_SCAR_RADIUS = 65.0f;

// The location of a large, infamous crate, half-buried in the ground, centrally located in the Dead
// Scar and near Brutallus's starting position. It can interfere with Brutallus positioning and
// Felmyst vapor and fog avoidance, and it is the bane of this strategy and retail players alike.
inline Position const DEAD_SCAR_CRATE_POSITION = { 1482.8f, 591.4f, 23.4f };
// Midway between Felmyst's landing positions.
inline Position const DEAD_SCAR_CENTER = { 1473.350f, 611.052f, 21.637f };

Unit* GetSwpBoss(Player* bot, SwpBosses boss);
uint32 GetCancelableSelfImmunity(Player* bot);
uint32 GetManualCastCooldown(uint32 spellId);
bool GetTankPathStep(
    Player* bot, Position const& position, float arrivalDist, Unit* tankedUnit, float& stepX,
    float& stepY, bool& backwards);
Position ClosestPointOnSegment(
    Position const& position, Position const& start, Position const& end);
bool IsLastStepInProgress(Player* bot, std::optional<uint32> const& lastStepMs);

// Trash

// Volatile Fiends: one entry, two types (and not to be confused with Volatile Felfire Fiends):
// (1) a gauntlet (summoned) fiend explodes 2s after it engages, dealing from itself and every other
// mob in combat reach (!) 6013+ fire damage within 12 yd of their centers, and
// (2) a static fiend explodes on death, dealing 2025+ fire damage within 10 yd of its center.

inline constexpr uint32 VOLATILE_FIEND_CACHE_INTERVAL_MS = 200;
// A fiend's aggro radius against a level 70 player.
inline constexpr float VOLATILE_FIEND_AGGRO_RADIUS = 21.0f;
inline constexpr float VOLATILE_FIEND_CLEARANCE = VOLATILE_FIEND_AGGRO_RADIUS + 1.0f;
inline constexpr float VOLATILE_FIEND_APPROACH_SUPPRESSION_RADIUS =
    VOLATILE_FIEND_AGGRO_RADIUS + 5.0f;
inline constexpr float VOLATILE_FIEND_SEARCH_RADIUS = 35.0f;

// GAUNTLET_PATH_RADIUS around GAUNTLET_CENTER measures the smallest sphere holding every point of
// the gauntlet fiends' path and their Shadowsword Commander summoner.
inline constexpr float GAUNTLET_PATH_RADIUS = 82.4f;
inline constexpr float GAUNTLET_RADIUS = GAUNTLET_PATH_RADIUS + VOLATILE_FIEND_AGGRO_RADIUS;

inline Position const GAUNTLET_CENTER = { 1628.0f, 536.0f, 59.6f };

bool IsNearGauntlet(Player* bot);
GuidVector FindGauntletVolatileFiendGuids(Player* bot);
Creature* GetNearestVolatileFiend(PlayerbotAI* botAI);
bool IsVolatileFiendInterceptor(Player* bot);

// Apocalypse Guards

Unit* GetInfernalDefenseGuard(PlayerbotAI* botAI);

}

#endif
