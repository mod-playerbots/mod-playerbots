/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "InstanceScript.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SWPEncounter_Brut.h"
#include "SWPEncounter_Felmyst.h"
#include "SWPEncounter_Kalec.h"
#include "SWPEncounter_KJ.h"
#include "SWPEncounter_Muru.h"
#include "SWPEncounter_Twins.h"
#include "SWPInstanceState.h"
#include "SWPShared.h"
#include "SWPTriggers.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

// Shared

bool SunwellResetEncounterStatesAction::Execute(Event /*event*/)
{
    uint32 const instanceId = bot->GetInstanceId();

    bool reset = false;

    // Kalecgos
    Action* kalecgosSpreadAction = context->GetAction("kalecgos spread ranged");
    if (kalecgosSpreadAction && static_cast<KalecgosSpreadRangedAction*>(kalecgosSpreadAction)
            ->ResetInitialRangedPositionReached())
    {
        reset = true;
    }

    Action* kalecgosPetAction = context->GetAction("kalecgos set pet stance");
    if (kalecgosPetAction &&
        static_cast<KalecgosSetPetStanceAction*>(kalecgosPetAction)->ResetPetStance())
    {
        reset = true;
    }

    // Brutallus
    Action* brutallusAction = context->GetAction("brutallus tanks position and swap");
    if (brutallusAction && static_cast<BrutallusTanksPositionAndSwapAction*>(brutallusAction)
            ->ResetMainTankPlacement())
    {
        reset = true;
    }

    // Felmyst
    Action* felmystKiteAction = context->GetAction("felmyst kite demonic vapor");
    if (felmystKiteAction &&
        static_cast<FelmystKiteDemonicVaporAction*>(felmystKiteAction)->ResetRouteProgress())
    {
        reset = true;
    }

    Action* felmystAvoidAction = context->GetAction("felmyst avoid demonic vapor");
    if (felmystAvoidAction &&
        static_cast<FelmystAvoidDemonicVaporAction*>(felmystAvoidAction)->ResetLastStep())
    {
        reset = true;
    }

    Action* felmystFogAction = context->GetAction("felmyst move to safe fog lane");
    if (felmystFogAction &&
        static_cast<FelmystMoveToSafeFogLaneAction*>(felmystFogAction)->ResetLastStep())
    {
        reset = true;
    }

    Trigger* felmystTakeoffTrigger = context->GetTrigger("felmyst takeoff is near");
    if (felmystTakeoffTrigger &&
        static_cast<FelmystTakeoffIsNearTrigger*>(felmystTakeoffTrigger)->ResetEarlyMove())
    {
        reset = true;
    }

    Action* felmystPetAction = context->GetAction("felmyst set pet stance");
    if (felmystPetAction &&
        static_cast<FelmystSetPetStanceAction*>(felmystPetAction)->ResetPetStance())
    {
        reset = true;
    }

    // Eredar Twins
    Action* eredarTwinsTankAction =
        context->GetAction("eredar twins alythess tank move out of blaze");
    if (eredarTwinsTankAction &&
        static_cast<EredarTwinsAlythessTankMoveOutOfBlazeAction*>(eredarTwinsTankAction)
            ->ResetAlythessTankStep())
    {
        reset = true;
    }

    Action* eredarTwinsPetAction = context->GetAction("eredar twins set pet stance");
    if (eredarTwinsPetAction &&
        static_cast<EredarTwinsSetPetStanceAction*>(eredarTwinsPetAction)->ResetPetStance())
    {
        reset = true;
    }

    // M'uru
    Action* muruRangedAction = context->GetAction("m'uru position ranged by phase");
    if (muruRangedAction && static_cast<MuruPositionRangedByPhaseAction*>(muruRangedAction)
            ->ResetEntropiusRangedPositionReached())
    {
        reset = true;
    }

    Action* muruClearAction = context->GetAction("m'uru move clear of void zones and fiends");
    if (muruClearAction &&
        static_cast<MuruMoveClearOfVoidZonesAndFiendsAction*>(muruClearAction)->ResetLastStep())
    {
        reset = true;
    }

    Action* muruPetAction = context->GetAction("m'uru set pet stance");
    if (muruPetAction &&
        static_cast<MuruSetPetStanceAction*>(muruPetAction)->ResetPetStance())
    {
        reset = true;
    }

    // Kil'jaeden
    // If Kil'jaeden dies while a bot is controlling a dragon, the bot will remain rooted after the
    // encounter, so an out-of-encounter release is needed.
    reset |= ReleaseStaleRootFlag(bot);

    if (!IsMechanicTrackerBot(bot, MAP_THE_SUNWELL))
        return reset;

    reset |= ClearStrategyTargetIcon(
        bot, RtiTargetValue::skullIndex, { Id(SwpNpcs::NPC_HAND_OF_THE_DECEIVER) });

    reset |= SwpResetInstance(instanceId);

    return reset;
}

bool SunwellAssignClassRolesAction::Execute(Event /*event*/)
{
    return UpdateSwpClassRoles(botAI);
}

bool SunwellRemoveAuraAction::Execute(Event /*event*/)
{
    if (!IsEncounterInProgress(bot, MAP_THE_SUNWELL))
        return ClearBurnAfterBrutallus() || ClearFireBloomAfterKiljaeden();

    uint32 const spellId = GetCancelableSelfImmunity(bot);
    if (!spellId)
        return false;

    bot->RemoveOwnedAura(spellId, ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
    return true;
}

// It is Blizzlike for Burn to persist after the kill, but bots will murder the raid without a
// dedicated non-combat strategy for it. It's not enjoyable to wait the Burn out, so just clear it.
bool SunwellRemoveAuraAction::ClearBurnAfterBrutallus()
{
    if (!HasBrutallusBurnInDeadScar(bot))
        return false;

    bot->RemoveAura(Id(SwpSpells::SPELL_BURN));
    return true;
}

// It is also Blizzlike for Fire Bloom to persist after the kill, and it keeps hitting allies within
// 10 yd for up to 20s.
bool SunwellRemoveAuraAction::ClearFireBloomAfterKiljaeden()
{
    if (!HasKiljaedenFireBloomNearSunwell(bot))
        return false;

    bot->RemoveAura(Id(SwpSpells::SPELL_FIRE_BLOOM));
    return true;
}

bool SunwellRemoveDebuffWithImmunityAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    return spellId && botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
}

bool SunwellMisdirectToMainTankAction::Execute(Event /*event*/)
{
    Unit* boss = GetSwpBoss(bot, _boss);
    if (!boss)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || !mainTank->IsAlive())
        return false;

    return MisdirectToTank(botAI, boss, mainTank);
}

// Trash

bool VolatileFiendInterceptAction::Execute(Event /*event*/)
{
    Creature* fiend = GetNearestVolatileFiend(botAI);
    if (!fiend || !fiend->IsSummon() || AI_VALUE(Unit*, "current target") == fiend)
        return false;

    return Attack(fiend);
}

bool VolatileFiendInterceptAction::isUseful()
{
    return IsVolatileFiendInterceptor(bot);
}

bool VolatileFiendMoveAwayAction::Execute(Event /*event*/)
{
    Creature* fiend = GetNearestVolatileFiend(botAI);
    if (!fiend)
        return false;

    float const distanceToFiend = bot->GetExactDist(fiend);
    if (distanceToFiend >= VOLATILE_FIEND_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(fiend, VOLATILE_FIEND_CLEARANCE - distanceToFiend);
}

bool VolatileFiendMoveAwayAction::isUseful()
{
    return !PlayerbotAI::IsTank(bot);
}

bool ApocalypseGuardAttackWithHolyMagicAction::Execute(Event /*event*/)
{
    Unit* guard = GetInfernalDefenseGuard(botAI);
    if (!guard)
        return false;

    bool const isPriest = bot->getClass() == CLASS_PRIEST;
    uint32 const spellId = AI_VALUE2(uint32, "spell id", isPriest ? "smite" : "exorcism");
    if (!IsInSpellReach(bot, guard, spellId))
        return false;

    if (isPriest && bot->HasAura(Id(SwpSpells::SPELL_SHADOWFORM)))
    {
        bot->RemoveOwnedAura(
            Id(SwpSpells::SPELL_SHADOWFORM), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
    }

    return botAI->CanCastSpell(spellId, guard) && botAI->CastSpell(spellId, guard);
}
