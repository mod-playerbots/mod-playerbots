/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesActions.h"

#include "Creature.h"
#include "DrakesDodges.h"
#include "DrakesTargets.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"

using namespace OsDrakes;

bool DrakeFissureDodgeAction::Execute(Event /*event*/)
{
    Position const escape = DrakeFissureEscape(bot);
    if (escape.GetPositionX() == 0.0f && escape.GetPositionY() == 0.0f)
        return false;

    if (bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    return MoveTo(OS_MAP_ID, escape.GetPositionX(), escape.GetPositionY(), escape.GetPositionZ(), false, false, false,
                  false, MovementPriority::MOVEMENT_FORCED, true);
}

bool DrakeMainTankAction::Execute(Event /*event*/)
{
    Creature* drake = GetSoloDrake(bot, _drake);
    if (!drake)
        return false;

    if (drake->GetVictim() != bot && drake->GetDiminishing(DIMINISHING_TAUNT) < DIMINISHING_LEVEL_3 &&
        EncounterHelpers::ClassTauntReady(botAI) && EncounterHelpers::CastClassTaunt(botAI, drake))
        return true;

    if (bot->GetVictim() != drake)
        return Attack(drake);

    return false;
}

bool DrakeAttackTargetAction::Execute(Event /*event*/)
{
    Unit* target = GetDrakeTarget(botAI, _drake);
    if (!target)
        return false;

    return AttackDirect(target);
}

bool DrakePortalAction::Execute(Event /*event*/)
{
    GameObject* portal = bot->FindNearestGameObject(_portalEntry, DRAKE_PORTAL_REACH);
    if (!portal)
        return false;

    if (!portal->IsAtInteractDistance(bot))
        return MoveTo(portal, 0.0f, MovementPriority::MOVEMENT_COMBAT);

    return UseOsPortal(bot, portal);
}

bool DrakeTankCooldownAction::Execute(Event /*event*/)
{
    uint32 const spell = NextTankDefensive(botAI, bot);
    return spell && botAI->CastSpell(spell, bot);
}
