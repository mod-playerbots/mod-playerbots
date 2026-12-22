/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HYJALHELPERS_H
#define PLAYERBOTS_HYJALHELPERS_H

#include "AreaDefines.h"
#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <cmath>
#include <functional>
#include <optional>
#include <type_traits>
#include <vector>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace HyjalHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from hyjal.h, matching DungeonEncounter.dbc's encounterIndex.
enum class HyjalBosses : uint32
{
    DATA_RAGE_WINTERCHILL = 0,
    DATA_ANETHERON        = 1,
    DATA_KAZROGAL         = 2,
    DATA_AZGALOR          = 3,
    DATA_ARCHIMONDE       = 4,
};

enum class HyjalSpells : uint32
{
    // Rage Winterchill
    SPELL_DEATH_AND_DECAY     = 31258,

    // Anetheron
    SPELL_INFERNO             = 31299,

    // Kaz'rogal
    SPELL_MARK_OF_KAZROGAL    = 31447,

    // Azgalor
    SPELL_RAIN_OF_FIRE        = 31340,
    SPELL_DOOM                = 31347,

    // Archimonde
    SPELL_DOOMFIRE_TRAIL      = 31943, // One part of the trail
    SPELL_DOOMFIRE            = 31944, // The hit and DoT on a player in the trail
    SPELL_AIR_BURST           = 32014,
    SPELL_PROTECTION_OF_ELUNE = 38528,

    // Hunter
    SPELL_ASPECT_OF_THE_VIPER = 34074,

    // Shaman
    SPELL_TREMOR_TOTEM        = 8143,
};

enum class HyjalNpcs : uint32
{
    // Rage Winterchill
    NPC_RAGE_WINTERCHILL  = 17767,

    // Anetheron
    NPC_ANETHERON         = 17808,
    NPC_TOWERING_INFERNAL = 17818,

    // Kaz'rogal
    NPC_KAZROGAL          = 17888,

    // Azgalor
    NPC_AZGALOR           = 17842,
    NPC_LESSER_DOOMGUARD  = 17864,

    // Archimonde
    NPC_ARCHIMONDE        = 17968,
    NPC_DOOMFIRE          = 18095,
};

// Shared

// A span of headings around a ring that is unavailable.
struct BlockedArc
{
    float center;
    float halfWidth;
};

inline constexpr uint32 HYJAL_MAP_ID = MAP_THE_BATTLE_FOR_MOUNT_HYJAL;
inline constexpr float HYJAL_ARRIVAL_DISTANCE = 2.0f;
inline constexpr uint32 HAZARD_CACHE_INTERVAL_MS = 200;
// How far past a ground hazard's edge a multiplier still holds other movement, so bots don't run
// back in after escaping. Used for Death and Decay and Rain of Fire.
inline constexpr float HAZARD_CONTROL_MARGIN = 5.0f;
// Each bot searches for ground hazards this far past the control radius, so a bot that moves into
// that radius between two 200 ms searches still finds the hazard. Used for Death and Decay, Rain of
// Fire, and Doomfire.
inline constexpr float HAZARD_SEARCH_MARGIN = 2.0f;
// Azgalor and Archimonde hit hard, so their tanks stop moving them while below this health
// percentage to wait for heals.
inline constexpr float TANK_MOVE_MIN_HEALTH_PCT = 60.0f;
// This distance is subtracted from the edge of melee range so rounding and drift cannot leave a
// bot just out of reach.
inline constexpr float MELEE_RANGE_INSET = 1.0f;
// Assist tanks hold threat until this long after each boss first targets a player, so the main
// tank can build threat while moving the boss to its position.
inline constexpr uint32 ASSIST_TANK_PULL_HOLD_MS = 8 * IN_MILLISECONDS;

Unit* GetHyjalBoss(Player* bot, HyjalBosses boss);
bool GetMeleeHazardManeuverStep(
    Player* bot, Unit* boss, std::vector<Position> const& hazards, float hazardRadius,
    std::vector<BlockedArc> const& extraBlocked, float& stepX, float& stepY, float& stepZ,
    std::function<bool(float, float)> const& isAcceptable = {});
std::vector<Player*> GetRangedMembers(Player* bot);
bool GetRangedRingStep(
    Player* bot, Position const& center, float healerRadius, float dpsRadius,
    std::optional<Position>& ringPoint, float& stepX, float& stepY, float& stepZ, bool& reached);
bool CanCastSelfImmunity(Player* bot);

// Rage Winterchill

// Death and Decay (31258) is a 20 yd persistent ground area that lasts 15s. In AzerothCore, a
// persistent area hits a player whose center is within its radius plus the player's 1.5 yd combat
// reach (1.95 yd with Bloodlust), so 22 yd, rounded up. I believe the inclusion of combat reach
// here is an AzerothCore bug that was not fixed in PR #26967.
inline constexpr float DEATH_AND_DECAY_HAZARD_RADIUS = 22.0f;
// Out to this distance, the standard moves that could take a bot back into Death and Decay are
// held: reach and set-behind moves for melee other than Winterchill's target and the main tank,
// and most other moves for ranged.
inline constexpr float DEATH_AND_DECAY_CONTROL_RADIUS =
    DEATH_AND_DECAY_HAZARD_RADIUS + HAZARD_CONTROL_MARGIN;
inline constexpr float DEATH_AND_DECAY_SEARCH_RADIUS =
    DEATH_AND_DECAY_CONTROL_RADIUS + HAZARD_SEARCH_MARGIN;
// At the pull, healers spread on one ring around Winterchill's tank position and ranged DPS on
// another. The radii were measured in game from the tank position to create a spread that follows
// the navmesh and avoids obstacles like trees and war machines.
inline constexpr float WINTERCHILL_HEALER_RING_RADIUS = 25.0f;
inline constexpr float WINTERCHILL_RANGED_DPS_RING_RADIUS = 35.0f;

// Back toward the center of the base.
inline Position const WINTERCHILL_TANK_POSITION = { 5031.061f, -1784.521f, 1321.626f };

bool GetDeathAndDecayPosition(PlayerbotAI* botAI, Position& deathAndDecay);
bool IsNearDeathAndDecay(PlayerbotAI* botAI, float radius);
bool IsInDeathAndDecay(PlayerbotAI* botAI);

// Anetheron

// Measured from Anetheron's tank position. Inferno (31299) has no range limit, so an Infernal can
// land wherever a raid member stands, and 150 yd is intended to provide coverage even if a human
// tank holds Anetheron very far away from the tank position.
inline constexpr float INFERNAL_SEARCH_RADIUS = 150.0f;
inline constexpr uint32 INFERNAL_CACHE_INTERVAL_MS = 200;
// A landing Infernal stuns everybody within 10 yd for 2s (31302) and then continuously burns
// everybody within 10 yd with Immolation (31304 triggering 31303). Both the stun and burn are
// measured from center to center.
inline constexpr float INFERNAL_HAZARD_RADIUS = 10.0f;
inline constexpr float INFERNAL_CLEARANCE = INFERNAL_HAZARD_RADIUS + 2.0f;
// Ranged DPS within this distance of an Infernal attack it instead of Anetheron. With the Infernal
// at its position, that's about half of the ranged DPS ring. Ranged farther out would run past
// the others and bunch up, which risks too many of them getting hit by a Carrion Swarm.
inline constexpr float INFERNAL_RANGED_ENGAGE_DISTANCE = 50.0f;
// Tanks other than the Infernal tank hold AoE threat abilities within this distance of an Infernal.
inline constexpr float INFERNAL_AOE_THREAT_HOLD_RADIUS = 20.0f;
// At the pull, healers spread on one ring around Anetheron's tank position and ranged DPS on
// another. The radii were measured in game from the tank position, but the rings still cross a few
// holes in the navmesh, such as one under a ballista. A bot whose position is inside a hole stops
// short of it.
inline constexpr float ANETHERON_HEALER_RING_RADIUS = 27.0f;
inline constexpr float ANETHERON_RANGED_DPS_RING_RADIUS = 34.0f;
// After the pull, ranged keep this far from other players, so a Carrion Swarm hits fewer of them.
inline constexpr float ANETHERON_RANGED_SPREAD_DISTANCE = 6.0f;

// Back toward the center of the base, near the crossroads.
inline Position const ANETHERON_TANK_POSITION       = { 5033.177f, -1765.996f, 1324.195f };
// The Infernal positions are about 38 yd east and 47 yd west of the tank position.
inline Position const ANETHERON_E_INFERNAL_POSITION = { 5016.578f, -1800.233f, 1323.070f };
inline Position const ANETHERON_W_INFERNAL_POSITION = { 5048.911f, -1722.164f, 1321.408f };

Player* GetInfernoTarget(Unit* anetheron);
GuidVector FindInfernalGuids(Player* bot);
GuidVector const& GetInfernalGuids(Player* bot);
Unit* GetLooseInfernal(PlayerbotAI* botAI);
Unit* GetNearestInfernal(PlayerbotAI* botAI);
Unit* GetInfernalToAttack(PlayerbotAI* botAI, Unit* anetheron);
Unit* GetInfernalTargetingBot(PlayerbotAI* botAI);
bool IsInfernalTank(Player* bot);
Player* GetInfernalTank(Player* bot);
Position const& GetInfernalTankPosition(Player* bot);

// Kaz'rogal

// Malevolent Cleave (31436) hits Kaz'rogal's target and up to 2 more players in his front 180°,
// each within 10 yd of the target plus their combat reach, and splits the damage among them. Assist
// tanks stay this close to the main tank to take their share. It's wider than the raid's arrival
// distance because the main tank moves.
inline constexpr float KAZROGAL_ASSIST_TANK_ARRIVAL_DISTANCE = 4.0f;
// War Stomp (31480) stuns everybody within 12 yd of Kaz'rogal, center to center, for 5s. Ranged
// stand on an arc 3 yd past that, because the tank moves Kaz'rogal toward the base and the raid,
// and ranged right at 12 yd could be stomped before they react.
inline constexpr float KAZROGAL_RANGED_ARC_RADIUS = 15.0f;
// For keeping extra distance during the pull to avoid War Stomp.
inline constexpr float KAZROGAL_RANGED_ARC_APPROACH_RADIUS = 25.0f;
// The heading from Kaz'rogal for the center of the ranged arc, measured in game.
inline constexpr float KAZROGAL_RANGED_ARC_CENTER = 4.225f;
// The arc's ends are twice this far apart in a straight line. That's about the widest it can be
// while obstacles still leave reasonable escape paths.
inline constexpr float KAZROGAL_RANGED_ARC_HALF_WIDTH = 10.0f;
// A healer on the arc whose heal target is out of range moves to reach it only if it stops no
// farther than this from its slot. Farther targets are left alone, so the healer doesn't run out
// and back.
inline constexpr float KAZROGAL_HEALER_LEASH_DISTANCE = 10.0f;
inline constexpr uint32 KAZROGAL_HEALER_LEASH_CACHE_INTERVAL_MS = 200;
// Mark of Kaz'rogal (31447) drains 600 mana a tick, five 1s ticks for 3000 in all. It detonates on
// the first tick where the victim has less than 600 mana.
inline constexpr uint32 MARK_TICK_DRAIN = 600;
inline constexpr uint32 MARK_FULL_DRAIN = 3000;
// Mana levels for running away from the group and coming back to it, respectively. Also the mana
// levels for forcing hunters to use Aspect of the Viper and allowing other aspects, respectively.
inline constexpr uint32 MARK_DANGER_MANA = 3200;
inline constexpr uint32 MARK_REJOIN_MANA = 4000;
// The warlock class strategies cast Life Tap below 85% mana at very low priority, and at
// ACTION_EMERGENCY + 5 below Playerbots.LowMana (15% by default), only while above
// Playerbots.LowHealth. Against Kaz'rogal, warlocks cast it at ACTION_EMERGENCY + 6 below this
// much mana, whatever their health.
inline constexpr uint32 MARK_LIFE_TAP_MANA = 5000;
// When Mark of Kaz'rogal detonates, its explosion (31463) deals 10,213 to 11,287 shadow damage to
// everybody within 15 yd of the victim, center to center. Bots running from the group keep 1 yd
// past that from other players.
inline constexpr float MARK_EXPLOSION_HAZARD_RADIUS = 15.0f;
inline constexpr float MARK_EXPLOSION_CLEARANCE = MARK_EXPLOSION_HAZARD_RADIUS + 1.0f;

// Near the gate, so the raid can get started immediately to beat the soft enrage due to Marks.
inline Position const KAZROGAL_TANK_POSITION = { 5505.440f, -2665.059f, 1480.598f };

float GetKazrogalRangedArcRadius(Unit* kazrogal);
float GetKazrogalRangedArcSpan(float radius);
bool GetKazrogalRangedArcSlot(Player* bot, Unit* kazrogal, float& x, float& y);
bool IsKazrogalManaUser(PlayerbotAI* botAI);
bool HasMarkOfKazrogal(Player* bot);
ObjectGuid GetKazrogalHealerReachTarget(PlayerbotAI* botAI);

// Azgalor

// Rain of Fire (31340) is a 15 yd persistent ground area that lasts 10s, and Azgalor recasts it
// every 12 to 35s, so only one is up at a time. In AzerothCore, a persistent area hits a player
// whose center is within its radius plus the player's 1.5 yd combat reach (1.95 yd with Bloodlust),
// so 17 yd, rounded up. As with Death and Decay, I believe the inclusion of combat reach here is an
// AzerothCore bug.
inline constexpr float RAIN_OF_FIRE_HAZARD_RADIUS = 17.0f;
// Out to this distance, melee DPS and ranged hold their other moves, so they don't move back into
// Rain of Fire.
inline constexpr float RAIN_OF_FIRE_CONTROL_RADIUS =
    RAIN_OF_FIRE_HAZARD_RADIUS + HAZARD_CONTROL_MARGIN;
inline constexpr float RAIN_OF_FIRE_SEARCH_RADIUS =
    RAIN_OF_FIRE_CONTROL_RADIUS + HAZARD_SEARCH_MARGIN;
// Cleave (31345) hits Azgalor's target and up to 4 more players in his front 180°, each within
// 10 yd of the target plus their 1.5 yd combat reach (1.95 yd with Bloodlust), so 12 yd, rounded
// up. Bots treat a 200° front arc as Cleave's, for a 10° margin each side.
inline constexpr float CLEAVE_HAZARD_RADIUS = 12.0f;
inline constexpr float CLEAVE_ARC_CLEARANCE = 200.0f * static_cast<float>(M_PI) / 180.0f;
// Ranged in that arc keep this far from Azgalor's target, so a tank stepping toward them can't
// bring them into Cleave before they move.
inline constexpr float CLEAVE_CLEARANCE = CLEAVE_HAZARD_RADIUS + 2.0f;
// Ranged keep this far from other players, unless they're attacking a Doomguard, so one Rain of
// Fire doesn't hit a crowd of them. A wider spread would cost DPS in time spent moving.
inline constexpr float AZGALOR_RANGED_SPREAD_DISTANCE = 5.0f;
// A Lesser Doomguard's War Stomp (31408) stuns everybody within 10 yd, center to center, for 5s.
inline constexpr float DOOMGUARD_WAR_STOMP_HAZARD_RADIUS = 10.0f;
// Ranged DPS within this distance of a Lesser Doomguard attack it instead of Azgalor. Enough ranged
// are usually this close to put decent DPS on it, and bots farther out risk running in front of
// Azgalor to get to it, or just waste time.
inline constexpr float DOOMGUARD_RANGED_ENGAGE_DISTANCE = 70.0f;

// Back toward the base, just past the path leading to Thrall's keep.
inline Position const AZGALOR_TANK_POSITION      = { 5494.594f, -2747.069f, 1487.800f };
// On top of Thrall's starting position, so the Doomguard's War Stomp hits Thrall and he attacks it
// right away.
inline Position const AZGALOR_DOOMGUARD_POSITION = { 5452.166f, -2723.282f, 1485.480f };
// Measured from Azgalor's tank position, which is about 50 yd from the Doomguard position. Doom
// (31347) picks players within 99 yd of Azgalor, and a Lesser Doomguard appears where each dies.
// 150 yd leaves room for Doomed players who move and for wherever a player tank holds Azgalor.
inline constexpr float DOOMGUARD_SEARCH_RADIUS = 150.0f;
inline constexpr uint32 DOOMGUARD_CACHE_INTERVAL_MS = 200;

bool IsSafeFromAzgalorCleave(Unit* azgalor, float x, float y, float radius);
std::vector<Position> const& GetRainOfFirePositions(PlayerbotAI* botAI);
bool IsNearRainOfFire(PlayerbotAI* botAI, float radius);
bool IsInRainOfFire(PlayerbotAI* botAI);
bool IsDoomed(Player* bot);
bool IsDoomguardTank(Player* bot);
bool AnyGroupMemberHasDoom(Player* bot);
GuidVector FindLesserDoomguardGuids(Player* bot);
Unit* GetLesserDoomguard(PlayerbotAI* botAI);
Unit* GetAzgalorRangedTarget(PlayerbotAI* botAI, Unit* azgalor);
Unit* GetAzgalorPetTarget(PlayerbotAI* botAI, Creature* pet);

// Archimonde

// Air Burst (32014) hits everybody within 13 yd of its target, center to center, and knocks them
// back. Archimonde casts it at a random player other than the top of his threat list, who is
// usually but not always his tank.
inline constexpr float AIR_BURST_HAZARD_RADIUS = 13.0f;
// A bot that Air Burst targets moves this far from Archimonde's tank, and so do bots near the tank
// when the tank is the target, so the tank and the melee aren't knocked back together.
inline constexpr float AIR_BURST_CLEARANCE = AIR_BURST_HAZARD_RADIUS + 2.0f;
// Every 8s, Archimonde summons a Doomfire that moves across the ground for 27s and leaves a trail
// of fire. Each second it adds a 6 yd persistent area (31943) to the trail that lasts 18s. A player
// in the trail takes 2,400 fire damage every second, plus a DoT that starts at 2,250 every 3s and
// fades out over 45s (31944). In AzerothCore, a persistent area hits a player whose center is
// within its radius plus the player's 1.5 yd combat reach (1.95 yd with Bloodlust), so 8 yd,
// rounded up. As with Death and Decay, I believe the inclusion of combat reach here is an
// AzerothCore bug.
inline constexpr float DOOMFIRE_HAZARD_RADIUS = 8.0f;
// Bots escaping Doomfire move until they're this far from the trail. Bots this close to the moving
// Doomfire also stop casting, so they can get out of its way.
inline constexpr float DOOMFIRE_CLEARANCE = DOOMFIRE_HAZARD_RADIUS + 2.0f;
// Out to this distance, bots hold their other moves, and the escape brings them back in range of
// Archimonde without passing near the trail.
inline constexpr float DOOMFIRE_CONTROL_RADIUS = DOOMFIRE_CLEARANCE + 2.0f;
// The trail within this distance of a bot steers its escape away from it, more strongly where the
// trail is closer.
inline constexpr float DOOMFIRE_FIELD_RADIUS = 18.0f;
// The escape weighs points DOOMFIRE_CLEARANCE from the bot by the trail within
// DOOMFIRE_FIELD_RADIUS of them, so each bot searches for the trail out to both together, plus the
// search margin.
inline constexpr float DOOMFIRE_SEARCH_RADIUS =
    DOOMFIRE_FIELD_RADIUS + DOOMFIRE_CLEARANCE + HAZARD_SEARCH_MARGIN; // 30 yd
// Ranged keep this far from other players, so an Air Burst hits fewer of them.
inline constexpr float ARCHIMONDE_RANGED_SPREAD_DISTANCE = 10.0f;

// Up the hill a bit, for space from the World Tree. Archimonde enrages if he comes within 75 yd of
// Nordrassil, center to center, and this position is about 170 yd from it. The tank brings him
// here only at the pull, while he's above 95% health.
inline Position const ARCHIMONDE_INITIAL_POSITION = { 5640.502f, -3421.238f, 1587.453f };

bool HasProtectionOfElune(Player* bot);
std::vector<Position> const& GetDoomfirePositions(PlayerbotAI* botAI);
bool IsNearDoomfire(PlayerbotAI* botAI, float radius);
bool IsPositionNearDoomfire(PlayerbotAI* botAI, float x, float y, float radius);
Player* GetAirBurstTarget(Unit* archimonde);
bool ShouldMoveFromAirBurst(Player* bot, Unit* archimonde, Unit* target);

// Shared encounter state

struct HyjalInstanceState
{
    std::optional<uint32> bossPullMs;
    EncounterHelpers::InstanceObjectList anetheronInfernals;
    EncounterHelpers::InstanceObjectList azgalorDoomguards;
};

HyjalInstanceState& HyjalState(uint32 instanceId);
HyjalInstanceState const* FindHyjalState(uint32 instanceId);
bool IsAssistTankPullHoldActive(Player* bot);
bool HyjalResetInstance(uint32 instanceId);

}

#endif
