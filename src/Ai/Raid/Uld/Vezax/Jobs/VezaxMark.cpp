/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxMark.h"

#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"
#include "VezaxCommon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

using namespace EncounterHelpers;

namespace UldVezax
{
namespace
{
Position VezaxPositionAt(Position const& centre, float bearing, float radius)
{
    return Position(centre.GetPositionX() + std::cos(bearing) * radius,
                    centre.GetPositionY() + std::sin(bearing) * radius, centre.GetPositionZ());
}
}

bool TryGetVezaxMarkSpot(Player* bot, Position& position)
{
    if (!bot)
        return false;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    Unit* vezax = botAI ? GetVezax(botAI) : nullptr;
    if (!vezax)
        return false;

    uint8 slotIndex = 0;
    if (TryGetVezaxDodgeSlot(bot, slotIndex))
    {
        float const side = VezaxSlotIsRightGroup(slotIndex) ? ULDUAR_VEZAX_MARK_SIDE_OFFSET
                                                            : -ULDUAR_VEZAX_MARK_SIDE_OFFSET;
        float const bearing = ULDUAR_VEZAX_ARC_ORIENTATION + side / ULDUAR_VEZAX_CAMP_RADIUS;

        Position spot = VezaxPositionAt(vezax->GetPosition(), Position::NormalizeOrientation(bearing),
                                        ULDUAR_VEZAX_CAMP_RADIUS);
        VezaxFloor const floor = CheckVezaxFloor(bot, vezax->GetPosition(), spot);
        bool const onFloor = floor != VezaxFloor::Off;

        if (onFloor)
            position = spot;
        return onFloor;
    }

    std::array<Position, ULDUAR_VEZAX_MARK_SPOT_COUNT> candidates;
    std::array<float, ULDUAR_VEZAX_MARK_SPOT_COUNT> const bearings = {
        ULDUAR_VEZAX_ARC_ORIENTATION + ULDUAR_VEZAX_MARK_SPOT_ARC_OFFSET,
        ULDUAR_VEZAX_ARC_ORIENTATION - ULDUAR_VEZAX_MARK_SPOT_ARC_OFFSET,
        ULDUAR_VEZAX_ARC_ORIENTATION + static_cast<float>(M_PI)};

    for (uint8 i = 0; i < ULDUAR_VEZAX_MARK_SPOT_COUNT; ++i)
        candidates[i] = VezaxPositionAt(vezax->GetPosition(), Position::NormalizeOrientation(bearings[i]),
                                        ULDUAR_VEZAX_MARK_SPOT_RADIUS);

    std::stable_sort(candidates.begin(), candidates.end(),
                     [bot](Position const& a, Position const& b)
                     {
                         return bot->GetExactDist2d(a.GetPositionX(), a.GetPositionY()) <
                                bot->GetExactDist2d(b.GetPositionX(), b.GetPositionY());
                     });

    VezaxFloor floor = VezaxFloor::Off;
    for (Position candidate : candidates)
    {
        floor = CheckVezaxFloor(bot, vezax->GetPosition(), candidate);
        if (floor == VezaxFloor::Off)
            continue;

        position = candidate;
        break;
    }

    return floor != VezaxFloor::Off;
}

Unit* GetVezaxMarkedAlly(Player* bot)
{
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return nullptr;

    Unit* nearest = nullptr;
    float bestDistance = std::numeric_limits<float>::max();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMapId() != ULDUAR_MAP_ID)
            continue;

        if (!member->HasAura(SPELL_MARK_OF_THE_FACELESS))
            continue;

        float const distance = bot->GetExactDist2d(member);
        if (distance > ULDUAR_VEZAX_MARK_BREAK_DISTANCE || (nearest && distance >= bestDistance))
            continue;

        nearest = member;
        bestDistance = distance;
    }

    return nearest;
}

bool TryGetVezaxMarkBreakSpot(Player* bot, Unit* marked, Position& spot)
{
    if (!bot || !marked)
        return false;

    std::vector<HazardCircle> const avoid = {{marked->GetPosition(), ULDUAR_VEZAX_MARK_BREAK_DISTANCE}};
    Position const candidate = FindNearestPositionClearOfHazards(
        bot, avoid, ULDUAR_VEZAX_HAZARD_LOCAL_SEARCH_RADIUS, 2.0f, static_cast<float>(M_PI) / 8.0f, nullptr,
        VezaxFloorFilter(bot));

    if (candidate == Position())
        return false;

    spot = candidate;
    return true;
}

bool IsVezaxMarkOfTheFacelessDue(PlayerbotAI* botAI, Player* bot)
{
    if (!bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    if (!VezaxEncounterActive(botAI))
        return false;

    Unit* vezax = GetVezax(botAI);
    if (vezax && vezax->GetVictim() == bot)
        return false;

    Position spot;
    if (!TryGetVezaxMarkSpot(bot, spot))
        return false;

    return bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) >
           ULDUAR_VEZAX_MARK_SPOT_TOLERANCE;
}

bool IsVezaxMarkBreakDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsMainTank(bot))
        return false;

    if (bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    if (!VezaxEncounterActive(botAI))
        return false;

    return GetVezaxMarkedAlly(bot) != nullptr;
}
}
