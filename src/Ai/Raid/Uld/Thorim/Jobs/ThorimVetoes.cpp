/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimVetoes.h"
#include "GenericSpellActions.h"
#include "PlayerbotAI.h"
#include "RaidEncounter.h"
#include "ReachTargetActions.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimBalcony.h"
#include "ThorimColossus.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimSquads.h"
#include "ThorimTanks.h"

namespace UldThorim
{
namespace
{
namespace Family = RaidEncounterRules::Family;

ThorimActionKind& KindOf(Player* bot, Action* action, ThorimKinds& known)
{
    return known.Get(action,
                     [bot, action]
                     {
                         constexpr RaidEncounterRules::FamilyMask pickers =
                             Family::DpsAssist | Family::DpsAoe | Family::TankAssist | Family::AggressiveTarget |
                             Family::AttackAnything | Family::AttackLeastHp;
                         ThorimActionKind kind;
                         kind.cast = dynamic_cast<CastSpellAction*>(action);
                         kind.heals = dynamic_cast<CastHealingSpellAction*>(action);
                         kind.picks = (ClassifyAction(bot, action) & pickers) ||
                                      action->getName() == "thorim dps priority action";
                         kind.reaches = dynamic_cast<ReachTargetAction*>(action);
                         return kind;
                     });
}

SpellInfo const* SpellOf(Player* bot, ThorimActionKind& kind)
{
    uint32 const spellId = kind.cast ? kind.spellId.Get(AiOf(bot), kind.cast) : 0;
    return spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
}

bool PinsFeet(Player* bot, ThorimActionKind& kind)
{
    SpellInfo const* info = SpellOf(bot, kind);
    return info && (info->IsChanneled() || info->CalcCastTime(bot) > 0);
}
}

bool ThorimBarrierHeld(Player* bot, Action* /*action*/, ThorimKinds& /*known*/)
{
    return ThorimBarrierBailLatched(bot) && CurrentTargetOf(bot) == GetThorimRunicColossus(bot);
}

bool ThorimWaitingTankHeld(Player* bot, Action* action, ThorimKinds& known)
{
    if (!PartOf(bot).tank)
        return false;

    ThorimActionKind& kind = KindOf(bot, action, known);
    SpellInfo const* info = SpellOf(bot, kind);
    if (kind.cast && (!info || (!info->HasAttribute(SPELL_ATTR0_ON_NEXT_SWING) &&
                                !info->HasAttribute(SPELL_ATTR0_ON_NEXT_SWING_NO_DAMAGE))))
        return false;

    Unit* boss = GetThorim(bot);
    return boss && action->GetTarget() == boss && ThorimTankWaitingOnHolder(bot);
}

bool ThorimArenaTargetGuarded(Player* bot, Action* action, ThorimKinds& known)
{
    if (!ThorimSplitActive(bot) || GetThorimSquad(bot) != ThorimSquad::Arena || KindOf(bot, action, known).picks)
        return false;

    Unit* target = CurrentTargetOf(bot);
    return target && !ThorimInArenaBox(target);
}

bool ThorimBalconyGuarded(Player* bot, Action* action, ThorimKinds& known)
{
    if (!ThorimOnBalconySide(bot) || GetThorimSquad(bot) != ThorimSquad::Gauntlet || KindOf(bot, action, known).picks)
        return false;

    if (KindOf(bot, action, known).reaches && ThorimPhase2Active(bot))
        return true;

    Unit* target = ThorimSplitActive(bot) ? CurrentTargetOf(bot) : nullptr;
    return target && (target == GetThorim(bot) ? !ThorimBalconyHitAllowed(bot) : target->GetEntry() == NPC_SIF);
}

bool ThorimBalconyCastHeld(Player* bot, Action* action, ThorimKinds& known)
{
    if (!ThorimBalconyHeld(bot) || KindOf(bot, action, known).heals)
        return false;

    SpellInfo const* info = SpellOf(bot, KindOf(bot, action, known));
    return info && !info->IsPositive();
}

bool ThorimSmashCastHeld(Player* bot, Action* action, ThorimKinds& known)
{
    return ThorimRunicSmashArmed(bot) && PinsFeet(bot, KindOf(bot, action, known)) && ThorimRunicSmashDodgeIndex(bot);
}

bool ThorimExternalManaHeld(Player* bot, Action* action, ThorimKinds& known)
{
    if (!PartOf(bot).heals)
        return false;

    ThorimActionKind& kind = KindOf(bot, action, known);
    return kind.cast && ThorimOverdrawsExternal(bot, kind.spellId.Get(AiOf(bot), kind.cast));
}

bool ThorimChainCastHeld(Player* bot, Action* action, ThorimKinds& known)
{
    return ThorimHealHeldForChain(bot) && PinsFeet(bot, KindOf(bot, action, known));
}
}
