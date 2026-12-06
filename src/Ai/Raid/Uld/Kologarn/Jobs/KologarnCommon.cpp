/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnCommon.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "Unit.h"

namespace UldKologarn
{
Unit* GetKologarn(PlayerbotAI* botAI) { return GetUldUnitByEntry(botAI, NPC_KOLOGARN); }

Unit* GetKologarnRightArm(PlayerbotAI* botAI) { return GetUldUnitByEntry(botAI, NPC_RIGHT_ARM); }

bool KologarnEncounterActive(PlayerbotAI* botAI)
{
    Unit* kologarn = GetKologarn(botAI);
    return kologarn && kologarn->IsInCombat();
}

Unit* GetKologarnNearestRubble(PlayerbotAI* botAI, WorldObject const* from)
{
    if (!from)
        return nullptr;

    Unit* best = nullptr;
    float bestDistance = ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS;

    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_RUBBLE)
            continue;

        float const distance = from->GetExactDist2d(unit);
        if (distance > bestDistance)
            continue;

        best = unit;
        bestDistance = distance;
    }

    return best;
}

bool KologarnHasRubble(PlayerbotAI* botAI)
{
    return GetUldUnitByEntry(botAI, NPC_RUBBLE) != nullptr;
}

bool IsKologarnStoneGripped(Unit const* unit)
{
    return unit && (unit->HasAura(SPELL_STONE_GRIP_10) || unit->HasAura(SPELL_STONE_GRIP_25));
}

Player* GetKologarnBodyTank(PlayerbotAI* botAI)
{
    Unit* kologarn = GetKologarn(botAI);
    if (!kologarn)
        return nullptr;

    Unit* victim = kologarn->GetVictim();
    return victim ? victim->ToPlayer() : nullptr;
}

bool IsKologarnBodyTank(PlayerbotAI* botAI, Player* bot) { return bot && GetKologarnBodyTank(botAI) == bot; }

bool IsKologarnOffTank(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || !bot->IsAlive())
        return false;

    if (!PlayerbotAI::IsMainTank(bot) && !PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        return false;

    return !IsKologarnBodyTank(botAI, bot);
}
}
