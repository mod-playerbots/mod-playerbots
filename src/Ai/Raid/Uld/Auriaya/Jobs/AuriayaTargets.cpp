/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaTargets.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "UldTargets.h"
#include "Unit.h"

#include <algorithm>
#include <list>

using namespace EncounterHelpers;

namespace UldAuriaya
{
Unit* GetAuriayaFocusTarget(PlayerbotAI* botAI)
{
    if (Unit* sentry = GetUldUnitByEntry(botAI, NPC_AURIAYA_SANCTUM_SENTRY))
        return sentry;

    Unit* defender = GetUldUnitByEntry(botAI, NPC_AURIAYA_FERAL_DEFENDER);

    return IsDownOrFeigning(defender) ? nullptr : defender;
}

bool AuriayaSentriesUnengaged(PlayerbotAI* botAI)
{
    Unit* boss = GetAuriaya(botAI);
    if (!boss || !boss->IsInCombat())
        return false;

    std::list<Creature*> sentries;
    boss->GetCreatureListWithEntryInGrid(sentries, NPC_AURIAYA_SANCTUM_SENTRY, ULDUAR_AURIAYA_PACK_RADIUS);

    return std::any_of(sentries.begin(), sentries.end(),
                       [](Creature* sentry) { return sentry->IsAlive() && !sentry->IsInCombat(); });
}

bool IsAuriayaSetDpsPriorityDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    if (!IsAuriayaEngaged(botAI))
        return false;

    return !AuriayaSentriesUnengaged(botAI) || !EncounterHelpers::GetGroupAssistTank(bot, 0);
}
}
