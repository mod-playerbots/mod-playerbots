/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyTriggers.h"

#include "GameObject.h"
#include "Group.h"
#include "Object.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "EncounterHelpers.h"
#include "RaidTankDefensive.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include "UldData.h"
#include "IronAssemblyBattleRez.h"
#include "IronAssemblyCommon.h"
#include "IronAssemblyDefensives.h"
#include "IronAssemblyDispels.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyHazards.h"
#include "IronAssemblyInterrupts.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyNature.h"
#include "IronAssemblyRebuff.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"

using namespace EncounterHelpers;
using namespace UldIronAssembly;

bool IronAssemblyResetEncounterStateTrigger::IsActive()
{
    return IronAssemblyBotHasEncounterState(bot) && IronAssemblyEncounterStateIsStale(botAI);
}

bool IronAssemblyLightningTendrilsTrigger::IsActive()
{
    return IsIronAssemblyTendrilsEscapeDue(botAI, bot);
}

bool IronAssemblyOverloadTrigger::IsActive()
{
    return IsIronAssemblyOverloadEscapeDue(botAI, bot);
}

bool IronAssemblyRuneOfDeathTrigger::IsActive()
{
    return IsIronAssemblyRuneOfDeathEscapeDue(botAI, bot);
}

bool IronAssemblyInterruptTrigger::IsActive()
{
    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    if (!brundir)
        return false;

    return IronAssemblyInterruptDuty(botAI, bot, brundir) != nullptr;
}

bool IronAssemblyTankAssignmentTrigger::IsActive()
{
    return IsIronAssemblyTankAssignmentDue(botAI, bot);
}

bool IronAssemblyShieldOfRunesTrigger::IsActive()
{
    return IsIronAssemblyShieldOfRunesDispelDue(botAI);
}

bool IronAssemblyFusionPunchDispelTrigger::IsActive()
{
    return IsIronAssemblyFusionPunchDispelDue(botAI, bot);
}

bool IronAssemblyRedirectThreatTrigger::IsActive()
{
    return IsIronAssemblyRedirectDue(botAI, bot);
}

bool IronAssemblyRuneOfPowerMeleeTrigger::IsActive()
{
    return IsIronAssemblyMeleeRuneDue(botAI, bot);
}

bool IronAssemblyMeltdownRunOutTrigger::IsActive()
{
    return IronAssemblyMeltdownRoleFor(botAI, bot) == IronAssemblyMeltdownRole::Run;
}

bool IronAssemblyMeltdownStepOutTrigger::IsActive()
{
    Position spot;
    return TryGetIronAssemblyMeltdownStepOut(botAI, bot, spot);
}

bool IronAssemblyTankBattleRezTrigger::IsActive()
{
    IronAssemblyBattleRez duty;
    return IronAssemblyBattleRezDuty(botAI, bot, duty);
}

bool IronAssemblyTankRebuffTrigger::IsActive()
{
    IronAssemblyTankRebuff duty;
    return IronAssemblyTankRebuffDuty(botAI, bot, duty);
}

bool IronAssemblyFusionPunchDefensiveTrigger::IsActive()
{
    return IsIronAssemblyFusionPunchDefensiveDue(botAI, bot);
}

bool IronAssemblyNatureTotemTrigger::IsActive()
{
    return IronAssemblyNatureTotemNext(botAI) != IronAssemblyNatureTotemStep::None;
}

bool IronAssemblyUnheldTauntTrigger::IsActive()
{
    return IronAssemblyUnheldMemberToTaunt(botAI, bot) != nullptr;
}

bool IronAssemblySetDpsPriorityTrigger::IsActive()
{
    return IsIronAssemblyDpsPriorityDue(botAI, bot);
}

bool IronAssemblyRaidPositionTrigger::IsActive()
{
    return IsIronAssemblyRaidPositionDue(botAI, bot);
}
