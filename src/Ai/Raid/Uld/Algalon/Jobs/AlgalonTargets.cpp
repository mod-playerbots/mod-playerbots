/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonTargets.h"

#include "AlgalonKiting.h"
#include "AlgalonStars.h"
#include "AlgalonState.h"
#include "AlgalonTanks.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include <RtiTargetValue.h>

namespace UldAlgalon
{
void AppendAlgalonTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged)
        return;

    if (AlgalonYieldsBoss(bot))
        exclusions.insert(state->boss);

    bool const starTeam = IsAlgalonStarTeam(bot);
    ObjectGuid const focus = StarFocusOf(*state, bot->GetGUID());
    for (AlgalonScanUnit const& unit : state->stars)
        if (!starTeam || unit.guid != focus)
            exclusions.insert(unit.guid);

    bool const handler = state->handler == bot->GetGUID();
    if (!handler)
        for (AlgalonScanUnit const& unit : state->constellations)
            exclusions.insert(unit.guid);

    if (!handler && !state->handler.IsEmpty())
        for (AlgalonScanUnit const& unit : state->darkMatter)
            exclusions.insert(unit.guid);
}

bool AlgalonMayDamage(Player* bot, Unit* target)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged || !target)
        return true;

    if (target->GetEntry() == PB_NPC_ALGALON)
        return !AlgalonYieldsBoss(bot);

    ObjectGuid const guid = target->GetGUID();
    Group* group = bot->GetGroup();
    if (group && group->GetTargetIcon(RtiTargetValue::skullIndex) == guid)
        return true;

    bool const handler = state->handler == bot->GetGUID();
    switch (target->GetEntry())
    {
        case PB_NPC_COLLAPSING_STAR:
            return guid == StarFocusOf(*state, bot->GetGUID()) && IsAlgalonStarTeam(bot);
        case PB_NPC_LIVING_CONSTELLATION:
        {
            Position side;
            return handler && (target->GetVictim() == bot ||
                               TauntLine(*state, bot, target, getMSTime(), side) == AlgalonTauntLine::Clear);
        }
        case PB_NPC_UNLEASHED_DARK_MATTER:
            return handler || state->handler.IsEmpty();
        default:
            return true;
    }
}
}
