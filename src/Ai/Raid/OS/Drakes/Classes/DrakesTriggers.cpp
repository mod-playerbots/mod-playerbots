/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesTriggers.h"

#include "Creature.h"
#include "DrakesDefensives.h"
#include "DrakesDodges.h"
#include "DrakesRealm.h"
#include "DrakesTargets.h"
#include "GameObject.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDirectTargeting.h"
#include "RaidTankDefensive.h"

using namespace OsDrakes;

bool DrakeFissureTrigger::IsActive() { return SoloDrakeFightLive(bot, _drake) && NeedsDrakeFissureDodge(bot); }

bool DrakeMainTankTrigger::IsActive()
{
    if (!PlayerbotAI::IsMainTank(bot) || HasTwilightShift(bot))
        return false;

    Creature* drake = GetSoloDrake(bot, _drake);
    return drake && (drake->GetVictim() != bot || bot->GetVictim() != drake);
}

bool DrakeTargetTrigger::IsActive()
{
    Unit* pick = GetDrakeTarget(botAI, _drake);
    if (!pick)
        return false;

    return AI_VALUE(Unit*, "current target") != pick || RaidPetOffPick(botAI, pick);
}

bool DrakePortalEnterTrigger::IsActive()
{
    if (HasTwilightShift(bot) || !DrakeSquadMember(bot, _drake) || !DrakeRealmWorthEntering(bot, _drake))
        return false;

    return bot->FindNearestGameObject(GoId::TwilightPortal, DRAKE_PORTAL_REACH) != nullptr;
}

bool DrakeRealmExitTrigger::IsActive() { return HasTwilightShift(bot) && !DiscipleAlive(bot, _drake); }

bool DrakeTankCooldownTrigger::IsActive()
{
    return PlayerbotAI::IsTank(bot) && DrakeTankCooldownWindowOpen(bot, _drake) && NextTankDefensive(botAI, bot) != 0;
}

bool DrakeMeleeBreathTrigger::IsActive()
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot) || HasTwilightShift(bot))
        return false;

    Creature* drake = GetSoloDrake(bot, _drake);
    return drake && bot->GetVictim() == drake && drake->GetVictim() != bot && InDrakeBreathCone(bot, drake);
}
