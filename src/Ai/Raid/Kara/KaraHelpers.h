/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_KARAHELPERS_H
#define PLAYERBOTS_KARAHELPERS_H

#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

class Aura;
class Player;
class PlayerbotAI;
class Unit;

namespace KaraHelpers
{

struct KaraInstanceState;

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from karazhan.h, matching DungeonEncounter.dbc's encounterIndex.
enum class KaraBosses : uint32
{
    DATA_ATTUMEN           = 0,
    DATA_MOROES            = 1,
    DATA_MAIDEN            = 2,
    DATA_OPERA_PERFORMANCE = 3,
    DATA_CURATOR           = 4,
    DATA_TERESTIAN         = 5,
    DATA_ARAN              = 6,
    DATA_NETHERSPITE       = 7,
    // DATA_CHESS_EVENT    = 8, // No strategy
    DATA_MALCHEZAAR        = 9,
    DATA_NIGHTBANE         = 10,
};

enum class KaraSpells : uint32
{
    // Trash
    SPELL_WARP_BREACH             = 29919,

    // Maiden of Virtue
    SPELL_REPENTANCE              = 29511,

    // The Big Bad Wolf
    SPELL_LITTLE_RED_RIDING_HOOD  = 30756,
    SPELL_GOBLIN_ROCKET_BOOTS     = 8892,  // the Little Red Riding Hood speed cheat (70% vs. 50%)

    // The Wizard of Oz
    SPELL_BURNING_STRAW           = 31075,

    // The Curator
    SPELL_CURATOR_EVOCATION       = 30254,

    // Terestian Illhoof
    SPELL_BROKEN_PACT             = 30065, // on Terestian from Kil'rek's death to his return
    SPELL_SACRIFICE               = 30115, // on the player until the Demon Chains are destroyed

    // Shade of Aran
    SPELL_FLAME_WREATH_CAST       = 30004,
    SPELL_FLAME_WREATH_AURA       = 29946,
    SPELL_ARAN_BLIZZARD           = 29951,
    SPELL_ARAN_ARCANE_EXPLOSION   = 29973,
    SPELL_ARAN_FIREBALL           = 29953,
    SPELL_ARAN_FROSTBOLT          = 29954,
    SPELL_ARAN_ARCANE_MISSILES    = 29955,

    // Netherspite
    SPELL_RED_BEAM_DEBUFF         = 30421, // "Nether Portal - Perseverence" (player aura)
    SPELL_GREEN_BEAM_DEBUFF       = 30422, // "Nether Portal - Serenity" (player aura)
    SPELL_BLUE_BEAM_DEBUFF        = 30423, // "Nether Portal - Dominance" (player aura)
    SPELL_NETHER_EXHAUSTION_RED   = 38637,
    SPELL_NETHER_EXHAUSTION_GREEN = 38638,
    SPELL_NETHER_EXHAUSTION_BLUE  = 38639,
    SPELL_VERTEX_SHADE_BLACK      = 39833, // on Netherspite during his banish phase

    // Prince Malchezaar
    SPELL_ENFEEBLE                = 30843,
    SPELL_SHADOW_NOVA             = 30852,

    // Nightbane
    SPELL_CHARRED_EARTH           = 30129,
    SPELL_RAIN_OF_BONES           = 37098, // the channel; its ticks are 37091

    // Hunter
    SPELL_FEIGN_DEATH             = 5384,

    // Shaman
    SPELL_TREMOR_TOTEM            = 8143,
    SPELL_GROUNDING_TOTEM         = 8177,

    // Warlock
    SPELL_BANISH_RANK_1           = 710,
    SPELL_BANISH_RANK_2           = 18647,

    // Warrior
    SPELL_INTERVENE               = 3411,
    SPELL_CONCUSSION_BLOW         = 12809,
    SPELL_SHOCKWAVE               = 46968,

    // Tauren
    SPELL_WAR_STOMP               = 20549,
};

enum class KaraNpcs : uint32
{
    // Trash
    NPC_MANA_WARP                    = 16530,

    // Attumen the Huntsman
    NPC_ATTUMEN_THE_HUNTSMAN_MOUNTED = 16152,

    // Moroes <Tower Steward>
    NPC_LADY_KEIRA_BERRYBUCK         = 17007,
    NPC_LADY_CATRIONA_VON_INDI       = 19872,
    NPC_LORD_CRISPIN_FERENCE         = 19873,
    NPC_BARON_RAFE_DREUGER           = 19874,
    NPC_BARONESS_DOROTHEA_MILLSTIPE  = 19875,
    NPC_LORD_ROBIN_DARIS             = 19876,

    // Romulo and Julianne
    NPC_ROMULO                       = 17533,
    NPC_JULIANNE                     = 17534,

    // The Wizard of Oz
    NPC_DOROTHEE                     = 17535,
    NPC_STRAWMAN                     = 17543,
    NPC_ROAR                         = 17546,
    NPC_TINHEAD                      = 17547,
    NPC_TITO                         = 17548,

    // Terestian Illhoof
    NPC_TERESTIAN_ILLHOOF            = 15688,
    NPC_KILREK                       = 17229,
    NPC_DEMON_CHAINS                 = 17248,
    NPC_FIENDISH_IMP                 = 17267,

    // Shade of Aran
    NPC_CONJURED_ELEMENTAL           = 17167,

    // Netherspite
    NPC_VOID_ZONE                    = 16697,
    NPC_GREEN_PORTAL                 = 17367, // "Nether Portal - Serenity <Healing Portal>"
    NPC_BLUE_PORTAL                  = 17368, // "Nether Portal - Dominance <Damage Portal>"
    NPC_RED_PORTAL                   = 17369, // "Nether Portal - Perseverence <Tanking Portal>"

    // Prince Malchezaar
    NPC_NETHERSPITE_INFERNAL         = 17646,

    // Nightbane
    NPC_RESTLESS_SKELETON            = 17261,
};

// Shared

inline constexpr float KARA_ARRIVAL_DISTANCE = 2.0f;

Unit* GetKaraBoss(Player* bot, KaraBosses boss);
Unit* GetOperaActor(Player* bot, std::string_view name);

bool IsKarazhanFearCasterActive(Player* bot);

// Trash (Mana Warps)

struct ManaWarpStun
{
    EncounterHelpers::SpellReach reach;
    float approachDistance = 0.0f;
};

// At 10% HP, a Mana Warp casts Warp Breach (1s cast), which deals 5,000+ damage to everybody within
// 45 yd. It dies 2.5s after it reaches 10%, even if the cast is stopped. Interrupts don't work, but
// stuns do. If it is stunned at 10%, it retries the cast every 1.2s, so a stun that lasts through
// the first retry doesn't leave enough time to finish the cast. A stun during the cast also stops
// it for good. Bots start stunning at 20% so that the stun is already on at 10%.
inline constexpr float MANA_WARP_WARP_BREACH_HEALTH_PCT = 10.0f;
inline constexpr float MANA_WARP_STUN_HEALTH_PCT = 20.0f;
// At or below this, a DPS bot with a stun casts nothing else while targeting a Mana Warp, so its
// global cooldown is free at 20%. Rogues and cat druids build combo points first.
inline constexpr float MANA_WARP_STAND_BY_HEALTH_PCT = 30.0f;
// War Stomp has a 0.5s cast, so other stunners leave its target alone until it lands.
inline constexpr uint32 WAR_STOMP_CAST_MS = 500;
inline constexpr uint32 WAR_STOMP_CLAIM_MS = WAR_STOMP_CAST_MS + 200;
// A bot too far away to stun moves to MANA_WARP_STUN_APPROACH_MARGIN inside these distances, center
// to center. The stuns actually reach a little farther because their ranges also add combat reach.
// MELEE_STUN_REACH is for Kidney Shot, Bash, Maim, Concussion Blow, and Shockwave (a 10 yd cone, so
// it reaches about twice as far).
inline constexpr float MELEE_STUN_REACH = 5.0f;
inline constexpr float SHOCKWAVE_CONE_ARC = static_cast<float>(M_PI) / 2.0f;
inline constexpr float HAMMER_OF_JUSTICE_REACH = 10.0f;
inline constexpr float SHADOWFURY_REACH = 30.0f;
inline constexpr float WAR_STOMP_RADIUS = 8.0f;
inline constexpr float MANA_WARP_STUN_APPROACH_MARGIN = 1.0f;
// The nine Mana Warps spawn in four packs within 30 yd of MANA_WARP_PACKS_CENTER, so 60 yd covers
// anywhere the raid is likely to fight them.
inline constexpr float MANA_WARP_PACKS_RADIUS = 60.0f;

inline Position const MANA_WARP_PACKS_CENTER = { -11326.0f, -1781.0f, 179.8f };

bool IsNearManaWarpPacks(Player* bot);
ManaWarpStun GetManaWarpStun(PlayerbotAI* botAI);
Unit* GetManaWarpToStun(PlayerbotAI* botAI);
void ClaimManaWarpForWarStomp(Unit* warp);
Unit* GetManaWarpToStunNext(PlayerbotAI* botAI);

// Attumen the Huntsman

// Shadow Cleave hits the tank and up to two more players within 10 yd of the tank who are in front
// of Attumen. Cleaves add the player's 1.5 yd combat reach (1.95 yd with Bloodlust) to that.
inline constexpr float SHADOW_CLEAVE_JUMP_RADIUS = 10.0f;
// Intangible Presence curses everybody within 10 yd of Attumen, center to center.
inline constexpr float INTANGIBLE_PRESENCE_RADIUS = 10.0f;
inline constexpr float ATTUMEN_HAZARD_CLEARANCE = 1.0f;
inline constexpr uint32 ATTUMEN_MOUNTED_DPS_HOLD_MS = 8 * IN_MILLISECONDS;
// How far behind mounted Attumen bots stack, center to center. He doesn't Charge players within
// 8 yd of him, edge to edge, which is 11.75 yd center to center (12.2 yd with Bloodlust) because
// his combat reach is 2.25 yd. Hunters can't shoot within melee range, which is 5.08 yd (5.53 yd
// with Bloodlust), so they stand between the two.
inline constexpr float ATTUMEN_STACK_DISTANCE = 3.0f;
inline constexpr float ATTUMEN_HUNTER_STACK_DISTANCE = 8.5f;
inline constexpr float ATTUMEN_STACK_TOLERANCE = 0.3f;
inline Position const ATTUMEN_TANK_POSITION = { -11123.762f, -1926.619f, 49.215f };

bool IsAttumenMounted(Unit* midnight);
Unit* GetMountedAttumen(Player* bot);
std::optional<Position> GetAttumenStackPosition(Player* bot, Unit* attumen);
bool IsAttumenDpsHeld(Player* bot);

// Moroes <Tower Steward>

// Measured from MOROES_ROOM_CENTER. Moroes evades if a guest goes through either door of his room,
// and no part of the room inside the doors is more than 51 yd from its center.
inline constexpr float MOROES_GUEST_SEARCH_RADIUS = 55.0f;
inline constexpr uint32 MOROES_GUEST_CACHE_INTERVAL_MS = 1000;

inline Position const MOROES_ROOM_CENTER = { -10983.0f, -1911.5f, 79.1f };

// Listed in kill order.
inline std::vector<uint32> const MOROES_GUEST_ENTRIES = {
    Id(KaraNpcs::NPC_BARONESS_DOROTHEA_MILLSTIPE),
    Id(KaraNpcs::NPC_LADY_CATRIONA_VON_INDI),
    Id(KaraNpcs::NPC_LADY_KEIRA_BERRYBUCK),
    Id(KaraNpcs::NPC_BARON_RAFE_DREUGER),
    Id(KaraNpcs::NPC_LORD_ROBIN_DARIS),
    Id(KaraNpcs::NPC_LORD_CRISPIN_FERENCE),
};

GuidVector FindMoroesGuestGuids(Player* bot);

// Maiden of Virtue

// The tank drags Maiden by backing out this far past the distance at which she stops chasing (6.8
// yd, center to center). That's still in melee range, where she runs at the tank itself until she
// is back in range and the tank has stopped. She checks for that every 400ms, so at 12 yd/s, she
// moves up to about 5 yd each time.
inline constexpr float MAIDEN_OF_VIRTUE_DRAG_MARGIN = 0.3f;
// This must be more than 0.2 yd smaller than the margin, or the tank could stop before Maiden
// follows, because she ignores a victim until it is more than 0.2 yd from where she last reacted
// to it.
inline constexpr float MAIDEN_OF_VIRTUE_DRAG_ARRIVAL_DISTANCE = 0.05f;
// The tank stops dragging once Maiden is this close to her position. If this were much smaller,
// she could run past it and out the other side, and the tank would drag her back and forth. At 5
// yd, the nearest ranged position is still 14.5 yd from her, outside of Holy Ground.
inline constexpr float MAIDEN_OF_VIRTUE_BOSS_ARRIVAL_DISTANCE = 5.0f;
// Holy Ground hits everybody within 12 yd of Maiden, center to center, every 2s. The damage breaks
// Repentance, so the tank moves her close enough to a stunned healer to hit them with it.
inline constexpr float HOLY_GROUND_RADIUS = 12.0f;
inline constexpr float MAIDEN_REPENTANCE_BREAK_DISTANCE = HOLY_GROUND_RADIUS - 1.0f;

// Maiden's spawn point. The ranged positions are a ring around it.
inline Position const MAIDEN_OF_VIRTUE_TANKING_POSITION = { -10945.881f, -2103.782f, 92.712f };
inline std::array const MAIDEN_OF_VIRTUE_RANGED_POSITIONS = {
    Position{ -10959.242f, -2119.617f, 92.180f }, // SE (opposite entrance)
    Position{ -10944.495f, -2123.857f, 92.180f }, // E
    Position{ -10966.017f, -2105.288f, 92.175f }, // S
    Position{ -10931.178f, -2116.580f, 92.179f }, // NE
    Position{ -10960.912f, -2090.437f, 92.179f }, // SW
    Position{ -10925.828f, -2102.425f, 92.180f }, // N
    Position{ -10947.590f, -2082.815f, 92.180f }, // W
    Position{ -10933.089f, -2088.502f, 92.180f }, // NW (entrance)
};

Player* GetNearestRepentantHealer(Player* bot, Unit* maiden);

// The Big Bad Wolf

struct BigBadWolfRunPlan
{
    uint8 index = 0;
    int32 direction = 1;
};

// The bot turns toward the next point once it is this close to the current one, which is one step.
inline constexpr float BIG_BAD_WOLF_RUN_TURN_DISTANCE = 3.5f;
// If it's been this long since the bot's last step, it either just became Red Riding Hood or was
// feared or stunned, so it plans a new run.
inline constexpr uint32 BIG_BAD_WOLF_RUN_RESTART_MS = 1000;
inline constexpr int32 BIG_BAD_WOLF_PROTECT_REACTION_MS = 500;
inline constexpr float INTERVENE_MIN_RANGE = 8.0f;
// Paladins save Hand of Protection for the last 10s of Red Riding Hood because that's how long it
// lasts (rank 3). They use it sooner if the target is below 50% HP because each hit does 6.8-9.6k
// damage (Red Riding Hood reduces armor to 0).
inline constexpr int32 HAND_OF_PROTECTION_DURATION_MS = 10 * IN_MILLISECONDS;
inline constexpr float BIG_BAD_WOLF_PROTECT_HEALTH_PCT = 50.0f;
// The front-left corner of the stage, to allow a better starting position for the run.
inline Position const BIG_BAD_WOLF_TANK_POSITION = { -10913.391f, -1773.508f, 90.477f };
// Points near the stage edge, all the way around, clear of trees and in front of the backdrop.
inline std::array const BIG_BAD_WOLF_RUN_POSITIONS = {
    Position{ -10873.346f, -1767.691f, 90.477f },
    Position{ -10873.569f, -1760.625f, 90.477f },
    Position{ -10876.827f, -1753.725f, 90.477f },
    Position{ -10883.397f, -1751.176f, 90.477f },
    Position{ -10893.279f, -1750.877f, 90.477f },
    Position{ -10901.284f, -1750.492f, 90.477f },
    Position{ -10908.019f, -1751.260f, 90.477f },
    Position{ -10912.599f, -1754.285f, 90.477f },
    Position{ -10913.570f, -1761.219f, 90.477f },
    Position{ -10912.652f, -1768.362f, 90.477f },
    Position{ -10908.455f, -1775.869f, 90.477f },
    Position{ -10899.897f, -1780.339f, 90.477f },
    Position{ -10888.966f, -1781.551f, 90.477f },
    Position{ -10879.527f, -1778.071f, 90.477f },
};

bool IsLittleRedRidingHood(Player* bot);
uint8 GetNextBigBadWolfRunIndex(uint8 index, int32 direction);
BigBadWolfRunPlan GetBigBadWolfRunPlan(Player* bot, Unit& wolf, float seconds);
Player* GetBigBadWolfRedHood(Unit* wolf);
Player* GetBigBadWolfTargetToProtect(Unit* wolf);

// Romulo and Julianne

// In the last phase, once one of them goes down, the other must also be down 10s later, or the
// first one revives at full health. To keep their health close, the skull moves to whichever one is
// ahead by more than this.
inline constexpr uint32 ROMULO_AND_JULIANNE_HEALTH_GAP = 25000;

bool IsJulianneDrinkingPoison(Unit* unit);

// The Wizard of Oz

// Every fire spell that hits Strawman has a 10% chance to disorient him for 6s (Burning Straw), so
// mages cast Scorch on him.
inline constexpr float SCORCH_RANGE = 30.0f;
// A mage that is out of range moves this far inside of it.
inline constexpr float SCORCH_APPROACH_MARGIN = 2.0f;
// Listed in kill order.
inline std::array const OZ_TARGETS = {
    "dorothee",
    "tito",
    "roar",
    "strawman",
    "tinhead",
};

// The Curator

// Arcing Sear jumps up to 13 yd between players, center to center (13.9 yd with Bloodlust).
// Requiring that great of a spread is impractical, so we enforce a smaller spread to at least
// reduce the jumps.
inline constexpr float CURATOR_RANGED_SPREAD_DISTANCE = 7.0f;
// Toward the far end of the Menagerie, near the Library entrance, in the middle of the corridor.
inline Position const CURATOR_TANK_POSITION = { -11139.463f, -1884.645f, 165.765f };

// Terestian Illhoof

// Measured from Terestian's spawn point. Demon Chains appear within 10 yd of it. Kil'rek can go
// anywhere the raid does, and the farthest part of the room is the doorway, 53 yd away.
inline constexpr float TERESTIAN_ADD_SEARCH_RADIUS = 60.0f;
inline constexpr uint32 TERESTIAN_ADDS_CACHE_INTERVAL_MS = 200;

inline Position const TERESTIAN_SPAWN_POSITION = { -11240.600f, -1704.270f, 179.320f };

bool IsTerestianSacrificeActive(Player* bot);
GuidVector FindTerestianAddGuids(Player* bot);

// Shade of Aran

// Arcane Explosion hits everybody within 21 yd of Aran, center to center.
inline constexpr float ARAN_ARCANE_EXPLOSION_HAZARD_RADIUS = 21.0f;
inline constexpr float ARAN_ARCANE_EXPLOSION_CLEARANCE = ARAN_ARCANE_EXPLOSION_HAZARD_RADIUS + 1.0f;
// Right before Arcane Explosion, Aran pulls everybody on top of him with Attract Magic. MoveAway
// would then send all of the bots in the same direction, so each bot within this distance of him
// instead runs in one of 16 directions based on its GUID.
inline constexpr float ARAN_PULLED_ONTO_BOSS_DISTANCE = 1.0f;
inline constexpr uint32 ARAN_ARCANE_EXPLOSION_EXIT_DIRECTIONS = 16;
// Counterspell interrupts everybody within 9 yd of Aran, center to center, and locks them out of
// that school for 10s.
inline constexpr float ARAN_COUNTERSPELL_HAZARD_RADIUS = 9.0f;
// How far ranged bots stand from Aran, center to center. They stay just outside of Counterspell
// because Blizzard covers more of the floor farther out.
inline constexpr float ARAN_RANGED_MIN_DISTANCE = ARAN_COUNTERSPELL_HAZARD_RADIUS + 1.0f;
inline constexpr float ARAN_RANGED_MAX_DISTANCE = 13.0f;
inline constexpr float ARAN_RANGED_BAND_TOLERANCE = 0.5f;
inline constexpr uint32 ARAN_ELEMENTALS_CACHE_INTERVAL_MS = 1000;
// Blizzard's radius is 13 yd, plus a player's 1.5 yd combat reach (1.95 yd with Bloodlust).
inline constexpr float ARAN_BLIZZARD_HAZARD_RADIUS = 14.5f;
inline constexpr float ARAN_BLIZZARD_CLEARANCE = ARAN_BLIZZARD_HAZARD_RADIUS + 0.5f;
// Melee DPS skip an elemental if it is this close to the center of a Blizzard patch. A bot
// attacking an elemental stands about 3.5 yd from it, so a patch within 18 yd of the elemental can
// hit the bot. The other 10 yd gives melee DPS time to leave before an incoming patch arrives.
inline constexpr float ARAN_BLIZZARD_ELEMENTAL_CLEARANCE = 28.0f;
inline constexpr uint32 ARAN_BLIZZARD_CACHE_INTERVAL_MS = 500;
// Measured from the room center for the elementals, and from the bot for Blizzard and Flame Wreath.
// The room's radius is about 29 yd, so 60 yd covers all of it either way.
inline constexpr float ARAN_ROOM_SEARCH_RADIUS = 60.0f;
// Ranged run here from a patch, measured from the room center. A single Blizzard is actually a
// "train" of patches that goes clockwise around the room. A new patch is added onto the train's
// head every 2s, and each one lasts 10s. The train stops short of a full lap, so it's safe to run
// behind its oldest patch.
inline constexpr float ARAN_BLIZZARD_ESCAPE_DISTANCE = ARAN_RANGED_MIN_DISTANCE + 0.5f;
inline constexpr float ARAN_BLIZZARD_ESCAPE_ANGLE = static_cast<float>(M_PI) * 40.0f / 180.0f;
// Each ring's radius is 3 yd, plus a player's 1.5 yd combat reach (1.95 yd with Bloodlust).
// Crossing the ring blows the raid up, and the unfortunate idiot who did it is also subjected to a
// vertical knockback so everybody knows who is at fault.
inline constexpr float ARAN_FLAME_WREATH_RING_HAZARD_RADIUS = 4.5f;
// A bot can move to its target during Flame Wreath only if it stays farther than this from the
// center of every ring, or if it starts outside of a ring and moves away from it. The 2 yd buffer
// is there because the check is for a straight line, and the bot's actual path may not be one.
inline constexpr float ARAN_FLAME_WREATH_REACH_CLEARANCE =
    ARAN_FLAME_WREATH_RING_HAZARD_RADIUS + 2.0f;
// Bots stop moving when this much of the 5s cast is left. Flame Wreath's targets are picked when
// the cast ends, so everybody has to be standing still by then.
inline constexpr int32 ARAN_FLAME_WREATH_STOP_LEAD_MS = 1500;
inline constexpr int32 ARAN_FLAME_WREATH_RING_DURATION_MS = 20 * IN_MILLISECONDS;
// Bots don't move for this long after the rings land. It has to be longer than the cache interval
// below so that they know where the rings are before they can move again.
inline constexpr int32 ARAN_FLAME_WREATH_SETTLE_MS = 1000;
inline constexpr uint32 ARAN_FLAME_WREATH_RING_CACHE_INTERVAL_MS = 500;
// Fireball and Frostbolt (2s casts) are interrupted only once this much of the cast is left.
inline constexpr int32 ARAN_INTERRUPT_CAST_REMAINING_MS = 500;

// Aran blinks here before each super spell. His Blizzard circles around it, so this is used to
// calculate the Blizzard escape position.
inline Position const ARAN_ROOM_CENTER = { -11164.8f, -1912.0f, 232.1f };

bool IsAranCastingArcaneExplosion(Unit* aran);
std::optional<Position> GetBlizzardEscapePosition(Player* bot);
bool IsFlameWreathInProgress(PlayerbotAI* botAI, Unit* aran);
bool CanReachTargetDuringFlameWreath(
    PlayerbotAI* botAI, Unit* aran, Unit* target, float range);
GuidVector FindConjuredElementalGuids(Player* bot);
GuidVector GetUnbanishedConjuredElementals(Player* bot);

// Netherspite

enum class NetherspiteBeam : uint8
{
    Red,
    Green,
    Blue,
};

struct NetherspiteBeamData
{
    NetherspiteBeam beam;
    KaraNpcs portal;
    KaraSpells buff;
    KaraSpells exhaustion;
};

struct NetherspiteBeamState
{
    std::optional<Position> portal;
    ObjectGuid blocker;
    ObjectGuid next;
    Position blockerPosition;
    Position nextPosition;
};

struct NetherspiteBeamOffset
{
    float along;
    float off;
};

struct NetherspiteBanishSlot
{
    ObjectGuid guid;
    Position position;
};

// The tracker assigns blockers in this order. Green picks before blue because an unblocked green
// beam is worse: it heals Netherspite for 4000/s per stack.
inline constexpr std::array NETHERSPITE_BEAMS = {
    NetherspiteBeamData{
        NetherspiteBeam::Red, KaraNpcs::NPC_RED_PORTAL, KaraSpells::SPELL_RED_BEAM_DEBUFF,
        KaraSpells::SPELL_NETHER_EXHAUSTION_RED,
    },
    NetherspiteBeamData{
        NetherspiteBeam::Green, KaraNpcs::NPC_GREEN_PORTAL, KaraSpells::SPELL_GREEN_BEAM_DEBUFF,
        KaraSpells::SPELL_NETHER_EXHAUSTION_GREEN,
    },
    NetherspiteBeamData{
        NetherspiteBeam::Blue, KaraNpcs::NPC_BLUE_PORTAL, KaraSpells::SPELL_BLUE_BEAM_DEBUFF,
        KaraSpells::SPELL_NETHER_EXHAUSTION_BLUE,
    },
};

// Measured from the tracker bot, for portals and void zones. Every portal is within about 115 yd of
// Netherspite's whole patrol path, so 150 yd should be enough, wherever he is pulled.
inline constexpr float NETHERSPITE_BEAM_SEARCH_RADIUS = 150.0f;
// A player blocks a beam by standing within 1.5 yd of its center line and more than 16.5 yd from
// Netherspite's center. The script compares distances to the portal with combat reach subtracted,
// so Netherspite's combat reach of 18 yd minus a player's 1.5 yd (1.95 yd with Bloodlust) means the
// first 16.5 yd (16.05 yd) of the beam can't be blocked.
inline constexpr float NETHERSPITE_BEAM_WIDTH = 1.5f;
inline constexpr float NETHERSPITE_BEAM_START = 16.5f;
inline constexpr float NETHERSPITE_BEAM_CLEARANCE = NETHERSPITE_BEAM_WIDTH + 1.5f;
// The red beam dance moves the tank 3 yd sideways, switching between in and out every 5s.
inline constexpr float NETHERSPITE_RED_DANCE_STEP = 3.0f;
inline constexpr uint32 NETHERSPITE_RED_DANCE_INTERVAL_MS = 5 * IN_MILLISECONDS;
// Beams start 10s into a portal phase. Between 0 and 5s, all non-tanks hold DPS. Between 5s and
// 10s, non-tanks hold DPS unless a tank is the victim. After beams spawn, nobody holds DPS.
inline constexpr uint32 NETHERSPITE_DPS_HOLD_MS = 5 * IN_MILLISECONDS;
inline constexpr uint32 NETHERSPITE_BEAMS_START_MS = 10 * IN_MILLISECONDS;
// The portal phase lasts for 60s, but beam swaps are blocked for the final 5s. With a 25-stack
// limit, the second blocker can exceed the limit just before the end of the phase, if a mid-phase
// swap proceeds flawlessly. In that case, the second blocker holds out instead of forcing a late
// swap that would waste exhaustion on another bot that may be needed for the next portal phase.
inline constexpr uint32 NETHERSPITE_LAST_SWAP_MS = 55 * IN_MILLISECONDS;
// When the active blue or mana-user green blocker has 24 stacks, the next blocker moves onto the
// beam, and the active blocker leaves once the next one is on it. If there is nobody to take over,
// the active blocker leaves at 25 stacks.
inline constexpr uint8 NETHERSPITE_BEAM_STACK_LIMIT = 25;
inline constexpr uint8 NETHERSPITE_NEXT_STEPS_ON_AT_STACKS = 24;
// Random positions a search tries per tick before giving up until the next tick.
inline constexpr uint8 NETHERSPITE_POSITION_TRIES = 12;
// The red blocker always stands 18 yd from Netherspite. So do the blue and green blockers (except
// hunters, who stand at 25 yd to be outside his melee range), but they move along the beam to get
// clear of void zones. They never go closer than 17 yd because they can stop up to 0.5 yd short,
// and the beam can't be blocked within 16.5 yd.
inline constexpr float NETHERSPITE_BLOCKER_DISTANCE = 18.0f;
inline constexpr float NETHERSPITE_BLOCKER_MIN_DISTANCE = 17.0f;
inline constexpr float NETHERSPITE_HUNTER_BLOCKER_DISTANCE = 25.0f;
// The next blocker waits 3.5-7 yd to the side of its beam: outside the beam's clearance even if it
// stops short by the tolerance, but close enough to step into the beam's width in less than 1s.
inline constexpr float NETHERSPITE_BEAM_POSITION_TOLERANCE = 0.5f;
inline constexpr float NETHERSPITE_NEXT_MIN_OFF_LINE =
    NETHERSPITE_BEAM_CLEARANCE + NETHERSPITE_BEAM_POSITION_TOLERANCE;
inline constexpr float NETHERSPITE_NEXT_MAX_OFF_LINE = 7.0f;
// The next blocker's waiting position is 17-19.5 yd from Netherspite along its beam (hunters
// 25-27.5), close to the distance it will block from.
inline constexpr float NETHERSPITE_NEXT_ALONG_RANGE = 2.5f;
// To get clear of a void zone, the waiting position can move up to this far past either end of
// NETHERSPITE_NEXT_ALONG_RANGE (but hunters only away from Netherspite).
inline constexpr float NETHERSPITE_NEXT_SHIFT_RANGE = 4.0f;
// See GetNetherspiteStandingArc.
inline constexpr float NETHERSPITE_MAX_STANDING_ARC = static_cast<float>(M_PI) * 170.0f / 180.0f;
// Heals reach 43 yd center to center (43.9 yd with Bloodlust). NETHERSPITE_RED_DANCE_STEP is 3 yd,
// so 38 yd accounts for that movement plus 2 yd of margin.
inline constexpr float NETHERSPITE_HEALER_TANK_RANGE = 38.0f;
// Standard player run speed, used to determine if a bot can pass between a portal and Netherspite
// at the beginning of a portal phase before the beam spawns (CrossesBeamAfterStart).
inline constexpr float NETHERSPITE_BOT_SPEED = 7.0f;

// Consumption hits everybody within 2 yd of a void zone, center to center, every 2.5s.
inline constexpr float NETHERSPITE_VZ_HAZARD_RADIUS = 2.0f;
inline constexpr float NETHERSPITE_VZ_CLEARANCE = NETHERSPITE_VZ_HAZARD_RADIUS + 1.0f;
// Blockers use 2.5 yd instead of the ordinary 3 yd clearance. If a void zone drops on a blocker at
// 18 yd from Netherspite, moving 3 yd out would put it at 21 yd, which is out of melee range
// (20.8 yd, 21.3 yd with Bloodlust).
inline constexpr float VOID_ZONE_BEAM_POSITION_CLEARANCE = NETHERSPITE_VZ_HAZARD_RADIUS + 0.5f;
inline constexpr float VOID_ZONE_STEP_AROUND_DISTANCE = NETHERSPITE_VZ_CLEARANCE + 0.5f;
// Tried when neither side of the void zone is clear at the normal step-around distance.
inline constexpr float VOID_ZONE_WIDE_STEP_AROUND_DISTANCE = VOID_ZONE_STEP_AROUND_DISTANCE + 2.0f;
// Feral Charge (Cat) lands this far behind the target's center, plus the target's bounding radius.
inline constexpr float FERAL_CHARGE_CAT_LANDING_DISTANCE = 3.0f;

// Banish slots: every group member gets a bearing from Netherspite, spread evenly so each
// Netherbreath (a 45° cone) hits only one bot. Slots are 20 yd out (inside his melee range of
// 20.8 yd, 21.3 yd with Bloodlust), except 25 yd for hunters (outside it, or Auto Shot fails).
inline constexpr float NETHERSPITE_BANISH_SLOT_RADIUS = 20.0f;
inline constexpr float NETHERSPITE_HUNTER_BANISH_SLOT_RADIUS = 25.0f;
// A bot more than this far off its slot's bearing moves back. Ten slots are 36° apart, and the cone
// reaches 22.5° each side, so two neighbors each 6° off toward each other are still clear.
inline constexpr float NETHERSPITE_BANISH_SLOT_TOLERANCE =
    static_cast<float>(M_PI) * 6.0f / 180.0f;
// A bot more than 5 yd farther from Netherspite than its slot moves back in. Netherbreath knocks
// a bot about 25 yd out along its bearing, potentially out of healing range.
inline constexpr float NETHERSPITE_BANISH_SLOT_RADIUS_TOLERANCE = 5.0f;

bool IsBanishPhase(Unit* netherspite);
bool IsManaUser(Player* player);
bool IsNetherspiteDpsHeld(Player* bot, Unit* netherspite);
bool HasNetherspiteBeamStackLimit(Player* player, NetherspiteBeam beam);
uint8 GetNetherspiteBeamStacks(Player* player, NetherspiteBeamData const& data);
bool AreNetherspitePortalsKnown(KaraInstanceState const& state);
bool IsNetherspiteBlockerOrNext(KaraInstanceState const& state, ObjectGuid guid);
Position const* FindNetherspiteBlockerPosition(KaraInstanceState const& state, ObjectGuid guid);
Position const* FindNetherspiteNextPosition(KaraInstanceState const& state, ObjectGuid guid);
NetherspiteBanishSlot const* FindNetherspiteBanishSlot(
    KaraInstanceState const& state, ObjectGuid guid);
void YellNetherspiteBeamText(Player* player, std::string const& key, std::string const& text);
void YellNetherspiteBeamHandover(Player* leaving, Player* blocking, NetherspiteBeam beam);
NetherspiteBeamOffset GetNetherspiteBeamOffset(
    Unit& netherspite, Position const& portal, float x, float y);
bool IsOnNetherspiteBeam(Unit* netherspite, Position const& portal, Unit* unit);
Position GetPositionOnNetherspiteBeam(Unit& netherspite, Position const& portal, float distance);
bool IsClearOfNetherspiteBeams(
    Unit& netherspite, KaraInstanceState const& state, float x, float y);
bool IsClearOfVoidZones(KaraInstanceState const& state, float x, float y, float clearance);
bool CrossesVoidZone(KaraInstanceState const& state, Position const& from, Position const& to);
float FindNetherspiteBeamPositionDistance(
    Unit& netherspite, Position const& portal, KaraInstanceState const& state, Player* blocker);
float GetNetherspiteInnerSide(
    Unit& netherspite, KaraInstanceState const& state, NetherspiteBeam beam);
bool IsBetweenNetherspiteBeams(
    Player* bot, Unit& netherspite, KaraInstanceState const& state, float x, float y);
bool CanMoveBetweenNetherspiteBeams(
    Player* bot, Unit* netherspite, KaraInstanceState const& state, float x, float y);
std::optional<Position> FindPositionBetweenNetherspiteBeams(
    Player* bot, Unit* netherspite, KaraInstanceState const& state);
std::optional<Position> GetStepAroundVoidZones(
    Player* bot, Unit* netherspite, KaraInstanceState const& state, Position const& destination);

// Prince Malchezaar

// Starting 5s after it lands, an Infernal's Hellfire hits everybody within 20 yd every second.
// Shadow Nova hits everybody within 30 yd of Malchezaar. Both are measured center to center.
inline constexpr float MALC_HELLFIRE_HAZARD_RADIUS = 20.0f;
inline constexpr float MALC_HELLFIRE_CLEARANCE = MALC_HELLFIRE_HAZARD_RADIUS + 1.0f;
inline constexpr float MALC_SHADOW_NOVA_HAZARD_RADIUS = 30.0f;
inline constexpr float MALC_SHADOW_NOVA_CLEARANCE = MALC_SHADOW_NOVA_HAZARD_RADIUS + 1.0f;
// Ranged bots move when they're within the clearance and stand a little farther out than that so
// they don't have to move again every time Malchezaar takes a step toward them.
inline constexpr float MALC_SHADOW_NOVA_RANGED_DISTANCE = MALC_SHADOW_NOVA_CLEARANCE + 1.0f;
inline constexpr int32 MALC_SHADOW_NOVA_CAST_TIME_MS = 2 * IN_MILLISECONDS;
// Malchezaar's melee range, center to center: his 4 yd combat reach + a player's 1.5 yd (1.95 yd
// with Bloodlust) + 4/3 yd.
inline constexpr float MALCHEZAAR_MELEE_RANGE = 6.83f;
// When Malchezaar is at least this far from every landed Infernal, it's safe to stand anywhere in
// his melee range.
inline constexpr float MALCHEZAAR_MELEE_CLEARANCE =
    MALC_HELLFIRE_CLEARANCE + MALCHEZAAR_MELEE_RANGE;
// How far behind a moving tank Malchezaar can end up: 0.5 yd + both combat reaches.
inline constexpr float MALCHEZAAR_TRAIL_DISTANCE = 6.0f;
// An Infernal is summoned 5-13s before it lands and has this invisible model until then. Bots react
// only to Infernals that have landed.
inline constexpr uint32 INFERNAL_MODEL_INVISIBLE = 11686;
// Measured from INFERNAL_SEARCH_CENTER. Infernals land only on 12 fixed points, all within 46 yd of
// it, and they never move.
inline constexpr float INFERNAL_SEARCH_RADIUS = 50.0f;
// How far from itself a bot looks for a safe position. An enfeebled bot can run only about 52 yd in
// the 7.5s before Shadow Nova lands, so looking farther than this wouldn't help it.
inline constexpr float MALCHEZAAR_SEARCH_RADIUS = 60.0f;
// Bounds the pathfinding cost of each position search.
inline constexpr uint8 MALCHEZAAR_MAX_WALK_CHECKS = 64;
// Smaller than usual arrival distance because hazard margins are small and the safe floor shrinks.
inline constexpr float MALCHEZAAR_ARRIVAL_DISTANCE = 0.5f;
inline constexpr uint32 INFERNALS_CACHE_INTERVAL_MS = 200;

// The middle of the 12 points where Infernals land.
inline Position const INFERNAL_SEARCH_CENTER = { -10956.0f, -1989.0f, 275.4f };

bool CanShadowNovaHitEnfeebled(Unit* malchezaar, Aura const& enfeeble);
GuidVector FindInfernalGuids(Player* bot);
std::vector<Position> GetLandedInfernals(Player* bot);
bool IsClearOfInfernals(
    Position const& position, std::vector<Position> const& infernals, float clearance);
bool IsLineClearOfInfernals(
    Position const& from, Position const& to, std::vector<Position> const& infernals);
std::optional<Position> FindNearestMalchezaarSafePosition(
    Player* bot, std::vector<Position> const& infernals, bool mayCross, float infernalClearance,
    Unit* novaSource);
std::optional<Position> FindMalchezaarClearPosition(
    PlayerbotAI* botAI, Unit* malchezaar, std::vector<Position> const& infernals);
bool IsClearOfMalchezaarHazards(
    Player* bot, Unit* malchezaar, std::vector<Position> const& infernals,
    Position const& position);
std::optional<Position> FindMalchezaarTankPosition(
    Player* bot, std::vector<Position> const& infernals, float& clearance);

// Nightbane

enum class NightbaneFlightStage : uint8
{
    TakeOff,
    Hover,   // At the flight position, from which Nightbane casts flight phase spells
    Landing,
};
enum class NightbaneRangedTier : uint8
{
    Parapet, // Only up against the parapet, to start each ground phase
    Band,    // Anywhere from NIGHTBANE_RANGED_MIN_DIST to NIGHTBANE_RANGED_MAX_DIST
    Forward, // As close as Nightbane's melee range, if Charred Earth covers the rest
};
enum class NightbaneMeleePosition : uint8
{
    ClockwiseFlank,
    CounterclockwiseFlank,
    Hold,
};

// A Z-position is used for flight instead of a flag due to past experience. At one point, AC broke
// unit flags, resulting in Nightbane no longer being marked as flying during the flight phase.
inline constexpr float NIGHTBANE_FLIGHT_Z = 95.000f;
inline constexpr float NIGHTBANE_GROUND_Z = 91.473f;
inline constexpr uint32 NIGHTBANE_DPS_HOLD_MS = 8 * IN_MILLISECONDS;
// Charred Earth's radius is 10 yd, plus a player's 1.5 yd combat reach (1.95 yd with Bloodlust).
// Patches last 30s, and Nightbane casts one every 20s, so up to 2 can be down at once.
inline constexpr float CHARRED_EARTH_HAZARD_RADIUS = 11.5f;
inline constexpr float CHARRED_EARTH_CLEARANCE = CHARRED_EARTH_HAZARD_RADIUS + 0.5f;
// Measured from the tracker bot. Ranged and melee bots stand no more than about 33 yd from
// Nightbane, so even if the tracker is on the opposite side of him from a position, 80 yd covers
// any patch that could reach that position.
inline constexpr float CHARRED_EARTH_SEARCH_RADIUS = 80.0f;
inline constexpr uint32 CHARRED_EARTH_CACHE_INTERVAL_MS = 200;
// Bots can stop this far short of their positions, so it has to be less than the 0.5 yd that
// CHARRED_EARTH_CLEARANCE adds to the hazard radius.
inline constexpr float NIGHTBANE_HAZARD_ARRIVAL_DISTANCE = 0.1f;
// The tank has to get this close to its position because Nightbane turns to face it. Being 0.5 yd
// off to the side turns him by about 3° if he is 10 yd away and 7° if he is 3.9 yd away. Bots also
// use this distance for the flight stack.
inline constexpr float NIGHTBANE_ARRIVAL_DISTANCE = 0.5f;
// Each Rain of Bones tick hits everybody within 6 yd, center to center, of a random point up to
// 8 yd from the center of the rain, so the rain reaches 14 yd.
inline constexpr float RAIN_OF_BONES_HAZARD_RADIUS = 14.0f;
inline constexpr float RAIN_OF_BONES_CLEARANCE = RAIN_OF_BONES_HAZARD_RADIUS + 1.0f;
// Bots react to Rain of Bones this long after Nightbane starts channeling it. The first bones don't
// launch until 0.4s into the channel, so reacting much sooner would be unrealistic.
inline constexpr int32 RAIN_OF_BONES_REACTION_MS = 1000;
// Nightbane's final flight phase starts when his HP drops below 25%. In AC, he is out of LoS in
// flight, so his HP is similar at landing for the final (ground) phase. Using 20% covers variance.
inline constexpr float NIGHTBANE_FINAL_PHASE_HEALTH_PCT = 20.0f;
// The terrace is a ring around the dome. Terrace angles are measured around the dome, running
// counterclockwise from the northwest end to the northeast end.
inline constexpr float TERRACE_OUTER_RADIUS = 51.0f;
inline constexpr float TERRACE_ARC_RADIUS = 47.856f; // the tank's arc, just inside the parapet
inline constexpr float TERRACE_ARC_START = 0.2418f;
inline constexpr float TERRACE_ARC_END = 4.9241f;
// The floor runs from 35.8 to 49.4 yd from the dome center at every terrace angle (navmesh).
inline constexpr float TERRACE_FLOOR_INNER_RADIUS = 35.8f; // the dome's wall is at 33.5-35.8 yd
inline constexpr float TERRACE_FLOOR_OUTER_RADIUS = 49.4f;
// A lane around the dome, on the floor at every angle. The flight stack sits on it, and steps
// around the terrace stay on it or farther out. It is 10.5 yd in from the parapet, so skeletons
// appearing up to 10 yd from a Rain of Bones on the stack stay on the terrace.
inline constexpr float TERRACE_INNER_LANE_DIST = 39.0f;
// In flight, Nightbane casts Fireball Barrage at players more than 52 yd from his center (40 yd
// plus both combat reaches, 52.45 with Bloodlust), so the flight stack stays within 50 yd of him.
inline constexpr float NIGHTBANE_FLIGHT_STACK_MIN_ANGLE = 1.2566f;
inline constexpr float NIGHTBANE_FLIGHT_STACK_MAX_ANGLE = 3.0020f;
inline constexpr float NIGHTBANE_FLIGHT_STACK_HOME_ANGLE = 2.0944f;
// Melee stand on one of Nightbane's flanks, at an angle from his facing, out of Smoldering Breath,
// Cleave, and Tail Sweep. A Charred Earth on the tank, who stands 3.9-10 yd in front of him, misses
// both flanks. When other patches cover both flanks, melee wait at the hold, outside his melee
// range on his counterclockwise side.
inline constexpr float NIGHTBANE_MELEE_FLANK_ANGLE = 1.8850f; // 108°
inline constexpr float NIGHTBANE_MELEE_FLANK_DIST = 10.5f;
inline constexpr float NIGHTBANE_MELEE_HOLD_ANGLE = 1.7453f; // 100°
inline constexpr float NIGHTBANE_MELEE_HOLD_DIST = 23.0f;
// Ranged stand far enough from Nightbane that a Charred Earth on them doesn't reach melee, but
// close enough to heal melee on his far flank (a 40 yd heal reaches 43 yd, center to center).
inline constexpr float NIGHTBANE_RANGED_MIN_DIST =
    NIGHTBANE_MELEE_FLANK_DIST + CHARRED_EARTH_CLEARANCE;
inline constexpr float NIGHTBANE_RANGED_MAX_DIST = 43.0f - NIGHTBANE_MELEE_FLANK_DIST;

inline Position const NIGHTBANE_FLIGHT_POSITION = { -11160.125f, -1870.683f, 97.739f };
inline Position const TERRACE_DOME_CENTER =       { -11126.015f, -1925.271f, 91.473f };

float GetTerraceAngle(Position const& position);
Position GetTerraceWalkPosition(Position const& from, Position const& destination);
std::optional<Position> FindNightbaneStackPosition(
    float startAngle, std::vector<Position> const& charredEarths, Position const* rainCenter);
std::vector<Position> const& GetCharredEarths(PlayerbotAI* botAI);
bool IsClearOfCharredEarth(Position const& position, std::vector<Position> const& charredEarths);
bool IsOnNightbaneRangedSide(Position const& position, Unit& nightbane);
bool IsInNightbaneRangedSight(Player* bot, Position const& from, Position const& to);
std::optional<Position> FindNightbaneRangedPosition(
    Player* bot, Unit& nightbane, Position const& from, std::vector<Position> const& charredEarths,
    NightbaneRangedTier tier);
Position GetNightbaneMeleePosition(Unit& nightbane, NightbaneMeleePosition position);
bool HoldsNightbaneGroundPosition(PlayerbotAI* botAI, Unit& nightbane);
bool IsOutsideNightbaneTerrace(Unit* unit);
bool IsNightbaneFlying(Unit* nightbane);
bool IsNightbaneFlightPhaseActive(Unit* nightbane);
bool IsNightbaneDpsHeld(Player* bot, Unit* nightbane);
Position const* GetRainOfBonesCenter(Unit* nightbane);

// Shared encounter state

struct KaraInstanceState
{
    std::optional<uint32> attumenDpsHoldStartMs;
    EncounterHelpers::InstanceObjectList moroesGuests;
    EncounterHelpers::InstanceObjectList terestianAdds;
    EncounterHelpers::InstanceObjectList aranElementals;
    std::optional<uint32> netherspitePortalPhaseStartMs;
    std::array<NetherspiteBeamState, NETHERSPITE_BEAMS.size()> netherspiteBeams;
    std::vector<Position> netherspiteVoidZones;
    std::vector<NetherspiteBanishSlot> netherspiteBanishSlots;
    EncounterHelpers::InstanceObjectList malchezaarInfernals;
    std::optional<uint32> nightbaneDpsHoldStartMs;
    std::optional<NightbaneFlightStage> nightbaneFlightStage;
    std::optional<Position> nightbaneFlightStackPosition;
    std::optional<Position> nightbaneRainOfBonesCenter;
    std::optional<NightbaneMeleePosition> nightbaneMeleePosition;
    std::optional<Position> nightbaneRangedPosition;
};

KaraInstanceState& KaraState(uint32 instanceId);
KaraInstanceState const* FindKaraState(uint32 instanceId);
bool KaraResetInstance(uint32 instanceId);

}

#endif
