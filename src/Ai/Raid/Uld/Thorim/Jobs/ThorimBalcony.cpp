/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimBalcony.h"

#include <algorithm>
#include <array>

#include "GameObject.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "ThorimSquads.h"
#include "ThorimState.h"

namespace UldThorim
{
namespace
{
std::array<Position const*, ULDUAR_THORIM_BALCONY_WAYPOINTS> const balconyWaypoints = {{
    &ULDUAR_THORIM_BALCONY_1,
    &ULDUAR_THORIM_BALCONY_2,
    &ULDUAR_THORIM_BALCONY_3,
    &ULDUAR_THORIM_BALCONY_4,
    &ULDUAR_THORIM_BALCONY_5,
    &ULDUAR_THORIM_JUMP_START_POINT,
}};

bool ThorimBalconyWaypointReached(Player const* bot, uint8 index)
{
    if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    Position const& here = GetThorimBalconyWaypoint(index);
    return bot->GetExactDist2d(&here) <= ULDUAR_THORIM_BALCONY_ARRIVE_TOLERANCE ||
           bot->GetPositionY() > here.GetPositionY();
}

constexpr uint32 THORIM_SECOND_COLOSSUS_DOORS_ENTRY = 194558;

bool ThorimGiantDoorsOpen(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    GameObject* doors = state && state->giantDoorsGuid ? botAI->GetGameObject(state->giantDoorsGuid) : nullptr;
    return doors && doors->GetGoState() == GO_STATE_ACTIVE;
}

void RefreshThorimGiantDoors(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    GameObject* doors = state.giantDoorsGuid ? botAI->GetGameObject(state.giantDoorsGuid) : nullptr;
    if (!doors)
    {
        doors = bot->FindNearestGameObject(THORIM_SECOND_COLOSSUS_DOORS_ENTRY, ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE);
        state.giantDoorsGuid = doors ? doors->GetGUID() : ObjectGuid::Empty;
    }
}

bool ThorimBalconyChecksGiant(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !NearThorimEncounter(bot))
        return false;

    if (!ThorimOnBalconySide(bot))
        return false;

    if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && !ThorimGiantDoorsOpen(botAI, bot))
        return false;

    Unit* boss = GetThorim(botAI);
    return boss && boss->IsAlive();
}
}

bool ThorimBalconyHitAllowed(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    if (!ThorimSplitActive(botAI) || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    if (!ThorimBalconyWaypointReached(bot, ULDUAR_THORIM_BALCONY_WAYPOINTS - 2))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return false;

    auto const itr = state->balconyStep.find(bot->GetGUID());
    return itr != state->balconyStep.end() && itr->second >= ULDUAR_THORIM_BALCONY_WAYPOINTS - 1;
}

Position const& GetThorimBalconyWaypoint(uint8 index)
{
    return *balconyWaypoints[std::min<uint8>(index, ULDUAR_THORIM_BALCONY_WAYPOINTS - 1)];
}

bool ThorimOnBalconySide(Player const* bot)
{
    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return !OnThorimArenaRim(bot);

    return ThorimInRampBox(bot->GetPositionX(), bot->GetPositionY());
}

bool ThorimBalconyOpen(PlayerbotAI* botAI, Player* bot)
{
    return ThorimBalconyChecksGiant(botAI, bot) && GetThorimAncientRuneGiant(botAI) == nullptr;
}

void RefreshThorimBalconyLookups(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet || !ThorimOnBalconySide(bot))
        return;

    if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        RefreshThorimGiantDoors(state, botAI, bot);

    if (ThorimBalconyChecksGiant(botAI, bot))
        RefreshThorimRuneGiant(state, bot);
}

uint8 ThorimAdvanceBalconyStep(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return 0;

    auto const& steps = state->balconyStep;
    auto const itr = steps.find(bot->GetGUID());
    uint8 step = itr == steps.end() ? 0 : itr->second;

    while (step > 0 && !ThorimBalconyWaypointReached(bot, step - 1))
        --step;

    while (step < ULDUAR_THORIM_BALCONY_WAYPOINTS && ThorimBalconyWaypointReached(bot, step))
        ++step;

    ThorimNoteBalconyStep(bot, step);
    return step;
}

bool IsThorimBalconyAdvanceDue(PlayerbotAI* botAI, Player* bot)
{
    if (GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    return ThorimBalconyOpen(botAI, bot);
}
}
