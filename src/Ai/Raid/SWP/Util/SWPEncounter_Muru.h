/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERMURU_H
#define PLAYERBOTS_SWPENCOUNTERMURU_H

#include "ObjectGuid.h"
#include "Position.h"
#include "SWPShared.h"
#include <optional>
#include <unordered_map>
#include <vector>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace SwpHelpers
{

struct MuruEncounterTargets
{
    Unit* muru = nullptr;
    Unit* entropius = nullptr;
    std::vector<Unit*> voidSentinels;
    std::vector<Unit*> voidSpawns;
    std::vector<Unit*> furyMages;
    std::vector<Unit*> berserkers;
};

struct MuruTargetFacts
{
    MuruEncounterTargets targets;
    bool isMuruPhase = false;
    bool darknessActive = false;
    bool isMelee = false;
    bool isShadowPriest = false;
    bool isOtherRanged = false;
    bool isMuruHeld = false;
    bool holdsStack = false;
    float standardSpellRange = 0.0f;
};

inline constexpr uint32 MURU_UNIT_CACHE_INTERVAL_MS = 200;
// Measured from M'uru's spawn point. The Shadowsword adds are summoned up to 55 yd away, and the
// Void Sentinel portals are within 42 yd.
inline constexpr float MURU_ROOM_SEARCH_RADIUS = 70.0f;

// DPS cooldowns are held until M'uru is at this health. Threat is no issue, so the hold is just to
// allow for initial positioning and can end earlier than the standard BOSS_ENGAGED_HEALTH_PCT.
inline constexpr float MURU_MAX_DPS_HEALTH_PCT = 97.0f;
inline constexpr float MURU_MISDIRECT_MIN_TARGET_HEALTH_PCT = 80.0f;
// A Void Sentinel below this health can be attacked by ranged, even if untanked.
inline constexpr float MURU_VOID_SENTINEL_FINISH_HEALTH_PCT = 10.0f;
// Shadow Pulse (46087) is a 10 yd AoE centered on the Void Sentinel, pulsed every 3s by 46086.
inline constexpr float MURU_SHADOW_PULSE_HAZARD_RADIUS = 10.0f;
// Melee end up about 4 yd from their target.
inline constexpr float MURU_MELEE_ADD_MIN_DISTANCE_FROM_SENTINEL =
    MURU_SHADOW_PULSE_HAZARD_RADIUS + 5.0f;

// Hunters and shamans leave a new Spell Fury this long for a mage to Spellsteal, which allows for a
// mage's global cooldown to be available. If not stolen by that point, the aura can be purged.
inline constexpr uint32 SPELL_FURY_MAGE_PRIORITY_MS = 2 * IN_MILLISECONDS;
// The enslaved Void Spawn keeps its victim unless one of the same kind is this much nearer to it.
inline constexpr float MURU_TARGET_SWITCH_MARGIN = 10.0f;
// Radius of Shadow Bolt Volley (46082), which is centered on the enslaved Void Spawn.
inline constexpr float MURU_SHADOW_BOLT_VOLLEY_RADIUS = 20.0f;

// Darkness cycle: from the pull, M'uru's aura 45998 triggers the 3s pre-effect 45999 on it every
// 45s, whose own tick casts 45996, the Darkness zone at M'uru's position, doing 3k a second for
// 20s. The Darkness zone is a dynamic object, not an aura on M'uru, so it outlasts the aura wipe
// when M'uru's phase ends.
inline constexpr uint32 MURU_DARKNESS_PRE_EFFECT_MS = 3 * IN_MILLISECONDS;
inline constexpr uint32 MURU_DARKNESS_DURATION_MS = 20 * IN_MILLISECONDS;
// From the pre-effect's start, the main and second assist tanks go to their holding positions,
// clear of the Dark Fiends but placed to guard everyone else, and take only adds near them.
// After the window, tanks may go farther.
inline constexpr uint32 MURU_DARKNESS_EARLY_WINDOW_MS = 10 * IN_MILLISECONDS;
// The Darkness zone hits a player whose center is within this distance of M'uru's: 15 yd plus a
// player's 1.5 yd combat reach.
inline constexpr float MURU_DARKNESS_HAZARD_RADIUS = 16.5f;
inline constexpr float MURU_DARKNESS_CLEARANCE = MURU_DARKNESS_HAZARD_RADIUS + 3.5f;
// Melee and the enslaved Void Spawn don't attack a unit this close to M'uru during Darkness: 5 yd
// melee range, 1.5 yd margin.
inline constexpr float MURU_DARKNESS_MELEE_TARGET_DISTANCE = MURU_DARKNESS_HAZARD_RADIUS + 6.5f;
// During Darkness, melee take only targets within this distance of their holding position: the
// stack, or the entrance for the second assist tank.
inline constexpr float MURU_HOLDING_POSITION_RADIUS = 25.0f;
// In phase 1, tanks won't try to pick up anything farther than this distance from the ranged stack
// so they don't end up holding adds out of attack range.
inline constexpr float MURU_MAX_TARGET_DISTANCE_FROM_STACK = 32.0f;

// A Dark Fiend detonates when it comes within 7 yd (center to center) of the player it chases.
// That player is picked at random, so everyone keeps clear of every fiend just in case.
inline constexpr float DARK_FIEND_BLAST_RANGE = 7.0f;
inline constexpr float DARK_FIEND_CLEARANCE = DARK_FIEND_BLAST_RANGE + 5.0f;
// Mass Dispel (32375) is ground targeted and dispels every unit within this distance of the point
// it is cast at.
inline constexpr float MURU_MASS_DISPEL_RADIUS = 15.0f;

// The phase change hold: below this health, no one attacks M'uru while a Void Sentinel is up or
// while more than MURU_PHASE_CHANGE_DARKNESS_LEFT_MS of a Darkness zone is left. So phase 2 never
// starts with the most dangerous add up, or with more than 1s of Darkness left. A pre-effect isn't
// held for, because the aura wipe at the end of M'uru's phase removes it before it casts the zone.
inline constexpr float MURU_PHASE_CHANGE_HOLD_HEALTH_PCT = 5.0f;
inline constexpr uint32 MURU_PHASE_CHANGE_DARKNESS_LEFT_MS = 10 * IN_MILLISECONDS;

// Hold DPS on Entropius this long after it first appears to let the main tank get aggro.
inline constexpr uint32 ENTROPIUS_DPS_HOLD_MS = 5 * IN_MILLISECONDS;
// Once phase 1's adds are dead, ranged move once to their own points on a ring this far from
// M'uru's spawn, an initial spread against Singularities, void zones, and Dark Fiends. Afterward,
// they only keep ENTROPIUS_RANGED_SPACING from the nearest player.
inline constexpr float ENTROPIUS_RANGED_SPREAD_RADIUS = 25.0f;
inline constexpr float ENTROPIUS_RANGED_SPACING = 4.0f;

// A void zone (25879) hits within 3 yd of its center (46264). For its first 3s it carries 46265,
// which summons a Dark Fiend at its center when it ends, so a new zone is kept at the fiend's
// clearance.
inline constexpr float MURU_VOID_ZONE_HAZARD_RADIUS = 3.0f;
inline constexpr float MURU_VOID_ZONE_CLEARANCE = MURU_VOID_ZONE_HAZARD_RADIUS + 1.5f;
// How far a bot looks for a position clear of every void zone and fiend.
inline constexpr float MURU_CLEAR_POSITION_SEARCH_RADIUS = 15.0f;
// The search steps out 1 yd at a time, so the position it finds can be under 1 yd farther from a
// void zone or Dark Fiend than the distance bots keep from it. Stopping at the standard 2 yd
// SWP_ARRIVAL_DISTANCE could leave the bot closer than that distance.
inline constexpr float MURU_CLEAR_POSITION_ARRIVAL_DISTANCE = 0.5f;

// A Singularity traps everyone within 7 yd of its center (46230), beginning 8s after it appears.
// Bots run away as soon as it appears. Entropius's victim keeps farther away than other bots to
// leave space for melee to stay on Entropius.
inline constexpr float SINGULARITY_HAZARD_RADIUS = 7.0f;
inline constexpr float SINGULARITY_CLEARANCE = SINGULARITY_HAZARD_RADIUS + 3.0f;
inline constexpr float SINGULARITY_TANK_CLEARANCE = 20.0f;
inline constexpr float SINGULARITY_SEARCH_RADIUS = 30.0f;

// M'uru's spawn point. M'uru never moves, and Entropius is summoned here.
inline Position const MURU_CENTER_POSITION =               { 1816.250f, 625.484f, 69.604f };
// The ranged stack in phase 1: 26.2 yd from M'uru, 9.7 yd outside the Darkness zone.
inline Position const MURU_STACK_POSITION =                { 1836.532f, 608.957f, 71.222f };
// The second assist tank's guard position, between the stack and where half of each Shadowsword
// wave spawns (a Fury Mage and two Berserkers, by the room gate): 5.1 yd from the stack and 9.2 yd
// from that spawn point. The other half spawns by the passage gate to the Sunwell, 80.8 yd from
// the stack, far enough that tanks easily pick those adds up before they arrive.
inline Position const MURU_ENTRANCE_POSITION =             { 1840.567f, 605.769f, 71.250f };
// Sentinels spawn at many points, so the first assist tank takes each one to whichever of these is
// nearer. Both positions are clear of the ranged stack and Darkness.
inline Position const MURU_VOID_SENTINEL_N_TANK_POSITION = { 1840.448f, 630.605f, 70.567f };
inline Position const MURU_VOID_SENTINEL_E_TANK_POSITION = { 1814.960f, 601.646f, 70.547f };

// Target priority by role, best first.
inline std::vector<SwpNpcs> const MURU_SHADOW_PRIEST_TARGET_PRIORITY = {
    SwpNpcs::NPC_MURU,
    SwpNpcs::NPC_VOID_SENTINEL,
    SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE,
    SwpNpcs::NPC_SHADOWSWORD_BERSERKER,
    SwpNpcs::NPC_ENTROPIUS,
};
inline std::vector<SwpNpcs> const MURU_RANGED_TARGET_PRIORITY = {
    SwpNpcs::NPC_VOID_SENTINEL,
    SwpNpcs::NPC_VOID_SPAWN,
    SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE,
    SwpNpcs::NPC_SHADOWSWORD_BERSERKER,
    SwpNpcs::NPC_MURU,
    SwpNpcs::NPC_ENTROPIUS,
};
inline std::vector<SwpNpcs> const MURU_MELEE_TARGET_PRIORITY = {
    SwpNpcs::NPC_MURU,
    SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE,
    SwpNpcs::NPC_SHADOWSWORD_BERSERKER,
    SwpNpcs::NPC_ENTROPIUS,
};

bool IsMuruPhaseActive(Unit* muru);
bool IsMuruDarknessActive(Unit* muru);
bool IsMuruDarknessEarlyWindowActive(Unit* muru);
bool IsMeleeTargetInMuruDarkness(Unit* muru, Unit* target);
Position const& GetMuruHoldingPosition(Player* bot);
bool IsMuruPhaseChangeHoldActive(PlayerbotAI* botAI, Unit* muru);
bool IsMuruHeldForBot(PlayerbotAI* botAI, Unit* muru);
bool ShouldMuruPetsBePassive(PlayerbotAI* botAI, Unit* muru);
Unit* GetMuruPetTarget(PlayerbotAI* botAI, Creature* pet, Unit* muru);
bool IsSpellFuryReservedForMages(Unit* furyMage);
bool IsEntropiusDpsHoldActive(Player* bot);
GuidVector FindMuruUnitGuids(Player* bot);
void GatherMuruEncounterTargets(PlayerbotAI* botAI, MuruEncounterTargets& targets);
std::vector<SwpNpcs> const& GetMuruTargetPriority(MuruTargetFacts const& facts);
bool IsMuruVoidSentinelAttackable(Unit* voidSentinel);
bool IsMuruTargetAllowed(Player* bot, MuruTargetFacts const& facts, Unit* unit);
Unit* GetBestMuruTarget(Player* bot, MuruTargetFacts const& facts, SwpNpcs npc);
Unit* SelectNearestMuruTarget(
    Unit* currentTarget, std::vector<Unit*> const& candidates, Position const& origin);
Unit* FindMuruBerserkerToStun(PlayerbotAI* botAI);
Unit* FindMuruFuryMageToInterrupt(PlayerbotAI* botAI);
Unit* FindMuruFuryMageToSpellsteal(PlayerbotAI* botAI);
uint32 GetReadyBerserkerDisarm(Player* bot);
Unit* FindMuruBerserkerToDisarm(PlayerbotAI* botAI, uint32 disarm);
Position const& GetAssignedVoidSentinelTankPosition(Unit* voidSentinel);
bool IsTankingMuruVoidSentinel(PlayerbotAI* botAI);
Creature* GetNearestMuruSingularity(Player* bot);
std::vector<Creature*> GetMuruDarkFiends(PlayerbotAI* botAI);
bool IsMuruDarkFiendInSpellReach(PlayerbotAI* botAI, uint32 spellId);
bool IsMuruVoidSentinelTankedByOther(Player* bot, Unit* unit);
bool IsMuruVoidZoneNear(PlayerbotAI* botAI);
bool IsMuruDarkFiendNear(PlayerbotAI* botAI);
bool TryGetMuruClearPosition(PlayerbotAI* botAI, Position& destination);
float GetSingularityClearance(Player* bot, Unit* entropius);
Creature* FindAvailableVoidSpawnForEnslave(PlayerbotAI* botAI);
Creature* GetEnslavedVoidSpawn(Player* bot);

// Shared encounter state

struct MuruEncounterState
{
    std::unordered_map<ObjectGuid, uint8> voidSentinelTankAssignments;
    std::optional<uint32> entropiusDpsHoldStartMs;
};

MuruEncounterState& MuruState(uint32 instanceId);
MuruEncounterState* FindMuruState(uint32 instanceId);

}

#endif
