/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERKJ_H
#define PLAYERBOTS_SWPENCOUNTERKJ_H

#include "ObjectGuid.h"
#include "Position.h"
#include "SWPShared.h"
#include <array>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Unit;

namespace SwpHelpers
{

struct KiljaedenArmageddon
{
    Position destination;
    uint32 recordedMs = 0;
};

// The Hands of the Deceiver, in kill order.
enum class KiljaedenHand : uint8
{
    Center,
    West,
    East,
};

inline constexpr uint8 KILJAEDEN_HAND_COUNT = 3;

// Hands phase strategy. The kill order, from the perspective of facing the Sunwell from outside the
// room, is: (1) center, (2) left (west), (3) right (east). Bots with a ranged stun or silence
// (including DKs), and holy paladins (Hammer of Justice), are split between the side Hands. Melee
// dps CC the kill target. If the raid has three tanks, they are each assigned to a Hand, and
// taunts/misdirects are handled by the strategy. With fewer than three tanks, the tanks will rely
// on standard tank targeting, but the kill order and CC assignment strategies are still
// implemented. The plan is built once, when the Hands engage.
struct KiljaedenHandsPlan
{
    bool isBuilt = false;
    // By KiljaedenHand. Empty unless three tanks were present when the Hands engaged.
    std::array<ObjectGuid, KILJAEDEN_HAND_COUNT> tanks = {};
    std::unordered_map<ObjectGuid, KiljaedenHand> handControlAssignments;
    std::unordered_set<ObjectGuid> skullHandMelee;
    std::unordered_map<ObjectGuid, KiljaedenHand> misdirectAssignments;
};

// The orb user is announced outside encounters within this 2D distance of the controller's spawn.
inline constexpr float KILJAEDEN_ORB_USER_ANNOUNCE_DISTANCE = 100.0f;
// M'uru's room is above Kil'jaeden's (Z 70 against 28), so the orb user is announced only
// below this Z, which is reached toward the end of the ramp down to the Sunwell.
inline constexpr float KILJAEDEN_ORB_USER_ANNOUNCE_Z = 40.0f;
// Beyond this 2D distance, the announcement is forgotten, so a raid that returns hears it again.
inline constexpr float KILJAEDEN_ORB_USER_REARM_DISTANCE = 150.0f;

// Measured from the center of the Sunwell. The Hands are summoned within 20 yd of it, and every
// fixed raid position is within 42 yd, but 80 yd extends into the hallway to cover the pull.
inline constexpr float KILJAEDEN_ADD_SEARCH_RADIUS = 80.0f;
inline constexpr uint32 KILJAEDEN_ADD_CACHE_INTERVAL_MS = 200;

// Despite being present before the encounter, Hands are not pre-existing and do not have dbGuids.
// Therefore, the three Hands are distinguished by their spawn points, within this distance.
inline constexpr float HAND_SPAWN_TOLERANCE = 1.0f;
// Timing between stuns and silences for bots to coordinate them.
inline constexpr uint32 HAND_CONTROL_CLAIM_MS = 1500;
// For Maim and Kidney Shot, to avoid short stuns that waste cooldowns and pad diminishing returns.
inline constexpr uint8 HAND_STUN_MIN_COMBO_POINTS = 4;
// Hands cast Shadow Infusion (45772) at or below 20% HP, which makes them permanently immune
// to both stun and silence.
inline constexpr float HAND_CC_IMMUNE_HEALTH_PCT = 20.0f;
// Hammer of Justice is a single-target spell that counts both combat reaches so its actual range is
// its tooltip range of 10 yd + 1.5 yd (player) + 2.5 yd (Hand) = 14 yd. Holding a little inside
// that threshold leaves room for the Hand to shift a bit without the bot needing to reposition.
inline constexpr float HAND_HOLY_PALADIN_STANDOFF = 12.0f;

// Once Kil'jaeden becomes attackable, every bot but the main tank holds DPS on him this long.
inline constexpr uint32 KILJAEDEN_DPS_HOLD_MS = 5 * IN_MILLISECONDS;
inline constexpr float KILJAEDEN_PHASE3_HEALTH_PCT = 85.0f;
inline constexpr float KILJAEDEN_PHASE4_HEALTH_PCT = 55.0f;

// Knockback (47115) hits everyone within 9 yd of KJ's center (3D, no combat reach) every second.
inline constexpr float KILJAEDEN_KNOCKBACK_RADIUS = 9.0f;
// Bots go around Kil'jaeden on this ring when a straight line would pass through the Knockback.
inline constexpr float KILJAEDEN_KNOCKBACK_CLEARANCE = KILJAEDEN_KNOCKBACK_RADIUS + 1.5f;
// A straight line that stays at least this far from Kil'jaeden's center counts as clear of the
// Knockback, so a move along it doesn't go around the ring.
inline constexpr float KILJAEDEN_ROUTE_LINE_CLEARANCE = KILJAEDEN_KNOCKBACK_RADIUS + 1.0f;
// How far past its tangent a bot going around Kil'jaeden aims along the ring, in radians.
inline constexpr float KILJAEDEN_ROUTE_LEAD_ANGLE = 0.3f;

// How often the ranged position action checks the group for ranged bots that joined or left.
inline constexpr uint32 KILJAEDEN_RANGED_ASSIGNMENT_REBUILD_INTERVAL_MS = 2 * IN_MILLISECONDS;

inline std::array const KILJAEDEN_DRAGON_ORB_DATA = {
    Id(SwpObjectData::DATA_DRAGON_ORB_1),
    Id(SwpObjectData::DATA_DRAGON_ORB_2),
    Id(SwpObjectData::DATA_DRAGON_ORB_3),
    Id(SwpObjectData::DATA_DRAGON_ORB_4),
};

inline std::array const KILJAEDEN_DRAGON_SPELLS = {
    Id(SwpSpells::SPELL_SHIELD_OF_THE_BLUE),
    Id(SwpSpells::SPELL_DRAGON_BREATH_HASTE),
    Id(SwpSpells::SPELL_DRAGON_BREATH_REVITALIZE),
};
// Breath: Haste and Breath: Revitalize are 13 yd, 90° cones on allies, so outside Darkness the
// dragon stops a little under half that from its target and looks for a cluster of roughly the same
// to cover at once.
inline constexpr float KILJAEDEN_DRAGON_BREATH_STANDOFF = 6.0f;
inline constexpr float KILJAEDEN_DRAGON_STANDOFF_TOLERANCE = 1.0f;
inline constexpr float KILJAEDEN_DRAGON_CLUSTER_RADIUS = 6.0f;
inline constexpr uint8 KILJAEDEN_DRAGON_MIN_CLUSTER_SIZE = 3;
// A breath cone is aimed when it is cast, and a turn takes effect only on the dragon's next update,
// so the dragon breathes only once it faces its target within 7.5°.
inline constexpr float KILJAEDEN_DRAGON_BREATH_FACING_ARC = static_cast<float>(M_PI) / 12.0f;
// During Darkness the dragon breathes on the stack from this distance. The cone covers the whole
// stack from 3 yd, and the step onto the stack for the Shield then fits in its cast window.
inline constexpr float KILJAEDEN_DRAGON_STACK_BREATH_DISTANCE = 3.0f;
// The Shield is centered on the dragon, so it is cast from the stack position itself.
inline constexpr float KILJAEDEN_DRAGON_SHIELD_DISTANCE = 1.0f;

// Shield of the Blue (45848) lasts 5s, so once Darkness of a Thousand Souls has less than 4.5s
// left before it lands, the dragon moves onto the stack and casts it.
inline constexpr int32 SHIELD_OF_THE_BLUE_CAST_WINDOW_MS = 4500;
// Fire Bloom (45641) puts a 20s aura on five players that every 2s hits the bearer and every ally
// within 10 yd of it (45642). Bots with Fire Bloom wait this far from the Darkness stack until the
// Shield cast window, when they join the stack and the Shield clears the aura.
inline constexpr float FIRE_BLOOM_STANDOFF = 15.0f;

// An Armageddon's meteor lands 8.5s after its spot on the ground is marked. The marker despawns
// at a random 8-10s, and a despawn before the impact cancels the meteor, so about a quarter never
// land. That looks like a script bug, but I can't say for sure it's not Blizzlike.
inline constexpr uint32 ARMAGEDDON_HAZARD_DURATION_MS = 8500;
// Bots continue to stay away from the marked spot until 1s after the impact so they don't react the
// instant a meteor lands.
inline constexpr uint32 ARMAGEDDON_AVOIDANCE_DURATION_MS =
    ARMAGEDDON_HAZARD_DURATION_MS + 1 * IN_MILLISECONDS;
// Melee wait this long before leaving a position marked by a new Armageddon. Modeling shows fewer
// hits on melee than leaving at once, probably because when the next Armageddon marks its target 2s
// later, melee are less likely to be partway to another position, where the Armageddon would land
// on their route rather than on a position.
inline constexpr uint32 ARMAGEDDON_MELEE_LEAVE_DELAY_MS = 1 * IN_MILLISECONDS;
inline constexpr float ARMAGEDDON_HAZARD_RADIUS = 9.0f; // no combat reaches added
inline constexpr float ARMAGEDDON_CLEARANCE = ARMAGEDDON_HAZARD_RADIUS + 2.0f;
// How often the ranged reshuffle is redone while Armageddons are up. A new one appears at most
// every 2s and lands 8.5s later, so this costs little of the time to move.
inline constexpr uint32 ARMAGEDDON_ASSIGNMENT_REBUILD_INTERVAL_MS = 500;
// At most this many ranged bots may share a slot when an Armageddon forces a reshuffle.
inline constexpr uint8 KILJAEDEN_MAX_BOTS_PER_RANGED_SLOT = 2;
// Tight enough that ranged on neighboring slots (11.5 yd apart) will be sufficiently far apart that
// Fire Bloom (10 yd) won't splash between them.
inline constexpr float KILJAEDEN_RANGED_ARRIVAL_DISTANCE = 0.5f;

// The controller's spawn. Kil'jaeden is summoned above it and never moves, so it is his center too.
inline Position const SUNWELL_CENTER_POSITION = { 1698.450f, 628.030f, 28.199f };

// By KiljaedenHand. The raid enters from the southeast, so the center Hand is the nearest.
inline std::array const KILJAEDEN_HAND_SPAWN_POSITIONS = {
    Position{ 1684.099f, 618.848f, 27.670f },
    Position{ 1688.380f, 641.100f, 27.500f },
    Position{ 1702.620f, 611.190f, 27.660f },
};

// Also where the raid stacks for Shield of the Blue during Darkness of a Thousand Souls.
inline Position const KILJAEDEN_TANK_POSITION =       { 1705.876f, 636.145f, 27.836f };
// Melee other than tanks are assigned to one of these positions, alternating by group order.
inline Position const KILJAEDEN_S_MELEE_POSITION =    { 1684.160f, 630.488f, 27.215f };
inline Position const KILJAEDEN_E_MELEE_POSITION =    { 1702.162f, 614.013f, 27.516f };
// Melee with Fire Bloom wait here (between the standard positions, farther back from Kil'jaeden) to
// avoid splashing their groups. Also serves as an emergency fallback position when Armageddons
// target both standard positions.
inline Position const KILJAEDEN_MELEE_BACK_POSITION = { 1687.648f, 616.227f, 27.447f };

// Filled in index order, healers first, then ranged DPS, each by GUID. Slots 0-6 are the best
// healer points and 7-8 the best for an 8th and 9th healer, but the fill order is not contingent on
// how many healers vs. ranged DPS are in the raid. The positions are 11.5 yd apart so Fire Bloom
// on one bot, or an Armageddon or Shadow Spike at a position, does not damage other positions. If
// there are more than 19 ranged bots, excess bots share the least used slot, in the same order.
inline std::array const KILJAEDEN_RANGED_POSITIONS = {
    Position{ 1714.670f, 628.720f, 27.326f },
    Position{ 1697.702f, 644.247f, 27.402f },
    Position{ 1717.152f, 639.949f, 28.405f },
    Position{ 1708.668f, 647.713f, 28.458f },
    Position{ 1700.184f, 655.477f, 28.050f },
    Position{ 1719.633f, 651.178f, 28.050f },
    Position{ 1711.149f, 658.942f, 28.050f },
    Position{ 1689.218f, 652.011f, 28.050f },
    Position{ 1725.635f, 632.186f, 28.050f },
    Position{ 1678.253f, 648.546f, 28.050f },
    Position{ 1723.154f, 620.957f, 28.050f },
    Position{ 1691.700f, 663.240f, 28.050f },
    Position{ 1736.601f, 635.651f, 28.050f },
    Position{ 1728.117f, 643.415f, 28.050f },
    Position{ 1702.665f, 666.706f, 28.050f },
    Position{ 1730.598f, 654.644f, 28.357f },
    Position{ 1722.115f, 662.408f, 28.246f },
    Position{ 1734.119f, 624.422f, 28.050f },
    Position{ 1720.672f, 609.728f, 28.050f },
};
inline constexpr uint8 KILJAEDEN_TOTAL_RANGED_SLOT_COUNT =
    std::tuple_size_v<decltype(KILJAEDEN_RANGED_POSITIONS)>;

GuidVector FindKiljaedenAddGuids(Player* bot);
std::vector<Unit*> GetKiljaedenHands(PlayerbotAI* botAI);
bool AreKiljaedenHandsDefeated(Player* bot);
Creature* GetNearestSinisterReflection(Player* bot);
bool IsKiljaedenHandControlClaimed(Unit* hand);
void ClaimKiljaedenHandControl(Unit* hand);
std::optional<KiljaedenHand> GetKiljaedenHandIdentity(Unit* hand);
Unit* GetKiljaedenSkullHand(PlayerbotAI* botAI);
bool AreKiljaedenHandTanksAssigned(PlayerbotAI* botAI);
Player* GetKiljaedenHandTank(PlayerbotAI* botAI, KiljaedenHand which);
bool TryGetKiljaedenMisdirect(PlayerbotAI* botAI, Unit*& hand, Player*& tank);
Unit* GetKiljaedenTankedHand(PlayerbotAI* botAI);
bool TryGetKiljaedenControlledHand(PlayerbotAI* botAI, Unit*& hand);
void AddKiljaedenArmageddon(uint32 instanceId, Position const& destination);
// Armageddons younger than minAgeMs are ignored.
bool IsOutsideKiljaedenArmageddons(
    uint32 instanceId, Position const& position, uint32 minAgeMs = 0);
void PruneExpiredKiljaedenArmageddons(uint32 instanceId);
void EnsureKiljaedenRangedAssignments(Player* bot);
void EnsureKiljaedenRangedArmageddonAssignments(Player* bot);
bool IsKiljaedenCastingDarknessOfAThousandSouls(Unit* kiljaeden);
int32 GetKiljaedenDarknessTimeLeftMs(Unit* kiljaeden);
bool IsKiljaedenStartDpsHoldActive(PlayerbotAI* botAI);
bool AreKiljaedenPositionsActive(Player* bot);
bool IsLineThroughKiljaedenKnockback(Position const& from, Position const& to);
bool IsMeleeBlockedByKiljaedenKnockback(Position const& from, Position const& target);
bool GetKiljaedenStepToPosition(
    Player* bot, Position const& destination, float arrivalDist, float& stepX, float& stepY);
Position GetKiljaedenFireBloomWaitPosition(Player* bot);
bool CanClearKiljaedenFireBloomWithImmunity(Player* bot, Unit* kiljaeden);
bool HasKiljaedenFireBloomNearSunwell(Player* bot);
std::vector<GameObject*> GetKiljaedenDragonOrbs(Player* bot);
bool UpdateKiljaedenDragonOrbUser(PlayerbotAI* botAI);
bool UpdateKiljaedenDragonOrbUserAnnouncement(PlayerbotAI* botAI);
Player* GetKiljaedenDragonOrbUser(Player* bot);
bool HasUsedKiljaedenDragonOrb(Player* bot);
bool HasKiljaedenDragonAura(Player* bot);
Unit* GetKiljaedenControlledDragon(Player* bot);
bool CastKiljaedenDragonSpell(Unit* dragon, uint32 spellId);
Player* FindBestKiljaedenDragonClusterTarget(Player* bot, Unit* dragon, uint32 spellId);
Player* FindClosestKiljaedenDragonTarget(Player* bot, Unit* dragon, uint32 spellId = 0);
bool HasStaleRootFlag(Player* bot);
bool ReleaseStaleRootFlag(Player* bot);

// Shared encounter state

struct KiljaedenEncounterState
{
    std::vector<KiljaedenArmageddon> armageddons;
    std::unordered_map<ObjectGuid, uint8> rangedAssignments;
    std::unordered_map<ObjectGuid, uint8> rangedArmageddonAssignments;
    std::unordered_map<ObjectGuid, uint32> handControlClaims;
    KiljaedenHandsPlan handsPlan;
    std::unordered_set<ObjectGuid> dragonOrbUsers;
    std::unordered_set<ObjectGuid> trackedArmageddonTargets;
    std::optional<uint32> rangedAssignmentRebuildMs;
    std::optional<uint32> rangedArmageddonRebuildMs;
    std::optional<uint32> dpsHoldStartMs;
};

KiljaedenEncounterState& KiljaedenState(uint32 instanceId);
KiljaedenEncounterState* FindKiljaedenState(uint32 instanceId);

}

#endif
