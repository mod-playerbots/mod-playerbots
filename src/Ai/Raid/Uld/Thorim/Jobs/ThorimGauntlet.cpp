/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimGauntlet.h"
#include "Creature.h"
#include "GameObject.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "PathGenerator.h"
#include "PlayerbotAI.h"
#include "ThorimColossus.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include "ThorimTargets.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <list>
#include <vector>

namespace UldThorim
{
namespace
{
struct LaneWaypoint
{
    Position at;
    float radius;
};

using Lane = std::array<LaneWaypoint, ULDUAR_THORIM_GAUNTLET_WAYPOINTS>;

Lane const LEFT_LANE = {{
    {{2235.4f, -265.08844f, 412.17548f}, 6.0f},
    {{2235.4f, -275.81122f, 412.17548f}, 6.0f},
    {{2235.4f, -294.62448f, 412.1348f}, 5.0f},
    {{2235.4f, -310.15308f, 412.1348f}, 10.0f},
    {{2235.4f, -318.66003f, 412.1348f}, 10.0f},
    {{2235.4f, -329.0533f, 412.1348f}, 10.0f},
    {{2235.4f, -338.0f, 412.1348f}, 10.0f},
    {{2237.20f, -360.50f, 412.1348f}, 2.0f},
}};

Lane const RIGHT_LANE = {{
    {{2221.6f, -264.77167f, 412.17548f}, 6.0f},
    {{2221.6f, -275.85248f, 412.17548f}, 6.0f},
    {{2221.6f, -295.01193f, 412.13434f}, 5.0f},
    {{2221.6f, -307.44992f, 412.1348f}, 10.0f},
    {{2221.6f, -318.20795f, 412.1348f}, 10.0f},
    {{2221.6f, -328.0144f, 412.1348f}, 10.0f},
    {{2221.6f, -338.0f, 412.1348f}, 10.0f},
    {{2219.50f, -360.57f, 412.1348f}, 2.0f},
}};

constexpr uint32 THORIM_ARENA_LEVER_ENTRY = 194264;
constexpr float THORIM_LEVER_SEARCH_RANGE = 150.0f;
constexpr uint32 THORIM_FIRST_COLOSSUS_DOORS_ENTRY = 194557;

constexpr uint8 THORIM_FIRST_PACK_SPOT = 2;
constexpr uint8 THORIM_SECOND_PACK_SPOT = 6;
constexpr float THORIM_PACK_SPLIT_Y = -320.0f;

Position const COLOSSUS_DOOR_SPOT(2227.7f, -408.0f, 412.1348f);
Position const GIANT_HOLD_SPOT(2187.79f, -432.78f, 426.39f);
Position const GIANT_RANGED_SPOT(2168.0f, -438.0f, 438.1f);
Position const THORIM_RUNE_GIANT_SPAWN(2134.57f, -440.318f, 438.331f);
constexpr float THORIM_RAMP_ADD_SEARCH_RANGE = 100.0f;

struct LanePlace
{
    bool left;
    uint8 index;
};

enum class Follow : uint8
{
    None,
    Gate,
    Climb,
    Lane,
    Trail
};

struct FollowPlan
{
    Follow kind = Follow::None;
    Player* leader = nullptr;
    Position spot;
    bool rush = false;
};

struct EngagedPack
{
    bool engaged = false;
    bool carried = true;
    uint8 spot = THORIM_SECOND_PACK_SPOT;
};

Lane const& LaneOf(bool left) { return left ? LEFT_LANE : RIGHT_LANE; }

bool OnFloor(Player const* bot) { return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD; }

bool NearGiantSpawn(Player const* bot)
{
    return bot->GetExactDist(THORIM_RUNE_GIANT_SPAWN) <= ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE;
}

std::optional<uint8> LaneIndex(WorldObject const* who, bool left)
{
    Lane const& lane = LaneOf(left);
    bool standing = false;
    uint8 nearest = 0;
    float least = std::numeric_limits<float>::max();
    for (uint8 i = 0; i < lane.size(); ++i)
    {
        float const away = who->GetDistance(lane[i].at);
        standing = standing || away < lane[i].radius;
        if (away < least)
        {
            least = away;
            nearest = i;
        }
    }

    return standing ? std::optional<uint8>(nearest) : std::nullopt;
}

std::optional<LanePlace> PlaceInLane(WorldObject const* who)
{
    for (bool const left : {true, false})
        if (std::optional<uint8> const index = LaneIndex(who, left))
            return LanePlace{left, *index};

    return std::nullopt;
}

bool SquadWithin(Player* bot, ThorimEncounterState const& state, float distance)
{
    if (getMSTimeDiff(state.leadStepMs, getMSTime()) >= ULDUAR_THORIM_LEAD_STALL_MS)
        return true;

    for (Player* member : LivingMembers(bot))
        if (member != bot && member->IsInWorld() && IsBotPlayer(member) && !PlayerbotAI::IsHeal(member) &&
            SquadOf(state, member) == ThorimSquad::Gauntlet && bot->GetDistance2d(member) > distance)
            return false;

    return true;
}

bool ColossusDoorsOpen(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    GameObject* doors = state ? AiOf(bot)->GetGameObject(state->colossusDoorsGuid) : nullptr;
    return doors && doors->GetGoState() == GO_STATE_ACTIVE;
}

bool GauntletFighting(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && target->IsInCombat() && target->IsHostileTo(bot) &&
           IsThorimGauntletMob(target) && bot->GetDistance(target) <= ULDUAR_THORIM_DPS_TARGET_RANGE;
}

bool LeaderFighting(Player* bot)
{
    return GauntletFighting(bot) || std::ranges::any_of(bot->getAttackers(), [](Unit* attacker) {
               return attacker && attacker->IsAlive() && IsThorimGauntletMob(attacker);
           });
}

bool CorridorTrashNear(Player* bot)
{
    return std::ranges::any_of(ThorimMobsInReach(bot), [](Unit* mob) {
        return mob->GetEntry() == NPC_IRON_RING_GUARD || mob->GetEntry() == NPC_DARK_RUNE_ACOLYTE_G;
    });
}

EngagedPack FindEngagedPack(Player* bot)
{
    EngagedPack pack;
    for (Unit* mob : ThorimMobsInReach(bot))
    {
        if (!mob->IsInCombat() || !IsThorimCorridorMob(mob))
            continue;

        pack.engaged = true;
        if (mob->ToCreature()->GetHomePosition().GetPositionY() > THORIM_PACK_SPLIT_Y)
            pack.spot = THORIM_FIRST_PACK_SPOT;

        if (mob->GetEntry() == NPC_IRON_RING_GUARD && mob->GetVictim() != bot)
            pack.carried = false;
    }

    return pack;
}

bool ShortOfPullLine(Player* bot)
{
    LaneWaypoint const& pullLine = LaneOf(ThorimSafeLane(bot).value_or(false)).back();
    return ThorimRunicSmashImminent(bot) && bot->GetPositionY() > pullLine.at.GetPositionY() + pullLine.radius;
}

Player* ElectLeader(ThorimEncounterState const& state, Player* bot, bool withPlayers)
{
    Player* tank = nullptr;
    Player* fallback = nullptr;
    for (Player* member : LivingMembers(bot))
    {
        if (!member->IsInWorld())
            continue;

        if (!IsBotPlayer(member))
        {
            if (withPlayers && HumanInGauntlet(member))
                return member;

            continue;
        }

        if (SquadOf(state, member) != ThorimSquad::Gauntlet)
            continue;

        if (PlayerbotAI::IsTank(member))
            tank = tank ? tank : member;
        else if (!fallback && !PlayerbotAI::IsHeal(member))
            fallback = member;
    }

    return tank ? tank : fallback;
}

Player* LeaderAmong(Player* bot, bool withPlayers)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->squadsAssigned || ThorimPhase2Active(bot))
        return nullptr;

    ThorimLeaderLook& last = WriteThorimState(bot).leaders[withPlayers];
    if (last.tick != WorldTick() || (last.leader && (!last.leader->IsInWorld() || !MemberCounts(last.leader, bot))))
        last = {WorldTick(), ElectLeader(*state, bot, withPlayers)};

    return last.leader;
}

Player* GauntletLeader(Player* bot) { return LeaderAmong(bot, true); }

bool IsBotLeader(Player* bot) { return IsBotPlayer(bot) && GauntletLeader(bot) == bot; }

bool OpeningPack(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && !target->IsInCombat() && IsThorimCorridorMob(target) &&
           ThorimMayOpenPack(bot, target);
}

bool TrailsLeader(Player* bot, Player* leader)
{
    bool const healer = PlayerbotAI::IsHeal(bot);
    bool const corridor = PastThorimPortcullis(leader) && leader->GetPositionY() > ULDUAR_THORIM_RAMP_BOX_MAX_Y;
    float const follow = corridor ? ULDUAR_THORIM_CORRIDOR_FOLLOW_DISTANCE : ULDUAR_THORIM_LEAD_FOLLOW_DISTANCE;
    if (bot->GetDistance2d(leader) <= (healer ? ULDUAR_THORIM_GAUNTLET_TETHER_DISTANCE : follow))
        return false;

    return healer || (!GauntletFighting(bot) && !ThorimFightingStartPack(bot));
}

Position PathShortOf(Player* bot, Position const& spot, float standoff)
{
    PathGenerator path(bot);
    path.CalculatePath(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false);
    if (!(path.GetPathType() & PATHFIND_NORMAL) || path.GetPath().size() < 2)
        return spot;

    path.ShortenPathUntilDist(G3D::Vector3(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()), standoff);
    G3D::Vector3 const& end = path.GetPath().back();
    return Position(end.x, end.y, end.z);
}

GameObject* NearestLever(Player* bot)
{
    ThorimEncounterState& state = WriteThorimState(bot);
    GameObject* lever = AiOf(bot)->GetGameObject(state.leverGuid);
    if (!lever)
    {
        lever = bot->FindNearestGameObject(THORIM_ARENA_LEVER_ENTRY, THORIM_LEVER_SEARCH_RANGE);
        state.leverGuid = lever ? lever->GetGUID() : ObjectGuid::Empty;
    }

    return lever && bot->IsWithinDistInMap(lever, THORIM_LEVER_SEARCH_RANGE) ? lever : nullptr;
}

GameObject* UsableLever(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    GameObject* lever = state && !state->leverPulled ? NearestLever(bot) : nullptr;
    return lever && !lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE) && !PastThorimPortcullis(bot) &&
                   lever->GetGoState() == GO_STATE_READY
               ? lever
               : nullptr;
}

GameObject* LockedLever(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leverPulled || GetThorimSquad(bot) != ThorimSquad::Gauntlet || !ThorimSplitActive(bot) ||
        PastThorimPortcullis(bot) || !ThorimIsLeverBot(bot) || ThorimStartPackOn(bot))
        return nullptr;

    GameObject* lever = NearestLever(bot);
    return lever && lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE) ? lever : nullptr;
}

void LatchLever(ThorimEncounterState& state, Player* bot)
{
    if (state.leverPulled)
        return;

    GameObject* lever = NearestLever(bot);
    if (lever && lever->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        return;

    if (PastThorimPortcullis(bot) || (lever && lever->GetGoState() != GO_STATE_READY))
    {
        state.leverPulled = true;
        state.leadStepMs = getMSTime();
    }
}

void AdvanceLead(ThorimEncounterState& state, Player* bot)
{
    if (!state.leverPulled || !OnFloor(bot) || ThorimPhase2Active(bot))
        return;

    bool const left = ThorimSafeLane(bot).value_or(false);
    Lane const& lane = LaneOf(left);
    uint8 next = state.leadNext;
    if (PastThorimPortcullis(bot))
        while (next < lane.size() && bot->GetPositionY() < lane[next].at.GetPositionY())
            ++next;

    std::optional<uint8> const index = next < lane.size() ? LaneIndex(bot, left) : std::nullopt;
    if (index && *index >= next)
        next = *index + 1;

    if (next == state.leadNext)
        return;

    state.leadNext = next;
    state.leadStepMs = getMSTime();
}

Spot LeadStep(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->leverPulled || !IsBotLeader(bot) || !OnFloor(bot) || ThorimPhase2Active(bot))
        return std::nullopt;

    uint8 next = state->leadNext;
    if (next >= ULDUAR_THORIM_GAUNTLET_WAYPOINTS)
    {
        if (!ShortOfPullLine(bot))
            return std::nullopt;

        next = ULDUAR_THORIM_GAUNTLET_WAYPOINTS - 1;
    }

    EngagedPack const pack = FindEngagedPack(bot);
    bool const held = pack.engaged ? !PlayerbotAI::IsTank(bot) || !pack.carried || next > pack.spot ||
                                         ThorimRunicSmashDodgeIndex(bot).has_value()
                                   : LeaderFighting(bot) ||
                                         !SquadWithin(bot, *state, ULDUAR_THORIM_LEAD_COHESION_DISTANCE);
    if (held)
        return std::nullopt;

    return ThorimSmashWaypoint(bot, next);
}

Unit* LeadColossus(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leadNext < ULDUAR_THORIM_GAUNTLET_WAYPOINTS || !OnFloor(bot) || !IsBotLeader(bot) ||
        LeaderFighting(bot) || ShortOfPullLine(bot))
        return nullptr;

    Unit* colossus = GetThorimRunicColossus(bot);
    if (!colossus || bot->GetDistance(colossus) > ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE)
        return colossus;

    return colossus->IsInCombat() || CorridorTrashNear(bot) ? nullptr : colossus;
}

Spot ColossusHold(Player* bot)
{
    return ThorimGauntletColossusHeld(bot) &&
                   bot->GetExactDist2d(COLOSSUS_DOOR_SPOT) > ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE &&
                   !FindEngagedPack(bot).engaged
               ? Spot(COLOSSUS_DOOR_SPOT)
               : std::nullopt;
}

Unit* LeadRuneGiant(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->leadNext < ULDUAR_THORIM_GAUNTLET_WAYPOINTS || !PastThorimPortcullis(bot) ||
        !NearGiantSpawn(bot) || !IsBotLeader(bot))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(bot);
    return giant && !giant->IsInCombat() && ColossusDoorsOpen(bot) ? giant : nullptr;
}

bool GiantClimbing(Player const* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->giantClimb;
}

Spot GiantHold(Player* bot)
{
    Position const& spot = GiantClimbing(bot) ? ULDUAR_THORIM_RUNE_GIANT_DOOR_SPOT : GIANT_HOLD_SPOT;
    return ThorimGauntletGiantHeld(bot) && bot->GetExactDist2d(spot) > ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE
               ? Spot(spot)
               : std::nullopt;
}

Player* GiantTank(Unit const* giant)
{
    Player* holder = giant ? HeldBy(giant) : nullptr;
    return holder && PlayerbotAI::IsTank(holder) ? holder : nullptr;
}

ObjectGuid DpsPickOf(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    ObjectGuid const* pick = state ? Known(state->dpsTargets, bot->GetGUID()) : nullptr;
    return pick ? *pick : ObjectGuid::Empty;
}

Unit* ClimbTrailed(Player* bot)
{
    if (!GiantClimbing(bot) || !bot->IsAlive() || !PlayerbotAI::IsRangedDps(bot) || ThorimPhase2Active(bot) ||
        GetThorimSquad(bot) != ThorimSquad::Gauntlet || !PastThorimPortcullis(bot))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(bot);
    if (!giant || !giant->IsInCombat() || giant->GetVictim() == bot)
        return nullptr;

    ObjectGuid const pick = DpsPickOf(bot);
    return pick.IsEmpty() || pick == giant->GetGUID() ? giant : nullptr;
}

Spot ClimbTrailStep(Player* bot, Unit* giant)
{
    float const away = bot->GetExactDist2d(giant);
    if (away <= ULDUAR_THORIM_RUNE_GIANT_TRAIL_RANGE && bot->IsWithinLOSInMap(giant))
        return std::nullopt;

    Position const& door = ULDUAR_THORIM_RUNE_GIANT_DOOR_SPOT;
    if (giant->GetExactDist2d(door) + ULDUAR_THORIM_RUNE_GIANT_TRAIL_CLEARANCE <=
        GIANT_RANGED_SPOT.GetExactDist2d(door))
        return bot->GetExactDist2d(GIANT_RANGED_SPOT) > ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE
                   ? Spot(GIANT_RANGED_SPOT)
                   : std::nullopt;

    if (away <= ULDUAR_THORIM_RUNE_GIANT_TRAIL_CLEARANCE + ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE)
        return std::nullopt;

    return PathShortOf(bot, giant->GetPosition(), ULDUAR_THORIM_RUNE_GIANT_TRAIL_CLEARANCE);
}

Unit* GiantFoughtBy(Player* bot)
{
    if (!bot->IsAlive() || ThorimPhase2Active(bot) || PlayerbotAI::IsHeal(bot) ||
        GetThorimSquad(bot) != ThorimSquad::Gauntlet || !PastThorimPortcullis(bot) || IsBotLeader(bot))
        return nullptr;

    Unit* giant = GetThorimAncientRuneGiant(bot);
    return giant && giant->IsInCombat() && giant->GetVictim() != bot &&
                   bot->GetExactDist2d(giant) <= ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE
               ? giant
               : nullptr;
}

bool RampAddsUp(Player* bot)
{
    std::list<Creature*> adds;
    bot->GetCreatureListWithEntryInGrid(adds, std::vector<uint32>{NPC_IRON_HONOR_GUARD, NPC_DARK_RUNE_ACOLYTE_G},
                                        THORIM_RAMP_ADD_SEARCH_RANGE);
    return std::ranges::any_of(adds,
                               [](Creature const* add) { return add->IsAlive() && !IsThorimCorridorMob(add); });
}

void LatchGiantClimb(ThorimEncounterState& state, Player* bot)
{
    Unit* giant = GetThorimAncientRuneGiant(bot);
    if (!giant || !giant->IsInCombat())
        state.giantClimb = false;
    else if (!state.giantClimb && (giant->GetVictim() == bot || GiantTank(giant)) &&
             ScanDue(state.giantClimbScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        state.giantClimb = !RampAddsUp(bot);
}

FollowPlan PlanFollow(Player* bot)
{
    if (bot->GetDistance(ULDUAR_THORIM_NEAR_ARENA_CENTER) > ULDUAR_THORIM_ENCOUNTER_PROXIMITY ||
        GetThorimSquad(bot) != ThorimSquad::Gauntlet)
        return {};

    Player* climber = GiantClimbing(bot) ? GiantTank(GetThorimAncientRuneGiant(bot)) : nullptr;
    Player* leader = climber ? climber : GauntletLeader(bot);
    if (!leader || leader == bot)
        return {};

    if (leader->GetDistance(ULDUAR_THORIM_NEAR_ENTRANCE_POSITION) < ULDUAR_THORIM_GATE_RADIUS)
    {
        bool const due =
            bot->GetDistance2d(leader) > ULDUAR_THORIM_GATE_FOLLOW_DISTANCE && !ThorimFightingStartPack(bot);
        return {due ? Follow::Gate : Follow::None, leader, leader->GetPosition()};
    }

    if (Unit* giant = ClimbTrailed(bot))
    {
        Spot const trail = ClimbTrailStep(bot, giant);
        return trail ? FollowPlan{Follow::Climb, leader, *trail} : FollowPlan();
    }

    if (OpeningPack(bot))
        return {};

    if (std::optional<LanePlace> const ahead = PlaceInLane(leader))
    {
        bool const left = ThorimSafeLane(bot).value_or(ahead->left);
        std::optional<uint8> const index = LaneIndex(bot, left);
        bool const due = index ? *index < ahead->index && !GauntletFighting(bot)
                               : OnFloor(bot) && !ThorimRunicSmashReachHeld(bot);
        return {due ? Follow::Lane : Follow::None, leader, LaneOf(left)[ahead->index].at, ahead->index == 1};
    }

    return {TrailsLeader(bot, leader) ? Follow::Trail : Follow::None, leader, leader->GetPosition()};
}

bool BackGiantTo(RaidWalkAction& self, Player* bot, Unit* giant, Position const& spot)
{
    bool& backing = Mine(bot).backing;
    bool const back = AbsAngleDelta(bot->GetAbsoluteAngle(spot), bot->GetAbsoluteAngle(giant)) >
                      (backing ? ULDUAR_THORIM_BACK_AWAY_KEEP : ULDUAR_THORIM_BACK_AWAY_FROM);
    if (back != backing && self.Booked().lastMoveShort.GetExactDist2d(spot) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE)
        self.Booked().clear();

    backing = back;
    ThorimReleaseStalledWalk(bot);
    return GoTo(self, spot, MovementPriority::MOVEMENT_COMBAT, true, back);
}

bool WalkInto(RaidWalkAction& self, Unit* giant)
{
    return self.MoveTo(giant->GetMapId(), giant->GetPositionX(), giant->GetPositionY(), giant->GetPositionZ(), false,
                       false, false, false, MovementPriority::MOVEMENT_COMBAT);
}
}

Position const& GetThorimGauntletWaypoint(bool leftLane, uint8 index) { return LaneOf(leftLane)[index].at; }

std::optional<uint8> ThorimResolveGauntletIndex(Player* bot)
{
    Player* leader = GauntletLeader(bot);
    std::optional<LanePlace> place = leader ? PlaceInLane(leader) : std::nullopt;
    if (!place)
        place = PlaceInLane(bot);

    return place ? std::optional<uint8>(place->index) : std::nullopt;
}

bool ThorimIsLeverBot(Player* bot) { return IsBotPlayer(bot) && LeaderAmong(bot, false) == bot; }

bool IsThorimCorridorMob(Unit const* unit)
{
    Creature const* mob = unit->GetEntry() == NPC_IRON_RING_GUARD || unit->GetEntry() == NPC_DARK_RUNE_ACOLYTE_G
                              ? unit->ToCreature()
                              : nullptr;
    return mob && mob->GetHomePosition().GetPositionY() > ULDUAR_THORIM_RAMP_BOX_MAX_Y;
}

bool ThorimMayOpenPack(Player* bot, Unit const* mob)
{
    Player* leader = GauntletLeader(bot);
    if (!leader || leader == bot)
        return true;

    if (!PlayerbotAI::IsRangedDps(bot) || leader->GetExactDist2d(mob) > bot->GetExactDist2d(mob))
        return false;

    return std::ranges::none_of(leader->getAttackers(), [](Unit const* attacker)
                                { return attacker && attacker->IsAlive() && IsThorimCorridorMob(attacker); });
}

Unit* ThorimGauntletColossusPull(Player* bot)
{
    Unit* colossus = LeadColossus(bot);
    return colossus && bot->GetDistance(colossus) <= ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE ? colossus : nullptr;
}

Unit* ThorimGauntletColossusHeld(Player* bot)
{
    Unit* colossus = PartOf(bot).tank ? GetThorimRunicColossus(bot) : nullptr;
    return colossus && colossus->IsInCombat() && colossus->GetVictim() == bot && !ThorimPhase2Active(bot) &&
                   PastThorimPortcullis(bot) && OnFloor(bot) && ThorimIsLeverBot(bot)
               ? colossus
               : nullptr;
}

Unit* ThorimGauntletGiantHeld(Player* bot)
{
    Unit* giant = GetThorimAncientRuneGiant(bot);
    return giant && giant->IsInCombat() && giant->GetVictim() == bot && !ThorimPhase2Active(bot) &&
                   PastThorimPortcullis(bot) && NearGiantSpawn(bot) && ThorimIsLeverBot(bot)
               ? giant
               : nullptr;
}

bool ThorimGiantBehindBlind(Player* bot)
{
    Unit* giant = GiantFoughtBy(bot);
    if (!giant || CurrentTargetOf(bot) != giant)
        return false;

    float const distance = GetSetBehindRadius(bot, giant) - giant->GetCombatReach();
    Spot nearest;
    for (float const side : {1.0f, -1.0f})
    {
        Position spot;
        giant->GetNearPoint(bot, spot.m_positionX, spot.m_positionY, spot.m_positionZ, 0.0f, distance,
                            Position::NormalizeOrientation(giant->GetOrientation() +
                                                           side * 3.0f * static_cast<float>(M_PI) / 5.0f));
        if (bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                           bot->GetPositionZ(), spot.m_positionX, spot.m_positionY,
                                                           spot.m_positionZ) &&
            (!nearest || bot->GetExactDist(spot) < bot->GetExactDist(*nearest)))
            nearest = spot;
    }

    return nearest && !ThorimSightFrom(bot, giant, nearest->m_positionX, nearest->m_positionY, nearest->m_positionZ);
}

Spot ThorimGiantSightStep(Player* bot)
{
    Unit* giant = GiantFoughtBy(bot);
    if (!giant || bot->isMoving() || (bot->GetVictim() && bot->GetVictim() != giant) ||
        DpsPickOf(bot) != giant->GetGUID() || bot->IsWithinLOSInMap(giant) ||
        (ClimbTrailed(bot) && ClimbTrailStep(bot, giant)))
        return std::nullopt;

    float const reach = bot->GetMeleeRange(giant) - ULDUAR_THORIM_RUNE_GIANT_SIGHT_MELEE_MARGIN;
    float const radius = PlayerbotAI::IsMelee(bot)
                             ? reach
                             : std::clamp(bot->GetExactDist2d(giant), reach, ULDUAR_THORIM_RUNE_GIANT_SIGHT_RANGE);
    float const lift = std::max(bot->GetPositionZ(), giant->GetPositionZ()) + ULDUAR_THORIM_RUNE_GIANT_SIGHT_LIFT;
    for (int turn = 0; turn <= ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURNS; ++turn)
        for (int const side : {1, -1})
        {
            if (turn == 0 && side < 0)
                continue;

            float const turned = static_cast<float>(side * turn) * ULDUAR_THORIM_RUNE_GIANT_SIGHT_TURN;
            Position spot = SpotAt(*giant, giant->GetAngle(bot) + turned, radius);
            spot.m_positionZ = bot->GetMapWaterOrGroundLevel(spot.m_positionX, spot.m_positionY, lift);
            if (spot.m_positionZ > INVALID_HEIGHT &&
                bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                               bot->GetPositionZ(), spot.m_positionX, spot.m_positionY,
                                                               spot.m_positionZ) &&
                ThorimSightFrom(bot, giant, spot.m_positionX, spot.m_positionY, spot.m_positionZ))
                return spot;
        }

    return std::nullopt;
}

bool ThorimLeverWait(Player* bot) { return LockedLever(bot) != nullptr; }

bool IsThorimGauntletFollowDue(Player* bot) { return PlanFollow(bot).kind != Follow::None; }

bool IsThorimLeverDue(Player* bot)
{
    if (!NearThorimEncounter(bot) || GetThorimSquad(bot) != ThorimSquad::Gauntlet || !ThorimIsLeverBot(bot))
        return false;

    if (UsableLever(bot))
        return true;

    GameObject* lever = LockedLever(bot);
    return lever && !lever->IsAtInteractDistance(bot);
}

bool IsThorimGauntletLeadDue(Player* bot)
{
    return NearThorimEncounter(bot) && GetThorimSquad(bot) == ThorimSquad::Gauntlet && ThorimIsLeverBot(bot) &&
           (LeadStep(bot) || LeadColossus(bot) || ColossusHold(bot) || LeadRuneGiant(bot) || GiantHold(bot));
}

void UpdateThorimGauntletLead(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimIsLeverBot(bot))
        return;

    LatchLever(state, bot);
    if (GetThorimSquad(bot) == ThorimSquad::Gauntlet && IsBotLeader(bot))
        AdvanceLead(state, bot);

    if (ThorimPhase2Active(bot) || !PastThorimPortcullis(bot) || !NearGiantSpawn(bot))
        return;

    RefreshThorimRuneGiant(state, bot);
    if (!AiOf(bot)->GetGameObject(state.colossusDoorsGuid))
    {
        GameObject* doors =
            bot->FindNearestGameObject(THORIM_FIRST_COLOSSUS_DOORS_ENTRY, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE);
        state.colossusDoorsGuid = doors ? doors->GetGUID() : ObjectGuid::Empty;
    }

    LatchGiantClimb(state, bot);
}

bool FollowThroughGauntlet(RaidWalkAction& self, Player* bot)
{
    FollowPlan const plan = PlanFollow(bot);
    switch (plan.kind)
    {
        case Follow::Gate:
            if (!GoTo(self, plan.spot, MovementPriority::MOVEMENT_NORMAL))
                return false;

            if (plan.leader == AiOf(bot)->GetMaster() && !AiOf(bot)->HasStrategy("follow", BOT_STATE_NON_COMBAT))
                AiOf(bot)->ChangeStrategy("+follow", BOT_STATE_NON_COMBAT);

            return true;
        case Follow::Climb:
            ThorimReleaseStalledWalk(bot);
            return GoTo(self, plan.spot);
        case Follow::Lane:
            return plan.rush ? GoTo(self, plan.spot, MovementPriority::MOVEMENT_COMBAT, false)
                             : GoTo(self, plan.spot, MovementPriority::MOVEMENT_NORMAL);
        case Follow::Trail:
            return GoTo(self,
                        PlayerbotAI::IsHeal(bot)
                            ? PathShortOf(bot, plan.spot, ULDUAR_THORIM_GAUNTLET_HEALER_STANDOFF)
                            : plan.spot,
                        MovementPriority::MOVEMENT_NORMAL);
        default:
            return false;
    }
}

bool PullLever(RaidWalkAction& self, Player* bot)
{
    if (!IsThorimLeverDue(bot))
        return false;

    GameObject* usable = UsableLever(bot);
    GameObject* lever = usable ? usable : LockedLever(bot);
    if (!lever)
        return false;

    if (!lever->IsAtInteractDistance(bot))
        return self.MoveTo(lever, 0.0f);

    if (!usable || bot->IsNonMeleeSpellCast(false, false, true) || bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
        return false;

    if (bot->isMoving())
    {
        bot->StopMoving();
        return true;
    }

    return bot->CastSpell(lever, SPELL_THORIM_LEVER_OPENING, false) == SPELL_CAST_OK;
}

bool LeadThroughGauntlet(RaidWalkAction& self, Player* bot)
{
    if (!NearThorimEncounter(bot) || GetThorimSquad(bot) != ThorimSquad::Gauntlet || !ThorimIsLeverBot(bot))
        return false;

    if (Spot const next = LeadStep(bot))
        return GoTo(self, *next);

    if (Unit* colossus = LeadColossus(bot))
        return bot->GetDistance(colossus) > ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE
                   ? self.MoveTo(colossus,
                                 ULDUAR_THORIM_LEAD_COLOSSUS_DISTANCE - ULDUAR_THORIM_LEAD_COLOSSUS_STOP_MARGIN,
                                 MovementPriority::MOVEMENT_COMBAT)
                   : WalkInto(self, colossus);

    if (Spot const hold = ColossusHold(bot))
        return BackGiantTo(self, bot, ThorimGauntletColossusHeld(bot), *hold);

    if (Unit* giant = LeadRuneGiant(bot))
        return WalkInto(self, giant);

    Spot const hold = GiantHold(bot);
    if (!hold)
        return false;

    if (GiantClimbing(bot))
        return BackGiantTo(self, bot, ThorimGauntletGiantHeld(bot), *hold);

    LastMovement& booking = self.Booked();
    if (booking.priority == MovementPriority::MOVEMENT_COMBAT &&
        THORIM_RUNE_GIANT_SPAWN.GetExactDist2d(booking.lastMoveShort) <= ULDUAR_THORIM_RUNE_GIANT_HOLD_TOLERANCE)
        booking.priority = MovementPriority::MOVEMENT_NORMAL;

    return GoTo(self, *hold);
}

bool StepIntoGiantSight(RaidWalkAction& self, Player* bot)
{
    Spot const step = ThorimGiantSightStep(bot);
    return step && GoTo(self, *step);
}
}
