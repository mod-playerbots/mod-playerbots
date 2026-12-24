/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxCamp.h"

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"
#include "VezaxAnimus.h"
#include "VezaxState.h"

#include <array>
#include <cmath>
#include <vector>

namespace UldVezax
{
namespace
{
constexpr std::array<uint8, ULDUAR_VEZAX_TOTAL_SLOTS> VEZAX_SLOT_FILL_ORDER = {{
    0, 10, 1, 11,
    2, 12, 3, 13,
    4, 14, 5, 15,
    6, 16, 7, 17,
    8, 18, 9, 19,
}};

bool VezaxTakesSlot(Player* member)
{
    return member && PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsMainTank(member);
}
}

VezaxFormation ReadVezaxFormation(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return VezaxFormation::Outside;

    Unit* vezax = GetVezax(botAI);
    if (!vezax)
        return VezaxFormation::NoBoss;

    if (std::fabs(bot->GetPositionZ() - vezax->GetPositionZ()) > ULDUAR_VEZAX_ARENA_HEIGHT)
        return VezaxFormation::Outside;

    bool const inRoom = bot->GetExactDist2d(vezax) <= ULDUAR_VEZAX_ARENA_RADIUS;
    if (!vezax->IsInCombat())
        return inRoom ? VezaxFormation::Idle : VezaxFormation::Outside;

    if (inRoom)
        return VezaxFormation::On;

    VezaxEncounterState const* state = VezaxStateOf(botAI);
    return state && state->formationJoined.count(bot->GetGUID()) ? VezaxFormation::Kept : VezaxFormation::Outside;
}

bool VezaxFormationActive(PlayerbotAI* botAI)
{
    VezaxFormation const formation = ReadVezaxFormation(botAI);
    return formation == VezaxFormation::On || formation == VezaxFormation::Kept;
}

float VezaxSlotTolerance(Player* bot)
{
    if (!bot)
        return ULDUAR_VEZAX_SLOT_TOLERANCE;

    return PlayerbotAI::IsMainTank(bot) ? ULDUAR_VEZAX_TANK_SLOT_TOLERANCE
                                        : ULDUAR_VEZAX_SLOT_TOLERANCE;
}

void EnsureVezaxSlotAssignments(VezaxEncounterState& state, Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group || bot->GetMapId() != ULDUAR_MAP_ID)
        return;

    struct SlotCandidate
    {
        Player* member;
        bool takesSlot;
        bool heal;
    };

    std::vector<SlotCandidate> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member)
            continue;

        bool const takesSlot = member->GetMapId() == ULDUAR_MAP_ID && VezaxTakesSlot(member);
        candidates.push_back({member, takesSlot, takesSlot && PlayerbotAI::IsHeal(member)});
    }

    std::vector<ObjectGuid> stale;
    for (auto const& assignment : state.slotAssignments)
    {
        SlotCandidate const* holder = nullptr;
        for (SlotCandidate const& candidate : candidates)
        {
            if (candidate.member->GetGUID() == assignment.first)
            {
                holder = &candidate;
                break;
            }
        }

        if (!holder || !holder->takesSlot)
            stale.push_back(assignment.first);
    }

    for (ObjectGuid const& guid : stale)
        state.slotAssignments.erase(guid);

    std::array<bool, ULDUAR_VEZAX_TOTAL_SLOTS> used = {};
    for (auto const& assignment : state.slotAssignments)
        if (assignment.second < ULDUAR_VEZAX_TOTAL_SLOTS)
            used[assignment.second] = true;

    for (bool const healers : {true, false})
    {
        for (SlotCandidate const& candidate : candidates)
        {
            if (!candidate.takesSlot || candidate.heal != healers)
                continue;

            Player* member = candidate.member;
            if (state.slotAssignments.find(member->GetGUID()) != state.slotAssignments.end())
                continue;

            for (uint8 slotIndex : VEZAX_SLOT_FILL_ORDER)
            {
                if (used[slotIndex])
                    continue;

                state.slotAssignments[member->GetGUID()] = slotIndex;
                used[slotIndex] = true;
                break;
            }
        }
    }
}

bool TryGetVezaxSlot(Player* bot, Position& position)
{
    if (!bot)
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        position = ULDUAR_VEZAX_ANCHOR;
        return true;
    }

    if (!VezaxTakesSlot(bot))
        return false;

    VezaxEncounterState const* state = VezaxStateOf(GET_PLAYERBOT_AI(bot));
    if (!state)
        return false;

    auto const assignmentItr = state->slotAssignments.find(bot->GetGUID());
    if (assignmentItr == state->slotAssignments.end())
        return false;

    if (!TryGetVezaxSlotPosition(bot, assignmentItr->second, position))
        return false;

    PullVezaxSlotIntoAnimusReach(bot, GetVezax(GET_PLAYERBOT_AI(bot)), position);
    return true;
}

bool IsVezaxRaidPositionDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot) && IsVezaxAnimusOnBot(bot))
        return false;

    return VezaxFormationActive(botAI);
}

void UpdateVezaxCamp(VezaxEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (ReadVezaxFormation(botAI) == VezaxFormation::On)
        state.formationJoined.insert(bot->GetGUID());

    if (VezaxTakesSlot(bot) && IsVezaxRaidPositionDue(botAI, bot))
        EnsureVezaxSlotAssignments(state, bot);
}
}
