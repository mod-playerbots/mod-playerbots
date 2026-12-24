/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimGauntlet.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "GameObject.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ThorimColossus.h"
#include "ThorimSquads.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include "ThorimTargets.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{
struct GauntletWaypoint
{
    Position const* position;
    float radius;
};

std::array<GauntletWaypoint, ULDUAR_THORIM_GAUNTLET_WAYPOINTS> const leftLaneWaypoints = {{
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_1, 6.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_2, 6.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_5_YARDS_1, 5.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_1, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_2, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_3, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_2_YARDS_1, 2.0f},
}};

std::array<GauntletWaypoint, ULDUAR_THORIM_GAUNTLET_WAYPOINTS> const rightLaneWaypoints = {{
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_1, 6.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_2, 6.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_5_YARDS_1, 5.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_1, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_2, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_3, 10.0f},
    {&ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_2_YARDS_1, 2.0f},
}};

std::array<GauntletWaypoint, ULDUAR_THORIM_GAUNTLET_WAYPOINTS> const& LaneWaypoints(bool leftLane)
{
    return leftLane ? leftLaneWaypoints : rightLaneWaypoints;
}

constexpr uint32 THORIM_ARENA_LEVER_ENTRY = 194264;
constexpr float THORIM_LEVER_SEARCH_RANGE = 150.0f;
constexpr uint32 THORIM_FIRST_COLOSSUS_DOORS_ENTRY = 194557;

Position const THORIM_RUNE_GIANT_SPAWN(2134.57f, -440.318f, 438.331f);

bool OnThisInstance(Player const* member, Player const* bot)
{
    return member && member->IsInWorld() && member->GetMapId() == bot->GetMapId() &&
           member->GetInstanceId() == bot->GetInstanceId();
}

bool ThorimGauntletSquadWithin(Player* bot, ThorimEncounterState const& state, float distance)
{
    if (getMSTimeDiff(state.leadStepMs, getMSTime()) >= ULDUAR_THORIM_LEAD_STALL_MS)
        return true;

    Group* group = bot->GetGroup();
    if (!group)
        return true;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !OnThisInstance(member, bot) || !member->IsAlive() || !IsBotPlayer(member) ||
            PlayerbotAI::IsHeal(member) || SquadOf(state, member) != ThorimSquad::Gauntlet)
            continue;

        if (bot->GetDistance2d(member) > distance)
            return false;
    }

    return true;
}

bool ThorimColossusDoorsOpen(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    GameObject* doors = state && state->colossusDoorsGuid ? botAI->GetGameObject(state->colossusDoorsGuid) : nullptr;
    return doors && doors->GetGoState() == GO_STATE_ACTIVE;
}

bool ThorimGauntletLeaderFighting(PlayerbotAI* botAI, Player* bot)
{
    if (ThorimGauntletFighting(botAI, bot))
        return true;

    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsThorimGauntletMob(attacker))
            return true;

    return false;
}

bool ThorimCorridorTrashNear(PlayerbotAI* botAI)
{
    ThorimEncounterTargets targets;
    GatherThorimEncounterTargets(botAI, targets);

    auto const corridorTrash = [](Unit* unit)
    { return unit->GetEntry() == NPC_IRON_RING_GUARD || unit->GetEntry() == NPC_DARK_RUNE_ACOLYTE_G; };

    return std::any_of(targets.guards.begin(), targets.guards.end(), corridorTrash) ||
           std::any_of(targets.acolytes.begin(), targets.acolytes.end(), corridorTrash);
}

bool ThorimLeadShortOfPullLine(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimRunicSmashImminent(botAI))
        return false;

    bool leftLane = false;
    ThorimPreferredGauntletLane(botAI, leftLane);
    GauntletWaypoint const& pullLine = LaneWaypoints(leftLane)[ULDUAR_THORIM_GAUNTLET_WAYPOINTS - 1];
    return bot->GetPositionY() > pullLine.position->GetPositionY() + pullLine.radius;
}
}

Position const& GetThorimGauntletWaypoint(bool leftLane, uint8 index)
{
    return *LaneWaypoints(leftLane)[std::min<uint8>(index, ULDUAR_THORIM_GAUNTLET_WAYPOINTS - 1)].position;
}

bool ThorimGauntletLaneIndexInLane(WorldObject const* who, bool leftLane, uint8& index)
{
    if (!who)
        return false;

    auto const& lane = LaneWaypoints(leftLane);

    bool standing = false;
    uint8 nearest = 0;
    float nearestDistance = std::numeric_limits<float>::max();

    for (uint8 i = 0; i < ULDUAR_THORIM_GAUNTLET_WAYPOINTS; ++i)
    {
        float const distance = who->GetDistance(*lane[i].position);
        if (distance < lane[i].radius)
            standing = true;

        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = i;
        }
    }

    if (!standing)
        return false;

    index = nearest;
    return true;
}

bool ThorimGauntletLaneIndex(WorldObject const* who, uint8& index, bool& leftLane)
{
    if (ThorimGauntletLaneIndexInLane(who, true, index))
    {
        leftLane = true;
        return true;
    }

    if (ThorimGauntletLaneIndexInLane(who, false, index))
    {
        leftLane = false;
        return true;
    }

    return false;
}

bool ThorimResolveGauntletIndex(PlayerbotAI* botAI, Player* bot, uint8& index)
{
    if (!botAI || !bot)
        return false;

    bool lane = false;
    if (Player* leader = ThorimGauntletLeader(botAI))
        if (ThorimGauntletLaneIndex(leader, index, lane))
            return true;

    return ThorimGauntletLaneIndex(bot, index, lane);
}

namespace
{
Player* ThorimGauntletLeaderAmong(PlayerbotAI* botAI, bool withPlayers)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Group* group = bot ? bot->GetGroup() : nullptr;
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!group || !state || !state->squadsAssigned)
        return nullptr;

    if (ThorimPhase2Active(botAI))
        return nullptr;

    Player* tank = nullptr;
    Player* fallback = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!OnThisInstance(member, bot) || !member->IsAlive())
            continue;

        if (!IsBotPlayer(member))
        {
            if (withPlayers && HumanInGauntlet(member))
                return member;

            continue;
        }

        if (SquadOf(*state, member) != ThorimSquad::Gauntlet)
            continue;

        if (PlayerbotAI::IsTank(member))
            tank = tank ? tank : member;
        else if (!fallback && !PlayerbotAI::IsHeal(member))
            fallback = member;
    }

    return tank ? tank : fallback;
}
}

Player* ThorimGauntletLeader(PlayerbotAI* botAI) { return ThorimGauntletLeaderAmong(botAI, true); }

bool ThorimIsBotGauntletLeader(PlayerbotAI* botAI, Player* bot)
{
    return IsBotPlayer(bot) && ThorimGauntletLeader(botAI) == bot;
}

bool ThorimIsLeverBot(PlayerbotAI* botAI, Player* bot)
{
    return IsBotPlayer(bot) && ThorimGauntletLeaderAmong(botAI, false) == bot;
}

bool ThorimGauntletFighting(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive() || !target->IsInCombat() || !target->IsHostileTo(bot))
        return false;

    return IsThorimGauntletMob(target) && bot->GetDistance(target) <= ULDUAR_THORIM_DPS_TARGET_RANGE;
}

bool ThorimTrailsGauntletLeader(PlayerbotAI* botAI, Player* bot, Player* leader)
{
    if (!bot || !leader)
        return false;

    bool const healer = PlayerbotAI::IsHeal(bot);
    float const trail = healer ? ULDUAR_THORIM_GAUNTLET_TETHER_DISTANCE : ULDUAR_THORIM_LEAD_FOLLOW_DISTANCE;
    if (bot->GetDistance2d(leader) <= trail)
        return false;

    return healer || (!ThorimGauntletFighting(botAI, bot) && !ThorimFightingStartPack(botAI, bot));
}

Position ThorimGauntletTrailSpot(Player* bot, Player* leader)
{
    Position const spot = leader->GetPosition();
    if (!PlayerbotAI::IsHeal(bot))
        return spot;

    PathGenerator path(bot);
    path.CalculatePath(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false);
    if (!(path.GetPathType() & PATHFIND_NORMAL) || path.GetPath().size() < 2)
        return spot;

    path.ShortenPathUntilDist(G3D::Vector3(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()),
                              ULDUAR_THORIM_GAUNTLET_HEALER_STANDOFF);
    G3D::Vector3 const& end = path.GetPath().back();
    return Position(end.x, end.y, end.z);
}

namespace
{
void RefreshThorimColossusDoors(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    GameObject* doors = state.colossusDoorsGuid ? botAI->GetGameObject(state.colossusDoorsGuid) : nullptr;
    if (!doors)
    {
        doors = bot->FindNearestGameObject(THORIM_FIRST_COLOSSUS_DOORS_ENTRY, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE);
        state.colossusDoorsGuid = doors ? doors->GetGUID() : ObjectGuid::Empty;
    }
}

void LatchThorimLever(ThorimEncounterState& state, Player* bot)
{
    if (state.leverPulled)
        return;

    GameObject* lever = bot->FindNearestGameObject(THORIM_ARENA_LEVER_ENTRY, THORIM_LEVER_SEARCH_RANGE);

    bool const locked = lever && lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE);

    if ((!locked && PastThorimPortcullis(bot)) || (lever && !locked && lever->GetGoState() != GO_STATE_READY))
    {
        state.leverPulled = true;
        state.leadStepMs = getMSTime();
    }
}
}

bool ThorimLeverUsable(Player* bot, ObjectGuid& leverGuid)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leverPulled)
        return false;

    GameObject* lever = bot->FindNearestGameObject(THORIM_ARENA_LEVER_ENTRY, THORIM_LEVER_SEARCH_RANGE);

    bool const locked = lever && lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE);

    if (!locked && PastThorimPortcullis(bot))
        return false;

    if (!lever || locked)
        return false;

    if (lever->GetGoState() != GO_STATE_READY)
        return false;

    leverGuid = lever->GetGUID();
    return true;
}

bool ThorimLeverWaiting(PlayerbotAI* botAI, Player* bot, ObjectGuid& leverGuid)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leverPulled || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet ||
        !ThorimSplitActive(botAI) || PastThorimPortcullis(bot) || !ThorimIsLeverBot(botAI, bot) ||
        ThorimStartPackOn(bot))
        return false;

    GameObject* lever = bot->FindNearestGameObject(THORIM_ARENA_LEVER_ENTRY, THORIM_LEVER_SEARCH_RANGE);
    if (!lever || !lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        return false;

    leverGuid = lever->GetGUID();
    return true;
}

namespace
{
void AdvanceThorimGauntletLead(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!state.leverPulled || state.leadNext >= ULDUAR_THORIM_GAUNTLET_WAYPOINTS)
        return;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || ThorimPhase2Active(botAI))
        return;

    bool leftLane = false;
    ThorimPreferredGauntletLane(botAI, leftLane);

    uint32 const now = getMSTime();

    if (PastThorimPortcullis(bot))
    {
        while (state.leadNext < ULDUAR_THORIM_GAUNTLET_WAYPOINTS &&
               bot->GetPositionY() < GetThorimGauntletWaypoint(leftLane, state.leadNext).GetPositionY())
        {
            ++state.leadNext;
            state.leadStepMs = now;
        }

        if (state.leadNext >= ULDUAR_THORIM_GAUNTLET_WAYPOINTS)
            return;
    }

    uint8 index = 0;
    if (ThorimGauntletLaneIndexInLane(bot, leftLane, index) && index >= state.leadNext)
    {
        state.leadNext = index + 1;
        state.leadStepMs = now;
    }
}
}

bool ThorimGauntletLeadStep(PlayerbotAI* botAI, Player* bot, Position& out)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->leverPulled)
        return false;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || ThorimPhase2Active(botAI))
        return false;

    uint8 next = state->leadNext;
    if (next >= ULDUAR_THORIM_GAUNTLET_WAYPOINTS)
    {
        if (!ThorimLeadShortOfPullLine(botAI, bot))
            return false;

        next = ULDUAR_THORIM_GAUNTLET_WAYPOINTS - 1;
    }

    bool leftLane = false;
    ThorimPreferredGauntletLane(botAI, leftLane);

    if (ThorimGauntletLeaderFighting(botAI, bot) ||
        !ThorimGauntletSquadWithin(bot, *state, ULDUAR_THORIM_LEAD_COHESION_DISTANCE))
        return false;

    out = GetThorimGauntletWaypoint(leftLane, next);
    return true;
}

Unit* ThorimGauntletLeadColossus(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leadNext < ULDUAR_THORIM_GAUNTLET_WAYPOINTS ||
        bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || ThorimPhase2Active(botAI) ||
        ThorimGauntletLeaderFighting(botAI, bot) || ThorimLeadShortOfPullLine(botAI, bot))
        return nullptr;

    Unit* colossus = GetThorimRunicColossus(botAI);
    if (!colossus || !colossus->IsAlive())
        return nullptr;

    if (bot->GetDistance(colossus) > ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE)
        return colossus;

    if (colossus->IsInCombat() || ThorimCorridorTrashNear(botAI) ||
        !ThorimGauntletSquadWithin(bot, *state, ULDUAR_THORIM_LEAD_COLOSSUS_GATHER_DISTANCE))
        return nullptr;

    return colossus;
}

Unit* ThorimGauntletColossusPull(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimIsBotGauntletLeader(botAI, bot))
        return nullptr;

    Unit* colossus = ThorimGauntletLeadColossus(botAI, bot);
    return colossus && bot->GetDistance(colossus) <= ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE ? colossus : nullptr;
}

Unit* ThorimGauntletLeadRuneGiant(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leadNext < ULDUAR_THORIM_GAUNTLET_WAYPOINTS || !PastThorimPortcullis(bot) ||
        bot->GetExactDist(THORIM_RUNE_GIANT_SPAWN) > ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE ||
        ThorimPhase2Active(botAI))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(botAI);
    if (!giant || giant->IsInCombat())
        return nullptr;

    if (!ThorimColossusDoorsOpen(botAI, bot))
        return nullptr;

    return giant;
}

Unit* ThorimGauntletGiantHeld(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || ThorimPhase2Active(botAI) || !PastThorimPortcullis(bot) ||
        bot->GetExactDist(THORIM_RUNE_GIANT_SPAWN) > ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE ||
        !ThorimIsBotGauntletLeader(botAI, bot))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(botAI);
    return giant && giant->IsInCombat() && giant->GetVictim() == bot ? giant : nullptr;
}

bool ThorimGauntletGiantHold(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!ThorimGauntletGiantHeld(botAI, bot) ||
        bot->GetExactDist2d(&ULDUAR_THORIM_RUNE_GIANT_HOLD_SPOT) <= ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE)
        return false;

    out = ULDUAR_THORIM_RUNE_GIANT_HOLD_SPOT;
    return true;
}

namespace
{
Unit* ThorimGiantFoughtBy(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !bot->IsAlive() || ThorimPhase2Active(botAI) || PlayerbotAI::IsHeal(bot) ||
        GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet || !PastThorimPortcullis(bot) ||
        ThorimIsBotGauntletLeader(botAI, bot))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(botAI);
    if (!giant || !giant->IsAlive() || !giant->IsInCombat() || giant->GetVictim() == bot ||
        bot->GetExactDist2d(giant) > ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE)
        return nullptr;

    return giant;
}
}

bool ThorimGiantBehindBlind(PlayerbotAI* botAI, Player* bot)
{
    Unit* giant = ThorimGiantFoughtBy(botAI, bot);
    if (!giant || botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != giant)
        return false;

    float const distance = std::max(bot->GetExactDist(giant), bot->GetMeleeRange(giant) / 2.0f) -
                           bot->GetCombatReach() - giant->GetCombatReach();
    bool found = false;
    Position spot;
    for (float const side : {1.0f, -1.0f})
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        giant->GetNearPoint(bot, x, y, z, 0.0f, distance,
                            Position::NormalizeOrientation(giant->GetOrientation() +
                                                           side * 3.0f * static_cast<float>(M_PI) / 5.0f));
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;

        if (!found || bot->GetExactDist(x, y, z) < bot->GetExactDist(spot))
        {
            spot = Position(x, y, z);
            found = true;
        }
    }

    return found && !ThorimSightFrom(bot, giant, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ());
}

bool ThorimGiantSightStep(PlayerbotAI* botAI, Player* bot, Position& out)
{
    Unit* giant = ThorimGiantFoughtBy(botAI, bot);
    if (!giant || bot->isMoving() || (bot->GetVictim() && bot->GetVictim() != giant))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return false;

    auto const pick = state->dpsTargets.find(bot->GetGUID());
    if (pick == state->dpsTargets.end() || pick->second != giant->GetGUID() || bot->IsWithinLOSInMap(giant))
        return false;

    float const reach = bot->GetMeleeRange(giant) - ULDUAR_THORIM_RUNE_GIANT_SIGHT_MELEE_MARGIN;
    float const radius = PlayerbotAI::IsMelee(bot)
                             ? reach
                             : std::clamp(bot->GetExactDist2d(giant), reach, ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE);
    float const own = giant->GetAngle(bot);
    float const lift = std::max(bot->GetPositionZ(), giant->GetPositionZ()) + ULDUAR_THORIM_RUNE_GIANT_SIGHT_LIFT;
    for (int turn = 0; turn <= ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURNS; ++turn)
    {
        for (int const side : {1, -1})
        {
            if (turn == 0 && side < 0)
                continue;

            float const bearing = own + static_cast<float>(side * turn) * ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURN;
            float x = giant->GetPositionX() + radius * std::cos(bearing);
            float y = giant->GetPositionY() + radius * std::sin(bearing);
            float z = bot->GetMapWaterOrGroundLevel(x, y, lift);
            if (z <= INVALID_HEIGHT ||
                !bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                                bot->GetPositionZ(), x, y, z) ||
                !ThorimSightFrom(bot, giant, x, y, z))
                continue;

            out = Position(x, y, z);
            return true;
        }
    }

    return false;
}

bool ThorimGiantWalkBooked(LastMovement const& booking)
{
    return booking.priority == MovementPriority::MOVEMENT_COMBAT &&
           std::hypot(booking.lastMoveShort.GetPositionX() - THORIM_RUNE_GIANT_SPAWN.GetPositionX(),
                      booking.lastMoveShort.GetPositionY() - THORIM_RUNE_GIANT_SPAWN.GetPositionY()) <=
               ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE;
}

bool IsThorimGauntletFollowDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->GetDistance(ULDUAR_THORIM_NEAR_ARENA_CENTER) > ULDUAR_THORIM_ENCOUNTER_PROXIMITY)
        return false;

    if (GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    Player* leader = ThorimGauntletLeader(botAI);
    if (!leader || leader == bot)
        return false;

    if (leader->GetDistance(ULDUAR_THORIM_NEAR_ENTRANCE_POSITION) < ULDUAR_THORIM_GATE_RADIUS)
        return bot->GetDistance2d(leader) > ULDUAR_THORIM_GATE_FOLLOW_DISTANCE &&
               !ThorimFightingStartPack(botAI, bot);

    uint8 leaderIndex = 0;
    bool leftLane = false;
    if (ThorimGauntletLaneIndex(leader, leaderIndex, leftLane))
    {
        bool preferredLane = false;
        if (ThorimPreferredGauntletLane(botAI, preferredLane))
            leftLane = preferredLane;

        uint8 botIndex = 0;
        if (!ThorimGauntletLaneIndexInLane(bot, leftLane, botIndex))
            return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;

        return botIndex < leaderIndex && !ThorimGauntletFighting(botAI, bot);
    }

    return ThorimTrailsGauntletLeader(botAI, bot, leader);
}

bool IsThorimLeverDue(PlayerbotAI* botAI, Player* bot)
{
    if (!NearThorimEncounter(bot) || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    if (!ThorimIsLeverBot(botAI, bot))
        return false;

    ObjectGuid lever;
    if (ThorimLeverUsable(bot, lever))
        return true;

    if (!ThorimLeverWaiting(botAI, bot, lever))
        return false;

    GameObject* go = botAI->GetGameObject(lever);
    return go && !go->IsAtInteractDistance(bot);
}

bool IsThorimGauntletLeadDue(PlayerbotAI* botAI, Player* bot)
{
    if (!NearThorimEncounter(bot) || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    if (!ThorimIsBotGauntletLeader(botAI, bot))
        return false;

    Position next;
    return ThorimGauntletLeadStep(botAI, bot, next) || ThorimGauntletLeadColossus(botAI, bot) ||
           ThorimGauntletLeadRuneGiant(botAI, bot) || ThorimGauntletGiantHold(botAI, bot, next);
}

void UpdateThorimGauntletLead(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (ThorimIsLeverBot(botAI, bot))
        LatchThorimLever(state, bot);

    if (!ThorimIsBotGauntletLeader(botAI, bot))
        return;

    if (GetThorimSquad(botAI, bot) == ThorimSquad::Gauntlet)
        AdvanceThorimGauntletLead(state, botAI, bot);

    if (!ThorimPhase2Active(botAI) && PastThorimPortcullis(bot) &&
        bot->GetExactDist(THORIM_RUNE_GIANT_SPAWN) <= ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE)
    {
        RefreshThorimRuneGiant(state, bot);
        RefreshThorimColossusDoors(state, botAI, bot);
    }
}
}
