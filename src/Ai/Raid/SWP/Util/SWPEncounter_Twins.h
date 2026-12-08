/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERTWINS_H
#define PLAYERBOTS_SWPENCOUNTERTWINS_H

#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include "SharedDefines.h"
#include "SWPShared.h"
#include <array>
#include <optional>
#include <vector>

class Player;
class Unit;

namespace SwpHelpers
{

struct EredarTwinsConflagrationImpact
{
    ObjectGuid targetGuid;
    uint32 recordedMs = 0;
};

// The twins whose threat cap the bot has reached; empty for a twin the bot may still attack.
struct EredarTwinsThreatHolds
{
    ObjectGuid sacrolash;
    ObjectGuid alythess;
};

// Players typically tank Alythess with a protection paladin, since it can hold threat both at range
// and on the move. The bots don't need one because their tank positions stay in her melee range, so
// any tank class works, but the strategy still prefers a paladin to match the usual setup.
inline constexpr EncounterHelpers::ClassRole ALYTHESS_PALADIN_TANK_ROLE = {
    .playerClass = CLASS_PALADIN,
    .requiredSpec = PALADIN_TAB_PROTECTION,
    .role = { "class_role_alythess_paladin_tank", "Alythess paladin tank" },
    .candidate = { "class_role_class_protection_paladin", "Protection Paladin" },
};
// 60 yd covers the twins' room, including the balcony above it.
inline constexpr float EREDAR_TWINS_CLASS_ROLE_ANNOUNCE_DISTANCE = 60.0f;
// Beyond this 2D distance, the announcement is forgotten, so a raid that returns hears it again.
inline constexpr float EREDAR_TWINS_CLASS_ROLE_REARM_DISTANCE = 150.0f;

// A bot above this height is considered on the balcony.
inline constexpr float EREDAR_TWINS_BALCONY_Z = 50.0f;
// Tighter than SWP_ARRIVAL_DISTANCE because the balcony stack must stay at the edge to remain in
// sight, the step-aside action has little room to maneuver in, the Conflagration target must safely
// clear the group, and Sacrolash ends as far off her hold as her tank is off its position, leaving
// the melee behind her little room before Alythess is in their AoE range, which must be avoided so
// that melee don't pull threat on her.
inline constexpr float EREDAR_TWINS_ARRIVAL_DISTANCE = 1.0f;

// Grace period for the tanks to build threat before the rest of the raid opens fire.
inline constexpr uint32 EREDAR_TWINS_DPS_HOLD_MS = 8 * IN_MILLISECONDS;
// DPS cooldowns are held until Sacrolash is at this health, so her tanks build a threat lead.
// Conflagration picks one of Sacrolash's six highest on threat, other than her victim.
inline constexpr float EREDAR_TWINS_MAX_DPS_HEALTH_PCT = 80.0f;
// Non-tanks stop at this share of a tank's threat. For Sacrolash, that is her second-highest tank
// on threat, or her only tank if she has just one.
inline constexpr float SACROLASH_THREAT_HOLD_RATIO = 0.8f;
inline constexpr float ALYTHESS_THREAT_HOLD_RATIO = 0.9f;
inline constexpr uint32 EREDAR_TWINS_THREAT_HOLDS_CACHE_INTERVAL_MS = 100;

inline constexpr uint32 EREDAR_TWINS_BLAZE_CACHE_INTERVAL_MS = 200;
// Every position tested for Blaze patches moves with Alythess and is within 9.1 yd of her, and no
// clearance is over 4.5 yd, so this leaves her about 9 yd to drift from her spawn.
inline constexpr float BLAZE_SEARCH_RADIUS = 25.0f;
// A Blaze patch burns players and pets within 3 yd of its center.
inline constexpr float BLAZE_HAZARD_RADIUS = 3.0f;
inline constexpr float BLAZE_CLEARANCE = BLAZE_HAZARD_RADIUS + 1.5f;
// Each Blaze leaves a patch under the tank, and the positions are at least 4.67 yd apart against a
// 4.5 yd clearance, so the tank must be precise in stopping on its positions.
inline constexpr float ALYTHESS_TANK_ARRIVAL_DISTANCE = 0.2f;
// The Alythess tank's first position, which is the one nearest its landing.
inline constexpr uint8 ALYTHESS_TANK_FIRST_INDEX = 3;

inline constexpr uint8 FLAME_TOUCHED_PROTECT_STACKS = 5;
// An immunity clears Flame Sear and every Flame Touched stack, so it is used only while Flame Sear
// (6s) has at least this long left, with most of its damage still to come.
inline constexpr int32 FLAME_SEAR_MIN_REMAINING_MS = 4 * IN_MILLISECONDS;

// Bots wait to react to Conflagration to make the action look more realistic.
inline constexpr int32 CONFLAGRATION_DELAY_MS = 300;
// The missile (speed 30) lands up to ~1.5s after the cast ends, so the target stays clear of the
// group this long after the cast.
inline constexpr uint32 CONFLAGRATION_IMPACT_WINDOW_MS = 2 * IN_MILLISECONDS;

// A Shadow Nova that hits a bot this far off the stack still reaches the farthest Alythess tank
// position to clear the tank's Flame Touched stacks (9.6 yd from the stack, of 10 yd).
inline constexpr float EREDAR_TWINS_P2_STACK_ARRIVAL_DISTANCE = 0.3f;
// A bot within this distance of a waypoint heads for the next point on the route. It is larger
// than the phase 2 stack's arrival distance, so a bot never stops at a waypoint.
inline constexpr float EREDAR_TWINS_WAYPOINT_REACHED_DISTANCE = 1.0f;
inline constexpr float EREDAR_TWINS_ROUTE_LEG_TOLERANCE = 0.5f;
// Moves to the phase 2 stack keep at least this far from every Alythess tank position.
inline constexpr float BLAZE_ROUTE_CLEARANCE = BLAZE_HAZARD_RADIUS + 1.4f;
// A Blaze patch's 3 yd radius, plus the phase 2 stack's 0.3 yd arrival and a margin.
inline constexpr float EREDAR_TWINS_P2_BLAZE_CLEARANCE = BLAZE_HAZARD_RADIUS + 0.8f;

inline Position const ALYTHESS_START_POSITION = { 1819.180f, 625.539f, 33.4038f };
// Midway between the twins' spawns.
inline Position const EREDAR_TWINS_ROOM_CENTER = { 1816.580f, 625.725f, 33.404f };
// All tank positions are in Alythess's melee range (4.7-5.0 yd from her) and within Sacrolash's
// Shadow Blades radius (20 yd), which clears the tank's Flame Touched stacks. Visited in order.
inline std::array const ALYTHESS_TANK_POSITIONS = {
    Position{ 1820.310f, 630.150f, 33.404f },
    Position{ 1815.800f, 628.800f, 33.404f },
    Position{ 1814.700f, 624.200f, 33.404f },
    Position{ 1818.100f, 621.000f, 33.404f },
    Position{ 1822.840f, 622.117f, 33.404f },
};
// Replaces the last tank position in phase 2. The move from the last position to the first passes
// 2.46 yd from Alythess, inside her back-away distance once Empower and a tank's Bloodlust grow
// their combat reaches (2.6 yd). From here, it passes no closer than 2.78 yd from her.
inline Position const ALYTHESS_EMPOWERED_LAST_TANK_POSITION =   { 1823.400f, 622.500f, 33.404f };
// Every Sacrolash tank stands here. Her tank backs along the line from her spawn point, so she ends
// 4.5 yd short of this position, 16.7 yd from Alythess and facing away. Melee behind her (up to
// 4.75 yd) stay 12 yd from Alythess, so standard 8 yd AoEs (such as Whirlwind) don't hit her (after
// accounting for her 2.5 yd combat reach), and clear of Blazes on the Alythess tank positions.
inline Position const SACROLASH_TANK_POSITION =                 { 1799.000f, 618.900f, 33.404f };

// On the edge of the balcony, where the ranged stack stands.
inline Position const EREDAR_TWINS_P1_RANGED_POSITION =         { 1808.076f, 603.460f, 51.684f };
// A bot other than the Alythess tank that pulls her aggro moves to one of these, on the balcony or
// the floor, so her Blazes don't land on the bots stacked with it.
inline Position const EREDAR_TWINS_P1_RANGED_ASIDE_POSITION =   { 1813.000f, 602.000f, 51.610f };
inline Position const EREDAR_TWINS_FLOOR_ASIDE_POSITION =       { 1817.200f, 616.000f, 33.404f };
// Conflagration hits players within 8 yd of its target, who then burn players within 8 yd of them.
// Bots targeted by Conflagration run to one of these positions, based on whether they are on the
// balcony or floor, which are comfortably clear of the phase 1 ranged and melee positions.
inline Position const EREDAR_TWINS_BALCONY_CONFLAG_POSITION =   { 1801.133f, 584.456f, 50.696f };
inline Position const EREDAR_TWINS_FLOOR_CONFLAG_POSITION =     { 1807.400f, 635.800f, 33.404f };

// The landing positions for bots' jumps from the balcony are about 13 yd from the ranged balcony
// position, which is about as far as a player can jump from the same place.
inline Position const EREDAR_TWINS_SACROLASH_LANDING_POSITION = { 1808.100f, 616.500f, 33.404f };
inline Position const EREDAR_TWINS_ALYTHESS_LANDING_POSITION =  { 1818.600f, 611.000f, 33.404f };

// Phase 2: everybody but the Alythess tank stacks here, in her melee range on her far side from
// Sacrolash. A Shadow Nova on the stack reaches the tank at every position (farthest 9.6 yd).
inline Position const EREDAR_TWINS_P2_STACK_POSITION =          { 1823.900f, 626.900f, 33.404f };
// Hunters' shots fail within melee range of the target, 6.08 yd from Empowered Alythess's center
// (6.53 yd with Bloodlust), so they stand just outside it, which is 1.8 yd from the stack.
inline Position const EREDAR_TWINS_P2_HUNTER_POSITION =         { 1825.430f, 627.790f, 33.404f };
// Waypoints used for bots to move to their phase 2 positions, to allow them to route around the
// Alythess tank positions where Blazes sit.
inline Position const EREDAR_TWINS_P2_POSITION_0_WAYPOINT =     { 1816.300f, 639.800f, 33.404f };
inline Position const EREDAR_TWINS_P2_STACK_WAYPOINT =          { 1828.800f, 628.400f, 33.404f };
inline Position const EREDAR_TWINS_P2_POSITION_4_WAYPOINT =     { 1827.000f, 618.500f, 33.404f };
inline Position const EREDAR_TWINS_P2_POSITION_3_WAYPOINT =     { 1818.600f, 611.000f, 33.404f };
inline Position const EREDAR_TWINS_P2_POSITION_2_WAYPOINT =     { 1808.100f, 616.500f, 33.404f };
// If a stray Blaze patch (most likely from a human tank on Alythess) lands on a bot's phase 2
// position, the bot moves to the first of these positions that is clear of every patch.
inline std::array const EREDAR_TWINS_P2_FALLBACK_POSITIONS = {
    Position{ 1827.800f, 628.000f, 33.404f },
    Position{ 1816.700f, 634.200f, 33.404f },
    Position{ 1821.700f, 616.900f, 33.404f },
    Position{ 1810.500f, 623.000f, 33.404f },
};

Unit* FindAlythess(Player* bot);
Unit* FindSacrolash(Player* bot);
Position GetAlythessTankPosition(Unit* alythess, uint8 index);
Position GetEredarTwinsStepAsidePosition(Unit* alythess, bool onBalcony);
Position GetEredarTwinsPhase2RouteTarget(PlayerbotAI* botAI, Unit* alythess);
bool UpdateEredarTwinsClassRoleAnnouncement(PlayerbotAI* botAI);
Player* GetAlythessTank(Player* player);
bool IsAlythessTank(Player* player);
bool IsHoldingAlythessAggro(Player* player, Unit* alythess);
Player* GetSacrolashPullTank(Player* bot);
bool IsSacrolashTank(Player* player);
Player* GetSacrolashSecondTank(Player* bot, Unit* sacrolash);
bool IsAlythessPullMisdirectHunter(Player* bot);
bool IsEredarTwinsStartHoldWindowActive(Player* bot);
bool IsEredarTwinsStartHoldActive(Player* bot);
EredarTwinsThreatHolds FindEredarTwinsThreatHolds(Player* bot);
GuidVector FindEredarTwinsBlazeGuids(Player* bot);
bool IsAlythessTankPositionSafe(PlayerbotAI* botAI, Position const& position);
ObjectGuid GetEredarTwinsConflagrationTargetGuid(Unit* alythess, Unit* sacrolash);
bool IsEredarTwinsConflagrationTarget(Player* bot, Unit* alythess, Unit* sacrolash);
bool IsEredarTwinsConflagrationActive(Player* bot, Unit* alythess, Unit* sacrolash);
Player* FindEredarTwinsStunnedConflagrationTarget(Player* bot);
void RecordEredarTwinsConflagrationImpact(Player* target);

// Shared encounter state

struct EredarTwinsEncounterState
{
    std::optional<EredarTwinsConflagrationImpact> conflagrationImpact;
    std::optional<uint32> dpsHoldStartMs;
};

EredarTwinsEncounterState& EredarTwinsState(uint32 instanceId);
EredarTwinsEncounterState* FindEredarTwinsState(uint32 instanceId);

}

#endif
