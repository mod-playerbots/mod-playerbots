/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EoEMultipliers.h"
#include "Action.h"
#include "EncounterHelpers.h"
#include "EoEData.h"
#include "EoEEncounter_Malygos.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"
#include "RogueActions.h"

float MalygosScionTankAssistMultiplier::GetValue(Action* action)
{
    if (GetMalygosPhase(bot) != MalygosPhase::P2)
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && target->GetEntry() == NPC_SCION_OF_ETERNITY ? 0.0f : 1.0f;
}

float MalygosThreatBrakeMultiplier::GetValue(Action* action)
{
    if (!action || dynamic_cast<CastHealingSpellAction*>(action) || !MalygosThreatBraked(bot))
        return 1.0f;

    Unit* boss = GetMalygos(bot);
    if (!boss)
        return 1.0f;

    Unit* target = action->GetTarget();
    Unit* aimed = target ? target : AI_VALUE(Unit*, "current target");
    if (aimed == boss)
        return 0.0f;

    if (!IsRaidAreaDamage(botAI, action, _splash))
        return 1.0f;

    bool const nearBoss = bot->GetExactDist2d(boss) <= MALYGOS_AREA_THREAT_REACH ||
                          (aimed && aimed->GetExactDist2d(boss) <= MALYGOS_AREA_THREAT_REACH);
    return nearBoss ? 0.0f : 1.0f;
}

float MalygosTricksMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    bool const tricks = _tricks.Get(
        action, [action] { return dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action) != nullptr; });
    if (!tricks)
        return 1.0f;

    MalygosPhase const phase = GetMalygosPhase(bot);
    if (phase != MalygosPhase::P1 && phase != MalygosPhase::Transition)
        return 1.0f;

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    return tank && action->GetTarget() == tank ? 1.0f : 0.0f;
}
