/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonStars.h"
#include "EncounterHelpers.h"
#include "RtiTargetValue.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
Unit* FocusStar(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state ? Resolve(bot, state->focusStar) : nullptr;
}
}

bool IsAlgalonStarMarkDue(Player* bot)
{
    if (!IsMechanicTrackerBot(bot, ULDUAR_MAP_ID) || !AlgalonEngaged(bot))
        return false;

    Unit* star = FocusStar(bot);
    Group* group = bot->GetGroup();
    return star && group && group->GetTargetIcon(RtiTargetValue::starIndex) != star->GetGUID();
}

bool MarkStar(Player* bot)
{
    Unit* star = FocusStar(bot);
    return star && MarkTargetWithStar(bot, star);
}
}
