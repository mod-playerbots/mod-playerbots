/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimBalcony.h"
#include "GameObject.h"
#include "PlayerbotAI.h"
#include "SpellAuras.h"
#include "ThorimOpening.h"
#include "ThorimSquads.h"
#include "ThorimState.h"
#include <algorithm>
#include <array>

namespace UldThorim
{
namespace
{
constexpr uint32 THORIM_SECOND_COLOSSUS_DOORS_ENTRY = 194558;

Position const ULDUAR_THORIM_BALCONY_5(2137.5f, -318.0f, 438.222f);
Position const ULDUAR_THORIM_JUMP_START_POINT(2137.137f, -291.19025f, 438.24753f);

struct BalconyWaypoint
{
    Position at;
    float tolerance = ULDUAR_THORIM_BALCONY_ARRIVE_TOLERANCE;
};

// an early turn at waypoints 2 and 4 cuts into the Paralytic Fields beside them
std::array<BalconyWaypoint, ULDUAR_THORIM_BALCONY_WAYPOINTS> const WAYPOINTS = {{
    {{2141.0f, -408.0f, 438.247f}},
    {{2151.0f, -396.0f, 438.247f}, ULDUAR_THORIM_BALCONY_CORNER_TOLERANCE},
    {{2152.0f, -365.0f, 438.744f}},
    {{2151.0f, -332.0f, 438.247f}, ULDUAR_THORIM_BALCONY_CORNER_TOLERANCE},
    {ULDUAR_THORIM_BALCONY_5},
    {ULDUAR_THORIM_JUMP_START_POINT},
}};

Position const JUMP_END(2137.8818f, -278.18942f, 419.66653f);

bool OnFloor(Player const* bot) { return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD; }

bool WaypointReached(Player const* bot, uint8 index)
{
    auto const& [at, tolerance] = WAYPOINTS[index];
    return !OnFloor(bot) && (bot->GetExactDist2d(at) <= tolerance || bot->GetPositionY() > at.GetPositionY());
}

bool AtJump(Player const* who)
{
    Position const& jump = ULDUAR_THORIM_JUMP_START_POINT;
    return !OnFloor(who) && (who->GetExactDist2d(jump) <= ULDUAR_THORIM_BALCONY_TANK_AT_JUMP ||
                             who->GetPositionY() > jump.GetPositionY());
}

ThorimBalconyRelease FindRelease(ThorimEncounterState const& state, Player* bot)
{
    bool tank = false;
    for (Player* member : LivingMembers(bot))
    {
        if (!PlayerbotAI::IsTank(member) || SquadOf(state, member) != ThorimSquad::Gauntlet)
            continue;

        if (AtJump(member))
            return ThorimBalconyRelease::Tank;

        tank = true;
    }

    if (!tank)
        return ThorimBalconyRelease::NoTank;

    Unit* boss = GetThorim(bot);
    bool late = false;
    if (Aura const* channel = boss->GetAura(SPELL_THORIM_TOUCH_OF_DOMINION))
        late = channel->GetDuration() <= ULDUAR_THORIM_DOMINION_LEAD_MS;
    else if (Aura const* missed = boss->GetAura(SPELL_THORIM_DOMINION_MISSED))
        late = missed->GetMaxDuration() - missed->GetDuration() >= ULDUAR_THORIM_DOMINION_MISSED_WAIT_MS;
    else
        return ThorimBalconyRelease::NoClock;

    return late ? ThorimBalconyRelease::Timer : ThorimBalconyRelease::Held;
}

bool ReleaseUndecided(ThorimEncounterState const& state, Player* bot)
{
    ThorimBalconyRelease const release = state.balconyRelease;
    if (release != ThorimBalconyRelease::Timer)
        return release == ThorimBalconyRelease::Held;

    Unit* boss = GetThorim(bot);
    return boss && boss->HasAura(SPELL_THORIM_DOMINION_MISSED);
}

bool GiantDoorsOpen(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    GameObject* doors = state ? AiOf(bot)->GetGameObject(state->giantDoorsGuid) : nullptr;
    return doors && doors->GetGoState() == GO_STATE_ACTIVE;
}

void RefreshGiantDoors(ThorimEncounterState& state, Player* bot)
{
    if (AiOf(bot)->GetGameObject(state.giantDoorsGuid))
        return;

    GameObject* doors =
        bot->FindNearestGameObject(THORIM_SECOND_COLOSSUS_DOORS_ENTRY, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE);
    state.giantDoorsGuid = doors ? doors->GetGUID() : ObjectGuid::Empty;
}

bool ChecksGiant(Player* bot)
{
    if (!NearThorimEncounter(bot) || !ThorimOnBalconySide(bot) || (OnFloor(bot) && !GiantDoorsOpen(bot)))
        return false;

    Unit* boss = GetThorim(bot);
    return boss && boss->IsAlive();
}

bool BalconyOpen(Player* bot) { return ChecksGiant(bot) && !GetThorimAncientRuneGiant(bot); }

uint8 AdvanceStep(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return 0;

    uint8 const* known = Known(state->balconyStep, bot->GetGUID());
    uint8 step = known ? *known : 0;
    while (step > 0 && !WaypointReached(bot, step - 1))
        --step;

    while (step < WAYPOINTS.size() && WaypointReached(bot, step))
        ++step;

    WriteThorimState(bot).balconyStep[bot->GetGUID()] = step;
    return step;
}

void Rush(Player* bot, uint8 step)
{
    if (step >= WAYPOINTS.size() - 1 || bot->HasAura(NITRO_BOOSTS_SPEED_SPELL))
        return;

    if (NitroBoostsReady(bot))
        UseNitroBoosts(bot);
    else if (bot->getClass() == CLASS_ROGUE && AiOf(bot)->CanCastSpell("sprint", bot))
        AiOf(bot)->CastSpell("sprint", bot);
    else if (bot->GetShapeshiftForm() == FORM_CAT && AiOf(bot)->CanCastSpell("dash", bot))
        AiOf(bot)->CastSpell("dash", bot);
}
}

bool ThorimOnBalconySide(Player const* bot)
{
    return OnFloor(bot) ? ThorimInRampBox(bot->GetPositionX(), bot->GetPositionY()) : !OnThorimArenaRim(bot);
}

bool ThorimBalconyHitAllowed(Player* bot)
{
    if (OnFloor(bot) || !ThorimSplitActive(bot) || GetThorimSquad(bot) != ThorimSquad::Gauntlet ||
        !WaypointReached(bot, WAYPOINTS.size() - 2))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    uint8 const* step = state && state->balconyRelease != ThorimBalconyRelease::Held
                            ? Known(state->balconyStep, bot->GetGUID())
                            : nullptr;
    return step && *step >= WAYPOINTS.size() - 1;
}

bool IsThorimBalconyAdvanceDue(Player* bot)
{
    return GetThorimSquad(bot) == ThorimSquad::Gauntlet && BalconyOpen(bot);
}

bool ThorimBalconyHeld(Player* bot)
{
    return WaypointReached(bot, 0) && IsThorimBalconyAdvanceDue(bot) && ThorimSplitActive(bot) &&
           !ThorimBalconyHitAllowed(bot);
}

bool ThorimBalconyWalk(Player* bot) { return ThorimOnBalconySide(bot) && IsThorimBalconyAdvanceDue(bot); }

bool ThorimBalconyCatRun(Player* bot) { return bot->GetShapeshiftForm() == FORM_CAT && ThorimBalconyWalk(bot); }

void RefreshThorimBalconyLookups(ThorimEncounterState& state, Player* bot)
{
    if (GetThorimSquad(bot) != ThorimSquad::Gauntlet || !ThorimOnBalconySide(bot))
        return;

    if (OnFloor(bot))
        RefreshGiantDoors(state, bot);

    if (!ChecksGiant(bot))
        return;

    RefreshThorimRuneGiant(state, bot);
    if (ReleaseUndecided(state, bot) && ThorimSplitActive(bot) && !GetThorimAncientRuneGiant(bot))
        state.balconyRelease = FindRelease(state, bot);
}

bool AdvanceOnBalcony(RaidWalkAction& self, Player* bot)
{
    if (!IsThorimBalconyAdvanceDue(bot))
        return false;

    bool const bossDown = !ThorimAloft(GetThorim(bot));
    uint8 const step = AdvanceStep(bot);

    // Has to stay ahead of the jump test: hold 2 sits inside the edge tolerance.
    if (Spot const hold = bossDown && step >= WAYPOINTS.size() - 1 ? ThorimBalconyHoldSpot(bot) : std::nullopt)
        return bot->GetExactDist2d(*hold) > ULDUAR_THORIM_BALCONY_HOLD_TOLERANCE && GoTo(self, *hold);

    bool const atEdge = bot->GetExactDist2d(ULDUAR_THORIM_JUMP_START_POINT) <= ULDUAR_THORIM_BALCONY_ARRIVE_TOLERANCE;
    if (bossDown && atEdge)
        return self.JumpTo(ULDUAR_MAP_ID, JUMP_END.GetPositionX(), JUMP_END.GetPositionY(), JUMP_END.GetPositionZ(),
                           MovementPriority::MOVEMENT_COMBAT);

    if (step >= WAYPOINTS.size() && atEdge)
        return false;

    bool const walked = GoTo(self, WAYPOINTS[std::min<size_t>(step, WAYPOINTS.size() - 1)].at);
    if (walked || bot->isMoving())
        Rush(bot, step);

    return walked;
}
}
