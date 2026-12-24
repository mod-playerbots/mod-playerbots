/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnTargets.h"

#include "AiObjectContext.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

namespace UldKologarn
{
Unit* GetKologarnDpsTarget(PlayerbotAI* botAI, Player* bot)
{
    if (!bot)
        return nullptr;

    if (PlayerbotAI::IsRangedDps(bot))
    {
        if (Unit* rubble = GetKologarnNearestRubble(botAI, bot))
            return rubble;
    }

    if (Unit* rightArm = GetKologarnRightArm(botAI))
        return rightArm;

    return GetKologarn(botAI);
}

bool IsKologarnDpsTargetDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!KologarnEncounterActive(botAI))
        return false;

    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
        return false;

    Unit* target = GetKologarnDpsTarget(botAI, bot);
    return target && AI_VALUE(Unit*, "current target") != target;
}
}
