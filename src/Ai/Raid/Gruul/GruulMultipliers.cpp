/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GruulMultipliers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "GruulActions.h"
#include "GruulHelpers.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "ShamanActions.h"

using namespace GruulHelpers;
using namespace EncounterHelpers;

// Shared

float GruulsLairDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_GRUULS_LAIR);
    if (!bossId)
        return 1.0f;

    switch (static_cast<GruulBosses>(*bossId))
    {
        case GruulBosses::DATA_GRUUL_THE_DRAGONKILLER:
        {
            Unit* gruul = GetGruulsLairBoss(bot, GruulBosses::DATA_GRUUL_THE_DRAGONKILLER);
            return !gruul || gruul->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
        }
        case GruulBosses::DATA_HIGH_KING_MAULGAR:
        {
            // Go by Blindeye's health because he is first in the kill order.
            Unit* blindeye = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);
            return blindeye && blindeye->GetHealthPct() > BLINDEYE_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
        }
        default:
            return 1.0f;
    }
}

// High King Maulgar <Lord of the Ogres>

float HighKingMaulgarControlTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    return dynamic_cast<TankAssistAction*>(action) ||
        dynamic_cast<CombatFormationMoveAction*>(action) ? 0.0f : 1.0f;
}

float HighKingMaulgarRestrictTauntingMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    bool const isAoeThreat = IsAoeThreatAction(bot, action);
    if (!isAoeThreat && !IsTauntAction(bot, action))
        return 1.0f;

    // The main tank stays on Maulgar the whole time, so it can do whatever.
    if (PlayerbotAI::IsMainTank(bot))
        return 1.0f;

    // Blindeye and Olm are tanked next to each other by separate tanks, so don't use AoE threat
    // abilities until Blindeye is dead.
    if (isAoeThreat && GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER))
        return 0.0f;

    // Single-target taunts are a problem only on Kiggler. A moonkin tanks him, and the Blindeye and
    // Olm tanks attack him once their own ogres are dead.
    Unit* kiggler = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED);
    if (!kiggler)
        return 1.0f;

    if (!GetKigglerMoonkinTank(botAI))
        return 1.0f;

    return AI_VALUE(Unit*, "current target") == kiggler ? 0.0f : 1.0f;
}

float HighKingMaulgarDisableDpsAssistMultiplier::GetValueInEncounter(Action* action)
{
    return botAI->GetState() == BOT_STATE_COMBAT &&
        dynamic_cast<DpsAssistAction*>(action) ? 0.0f : 1.0f;
}

float HighKingMaulgarAvoidWhirlwindMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<HighKingMaulgarRunAwayFromWhirlwindAction*>(action))
    {
        return 1.0f;
    }

    Unit* maulgar = GetEncounterBoss();
    if (!maulgar || !maulgar->HasAura(Id(GruulSpells::SPELL_WHIRLWIND)))
        return 1.0f;

    if (PlayerbotAI::IsMainTank(bot))
        return 1.0f;

    return bot->GetExactDist2d(maulgar) < MAULGAR_WHIRLWIND_HOLD_DISTANCE ? 0.0f : 1.0f;
}

float HighKingMaulgarLetMageTankStealSpellShieldMultiplier::GetValueInEncounter(Action* action)
{
    // This includes the mage tank because it steals Spell Shield through its own raid action.
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_HUNTER && botClass != CLASS_MAGE && botClass != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastPurgeAction*>(action) &&
        !dynamic_cast<CastTranquilizingShotAction*>(action) &&
        !dynamic_cast<CastSpellstealAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && target->GetEntry() == Id(GruulNpcs::NPC_KROSH_FIREHAND) ? 0.0f : 1.0f;
}

float HighKingMaulgarControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    // Krosh and Kiggler are the last to die before Maulgar. Once only Maulgar is left, the standard
    // Misdirection strategy is fine.
    return GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND) ||
        GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED) ? 0.0f : 1.0f;
}

float HighKingMaulgarControlMageTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_MAGE)
        return 1.0f;

    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction)
        return 1.0f;

    if (!IsKroshMageTank(botAI) || !GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND))
        return 1.0f;

    if (action->getThreatType() == Action::ActionThreatType::Aoe ||
        dynamic_cast<CastIceBlockAction*>(action) ||
        dynamic_cast<CastInvisibilityAction*>(action) ||
        dynamic_cast<CastManaShieldAction*>(action))
    {
        return 0.0f;
    }

    if (!dynamic_cast<CastEvocationAction*>(action))
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", spellAction->getSpell());
        return WouldSpendSpellstealReserve(bot, spellId) ? 0.0f : 1.0f;
    }

    Aura const* spellShield = bot->GetAura(Id(GruulSpells::SPELL_SPELL_SHIELD));
    return spellShield && spellShield->GetDuration() >= EVOCATION_MIN_SPELL_SHIELD_MS ? 1.0f : 0.0f;
}

// Gruul the Dragonkiller

float GruulTheDragonkillerControlTankMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    return dynamic_cast<CombatFormationMoveAction*>(action) ||
        dynamic_cast<AvoidAoeAction*>(action) ? 0.0f : 1.0f;
}

float GruulTheDragonkillerStaySpreadForShatterMultiplier::GetValueInEncounter(Action* action)
{
    if (!HasGroundSlam(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    return dynamic_cast<GruulTheDragonkillerShatterSpreadAction*>(action) ||
        dynamic_cast<GruulTheDragonkillerGetOutOfCaveInAction*>(action) ? 1.0f : 0.0f;
}

// Near a Cave In, bots ignore the ranged spread and standard movement so they don't run back in.
// Tanks can still move to their target, and the tank holding Gruul isn't restricted at all.
float GruulTheDragonkillerControlAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<AttackAction*>(action))
        return 1.0f;

    bool const isReachTargetSpell = dynamic_cast<CastReachTargetSpellAction*>(action);

    if (PlayerbotAI::IsTank(bot) &&
        (isReachTargetSpell || dynamic_cast<ReachTargetAction*>(action)))
    {
        return 1.0f;
    }

    if (!isReachTargetSpell && !dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<GruulTheDragonkillerGetOutOfCaveInAction*>(action))
        return 1.0f;

    // The shatter spread multiplier takes over during Ground Slam (and allows the Cave In escape).
    if (HasGroundSlam(bot))
        return 1.0f;

    Unit* gruul = GetEncounterBoss();
    if (!gruul || gruul->GetVictim() == bot)
        return 1.0f;

    return IsNearCaveIn(botAI, CAVE_IN_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

// At run speed 0 (a snare of -100% or more), the core does not start a spline, because
// MoveSplineInitArgs::Validate rejects any speed of 0.01 or less. MoveTo still records the move and
// returns true.
float GruulTheDragonkillerHoldWhileSnaredMultiplier::GetValueInEncounter(Action* action)
{
    return bot->GetSpeed(MOVE_RUN) <= 0.0f && dynamic_cast<MovementAction*>(action) ? 0.0f : 1.0f;
}
