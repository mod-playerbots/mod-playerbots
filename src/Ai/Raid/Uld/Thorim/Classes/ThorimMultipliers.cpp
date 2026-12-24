/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimMultipliers.h"

#include "AttackAction.h"
#include "BurstCooldowns.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "PaladinActions.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldActions.h"
#include "ThorimBalcony.h"
#include "ThorimCamp.h"
#include "ThorimColossus.h"
#include "ThorimLateHolds.h"
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimTanks.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "UldTriggers.h"
#include "VehicleActions.h"

#include <set>
#include <string>

using namespace EncounterHelpers;
using namespace UldThorim;

static bool ThorimIsTargetSelectionAction(Action* action)
{
    return dynamic_cast<ThorimDpsPriorityAction*>(action) || dynamic_cast<DpsAssistAction*>(action) ||
           dynamic_cast<DpsAoeAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
           dynamic_cast<AggressiveTargetAction*>(action) || dynamic_cast<AttackAnythingAction*>(action) ||
           dynamic_cast<AttackLeastHpTargetAction*>(action);
}

float ThorimRunicBarrierMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    if (!dynamic_cast<MeleeAction*>(action) && !dynamic_cast<ReachTargetAction*>(action))
        return 1.0f;

    if (!ThorimBarrierBailLatched(botAI, bot))
        return 1.0f;

    Unit* colossus = GetThorimRunicColossus(botAI);
    return colossus && AI_VALUE(Unit*, "current target") == colossus ? 0.0f : 1.0f;
}

float ThorimArenaTargetGuardMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    if (!dynamic_cast<AttackAction*>(action) && !dynamic_cast<ReachTargetAction*>(action))
        return 1.0f;

    if (ThorimIsTargetSelectionAction(action))
        return 1.0f;

    if (!ThorimSplitActive(botAI) || GetThorimSquad(botAI, bot) != ThorimSquad::Arena)
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && !ThorimInArenaBox(target) ? 0.0f : 1.0f;
}

float ThorimBalconyGuardMultiplier::GetValue(Action* action)
{
    if (!action || (!dynamic_cast<AttackAction*>(action) && !dynamic_cast<ReachTargetAction*>(action)))
        return 1.0f;

    if (!ThorimOnBalconySide(bot) || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return 1.0f;

    if (ThorimIsTargetSelectionAction(action))
        return 1.0f;

    if (dynamic_cast<ReachTargetAction*>(action) && ThorimPhase2Active(botAI))
        return 0.0f;

    if (!ThorimSplitActive(botAI))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return 1.0f;

    Unit* boss = GetThorim(botAI);
    if (target == boss)
        return ThorimBalconyHitAllowed(botAI, bot) ? 1.0f : 0.0f;

    return target->GetEntry() == NPC_SIF ? 0.0f : 1.0f;
}

static bool ThorimSpellPinsFeet(PlayerbotAI* botAI, Player* bot, CastSpellAction* cast, RaidSpellIdRef& spellIdRef)
{
    if (!cast)
        return false;

    uint32 const spellId = spellIdRef.Get(botAI, cast);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && (info->IsChanneled() || info->CalcCastTime(bot) > 0);
}

float ThorimChainWaitCastHoldMultiplier::GetValue(Action* action)
{
    if (!action || (!ThorimCampWaitingOnChain(botAI, bot) && !ThorimRingWaitingOnChain(botAI, bot)))
        return 1.0f;

    auto const classify = [action]
    {
        Facts facts;
        facts.cast = dynamic_cast<CastSpellAction*>(action);
        return facts;
    };

    Facts& facts = _facts.Get(action, classify);
    return ThorimSpellPinsFeet(botAI, bot, facts.cast, facts.spellId) ? 0.0f : 1.0f;
}

float ThorimRunicSmashCastHoldMultiplier::GetValue(Action* action)
{
    if (!action || !ThorimRunicSmashArmed(botAI, bot))
        return 1.0f;

    auto const classify = [action]
    {
        Facts facts;
        facts.cast = dynamic_cast<CastSpellAction*>(action);
        return facts;
    };

    Facts& facts = _facts.Get(action, classify);
    if (!ThorimSpellPinsFeet(botAI, bot, facts.cast, facts.spellId))
        return 1.0f;

    return IsThorimRunicSmashDodgeDue(botAI, bot) ? 0.0f : 1.0f;
}

float ThorimExternalManaHoldMultiplier::GetValue(Action* action)
{
    if (!action || !PlayerbotAI::IsHeal(bot))
        return 1.0f;

    auto const classify = [action]
    {
        Facts facts;
        facts.cast = dynamic_cast<CastSpellAction*>(action);
        return facts;
    };

    Facts& facts = _facts.Get(action, classify);
    if (!facts.cast)
        return 1.0f;

    return ThorimOverdrawsExternal(botAI, facts.spellId.Get(botAI, facts.cast)) ? 0.0f : 1.0f;
}

float ThorimWaitingTankHoldMultiplier::GetValue(Action* action)
{
    if (!action || !PlayerbotAI::IsTank(bot))
        return 1.0f;

    auto const classify = [action]
    {
        Facts facts;
        facts.swing = dynamic_cast<MeleeAction*>(action) != nullptr;
        facts.cast = facts.swing ? nullptr : dynamic_cast<CastSpellAction*>(action);
        return facts;
    };

    Facts& facts = _facts.Get(action, classify);
    if (!facts.swing && !facts.cast)
        return 1.0f;

    if (facts.cast)
    {
        uint32 const spellId = facts.spellId.Get(botAI, facts.cast);
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || (!info->HasAttribute(SPELL_ATTR0_ON_NEXT_SWING) &&
                      !info->HasAttribute(SPELL_ATTR0_ON_NEXT_SWING_NO_DAMAGE)))
            return 1.0f;
    }

    Unit* boss = GetThorim(botAI);
    if (!boss || action->GetTarget() != boss)
        return 1.0f;

    return ThorimTankWaitingOnHolder(botAI, bot) ? 0.0f : 1.0f;
}
