/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsTanks.h"

#include <algorithm>
#include <string>

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

namespace ToCNorthrendBeasts
{
namespace
{
// keep Gormok before GormokSwap: pass 1 gives his victim the hold, never the swap
constexpr std::array<BeastsTankDuty, 5> DEAL_ORDER = {
    BeastsTankDuty::Gormok,     BeastsTankDuty::Icehowl,        BeastsTankDuty::WormMobile,
    BeastsTankDuty::GormokSwap, BeastsTankDuty::WormStationary,
};

bool CountsForRoster(Player* member, uint32 instanceId)
{
    return member && member->IsInWorld() && member->IsAlive() &&
           member->GetMapId() == TRIAL_OF_THE_CRUSADER_MAP_ID && member->GetInstanceId() == instanceId &&
           GET_PLAYERBOT_AI(member) && IsBeastsTank(member);
}

std::vector<Player*> GatherRoster(Player* bot)
{
    std::vector<Player*> roster;
    uint32 const instanceId = bot->GetInstanceId();

    Group* group = bot->GetGroup();
    if (!group)
    {
        if (CountsForRoster(bot, instanceId))
            roster.push_back(bot);

        return roster;
    }

    ObjectGuid flagged;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        if (slot.flags & MEMBER_FLAG_MAINTANK)
        {
            flagged = slot.guid;
            break;
        }
    }

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (CountsForRoster(member, instanceId))
            roster.push_back(member);
    }

    std::sort(roster.begin(), roster.end(),
              [&flagged](Player* lhs, Player* rhs)
              {
                  bool const lhsFlagged = lhs->GetGUID() == flagged;
                  bool const rhsFlagged = rhs->GetGUID() == flagged;
                  if (lhsFlagged != rhsFlagged)
                      return lhsFlagged;

                  return lhs->GetGUID() < rhs->GetGUID();
              });

    return roster;
}

bool HoldsDuty(BeastsState const& state, ObjectGuid const& guid)
{
    return std::find(state.holder.begin(), state.holder.end(), guid) != state.holder.end();
}
}

void Deal(Player* bot, BeastsState& state, std::array<Creature*, DUTY_COUNT> const& dutyCreature)
{
    state.holder.fill(ObjectGuid::Empty);
    if (std::none_of(dutyCreature.begin(), dutyCreature.end(), [](Creature* beast) { return beast != nullptr; }))
        return;

    for (BeastsTankDuty duty : DEAL_ORDER)
    {
        Creature* beast = dutyCreature[Index(duty)];
        Unit* victim = beast ? beast->GetVictim() : nullptr;
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (tank && IsBeastsTank(tank) && !HoldsDuty(state, tank->GetGUID()))
            state.holder[Index(duty)] = tank->GetGUID();
    }

    std::vector<Player*> roster;
    bool rosterBuilt = false;
    auto const inRoster = [&roster](ObjectGuid const& guid)
    { return std::any_of(roster.begin(), roster.end(), [&guid](Player* tank) { return tank->GetGUID() == guid; }); };

    for (size_t i = 0; i < DEAL_ORDER.size(); ++i)
    {
        size_t const duty = Index(DEAL_ORDER[i]);
        if (!dutyCreature[duty] || !state.holder[duty].IsEmpty())
            continue;

        if (!rosterBuilt)
        {
            roster = GatherRoster(bot);
            rosterBuilt = true;
        }

        auto const free = std::find_if(roster.begin(), roster.end(),
                                       [&state](Player* tank) { return !HoldsDuty(state, tank->GetGUID()); });
        if (free != roster.end())
        {
            state.holder[duty] = (*free)->GetGUID();
            continue;
        }

        for (size_t j = DEAL_ORDER.size() - 1; j > i; --j)
        {
            size_t const lower = Index(DEAL_ORDER[j]);
            if (!state.holder[lower].IsEmpty() && inRoster(state.holder[lower]))
            {
                state.holder[duty] = state.holder[lower];
                state.holder[lower] = ObjectGuid::Empty;
                break;
            }
        }
    }
}

std::vector<Player*> GetBeastsTankRoster(Player* bot) { return bot ? GatherRoster(bot) : std::vector<Player*>(); }

BeastsTankDuty GetBeastsTankDuty(PlayerbotAI* botAI)
{
    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    if (!state)
        return BeastsTankDuty::None;

    Player* bot = botAI->GetBot();
    for (BeastsTankDuty candidate : DEAL_ORDER)
        if (state->holder[Index(candidate)] == bot->GetGUID())
            return candidate;

    return BeastsTankDuty::None;
}

Player* GetBeastsDutyHolder(PlayerbotAI* botAI, BeastsTankDuty duty)
{
    if (duty == BeastsTankDuty::None)
        return nullptr;

    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    if (!state)
        return nullptr;

    ObjectGuid const& guid = state->holder[Index(duty)];
    return guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(map, guid);
}

Unit* GetBeastOfDuty(PlayerbotAI* botAI, BeastsTankDuty duty)
{
    if (duty == BeastsTankDuty::None)
        return nullptr;

    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    return state ? ResolveEngaged(map, state->dutyBeast[Index(duty)]) : nullptr;
}

BeastsTankDuty GetDutyOfBeast(PlayerbotAI* botAI, Unit* beast)
{
    if (!beast)
        return BeastsTankDuty::None;

    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    if (!state)
        return BeastsTankDuty::None;

    ObjectGuid const guid = beast->GetGUID();
    for (BeastsTankDuty duty : DEAL_ORDER)
    {
        if (duty != BeastsTankDuty::GormokSwap && state->dutyBeast[Index(duty)] == guid)
            return duty;
    }

    return BeastsTankDuty::None;
}
}
