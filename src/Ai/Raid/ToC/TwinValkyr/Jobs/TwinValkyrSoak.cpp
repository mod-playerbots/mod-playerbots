/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrSoak.h"

#include <cmath>
#include <unordered_map>
#include <vector>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrSoakPlanner.h"
#include "TwinValkyrState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_SOAK_ARRIVED = 0.8f;

TwinValkyrSoakPlanner::Point PointOf(Position const& position)
{
    return {position.GetPositionX(), position.GetPositionY()};
}

void ClearSoaks(TwinValkyrState& state)
{
    state.soak.clear();
    state.soakSpots.clear();
}

bool SoakerFree(Player* member, TwinColour colour, TwinColour vortex)
{
    return member && member->IsAlive() && EssenceOf(member) == colour &&
           (vortex == TwinColour::None || vortex == colour);
}
}

void PlanSoaks(TwinValkyrState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!state.pull.engaged || state.soakers.empty() || !group)
    {
        ClearSoaks(state);
        return;
    }

    TwinColour const colour = SoakColourOf(state.pull);
    Position const stack = CampStackSpot(state.pull.camp);

    TwinValkyrSoakPlanner::Field field;
    field.stack = PointOf(stack);
    float const wallX = stack.GetPositionX() - ARENA_CENTER.GetPositionX();
    float const wallY = stack.GetPositionY() - ARENA_CENTER.GetPositionY();
    float const wallSpan = std::hypot(wallX, wallY);
    if (wallSpan > 0.0f)
        field.wall = {wallX / wallSpan, wallY / wallSpan};

    for (TwinOrb const& orb : state.orbs)
        if (orb.colour == colour && orb.speed > 0.0f)
            field.orbs.push_back({orb.guid.GetRawValue(), PointOf(orb.position), PointOf(orb.destination), orb.speed});

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInMap(bot) && EssenceOf(member) != colour)
            field.blockers.push_back(PointOf(member->GetPosition()));
    }

    for (ObjectGuid const& guid : state.soakers)
    {
        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        if (SoakerFree(member, colour, state.vortex) && member->IsInMap(bot))
            field.soakers.push_back({guid.GetRawValue(), PointOf(member->GetPosition()), member->GetSpeed(MOVE_RUN)});
    }

    for (auto const& [soaker, orb] : state.soak)
    {
        auto const spot = state.soakSpots.find(soaker);
        if (spot != state.soakSpots.end())
            field.held.push_back({soaker.GetRawValue(), orb.GetRawValue(), PointOf(spot->second)});
    }

    std::unordered_map<ObjectGuid, Position> spots;
    for (TwinValkyrSoakPlanner::Job const& job : TwinValkyrSoakPlanner::Plan(field))
    {
        ObjectGuid const soaker(job.soaker);
        state.soak[soaker] = ObjectGuid(job.orb);
        spots[soaker] = Position(job.spot.x, job.spot.y, stack.GetPositionZ());
    }

    std::vector<ObjectGuid> dropped;
    for (auto const& [soaker, orb] : state.soak)
        if (!spots.count(soaker))
            dropped.push_back(soaker);

    for (ObjectGuid const& soaker : dropped)
        state.soak.erase(soaker);

    state.soakSpots = std::move(spots);
}

bool TwinSoakSpot(Player* bot, Position& spot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    TwinValkyrState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state)
        return false;

    auto const found = state->soakSpots.find(bot->GetGUID());
    if (found == state->soakSpots.end())
        return false;

    spot = found->second;
    return true;
}

bool TwinValkyrSoakWalkDue(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->IsAlive() && TwinSoakSpot(bot, spot) && bot->GetExactDist2d(spot) > TWIN_SOAK_ARRIVED;
}
}
