/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MagMultipliers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "MagActions.h"
#include "MagHelpers.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"

using namespace MagHelpers;
using namespace EncounterHelpers;

float MagtheridonDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    Creature* channeler = GetChanneler(bot, SOUTH_CHANNELER_DB_GUID);
    if (channeler && channeler->GetHealthPct() > CHANNELER_ENGAGED_HEALTH_PCT)
        return 0.0f;

    if (IsAnyChannelerAlive(bot))
        return 1.0f;

    // Hold again from the last Channeler's death to the end of the DPS hold on Magtheridon.
    Unit* magtheridon = GetMagtheridon(bot);
    return !IsMagtheridonActive(magtheridon) || IsMagtheridonDpsHoldActive(bot, magtheridon) ?
        0.0f : 1.0f;
}

float MagtheridonUseManticronCubeMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<MagtheridonUseManticronCubeAction*>(action))
    {
        return 1.0f;
    }

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    if (!IsCubeClicker(bot))
        return 1.0f;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon || !IsMagtheridonActive(magtheridon))
        return 1.0f;

    return IsBlastNovaInterimOver(bot->GetInstanceId()) ? 0.0f : 1.0f;
}

float MagtheridonHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!IsMagtheridonDpsHoldActive(bot, magtheridon))
        return 1.0f;

    // Magtheridon breaks free after 2 minutes even if some Channelers are still alive. You'd have
    // to basically be trying to prolong the fight, but it's technically possible. If it happens,
    // bots keep attacking the Channelers during the hold.
    if (IsAnyChannelerAlive(bot) && action->GetTarget() != magtheridon)
        return 1.0f;

    return GetDpsHoldValue(bot, action);
}

// Bots keep their dead targets between the last Channeler's death and Magtheridon's release so they
// stay in their combat engines.
float MagtheridonKeepInCombatBeforeReleaseMultiplier::GetValueInEncounter(Action* action)
{
    bool const isDropTarget = dynamic_cast<DropTargetAction*>(action);
    if (!isDropTarget && !dynamic_cast<ReachTargetAction*>(action))
        return 1.0f;

    if (!isDropTarget)
    {
        Unit* target = action->GetTarget();
        return target && !target->IsAlive() ? 0.0f : 1.0f;
    }

    Unit* magtheridon = GetMagtheridon(bot);
    return magtheridon && IsMagtheridonReleasePending(bot, magtheridon) ? 0.0f : 1.0f;
}

float MagtheridonControlTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action) || IsTauntAction(bot, action) ||
        dynamic_cast<TankAssistAction*>(action))
    {
        return 0.0f;
    }

    bool const isAvoidAoe = dynamic_cast<AvoidAoeAction*>(action);
    if (!isAvoidAoe && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon)
        return 1.0f;

    if (isAvoidAoe)
        return magtheridon->GetVictim() == bot ? 0.0f : 1.0f;

    // Keep the main tank from charging other tanks' Channelers on the way to the waiting position.
    return PlayerbotAI::IsMainTank(bot) && !IsMagtheridonActive(magtheridon) ? 0.0f : 1.0f;
}

float MagtheridonAvoidDebrisDangerMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<MagtheridonUseManticronCubeAction*>(action) ||
        dynamic_cast<MagtheridonMoveOutOfDebrisAction*>(action))
    {
        return 1.0f;
    }

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (!IsCeilingCollapsed(bot))
        return 1.0f;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon || !IsMagtheridonActive(magtheridon))
        return 1.0f;

    return IsPositionInActiveDebris(
        botAI, bot->GetPositionX(), bot->GetPositionY(), DEBRIS_SUPPRESSION_RADIUS) ? 0.0f : 1.0f;
}
