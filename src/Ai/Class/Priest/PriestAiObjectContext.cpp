/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PriestAiObjectContext.h"
#include "DiscPriestStrategy.h"
#include "GenericPriestStrategy.h"
#include "HolyPriestStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "PriestNonCombatStrategy.h"
#include "PriestTriggers.h"
#include "PullStrategy.h"
#include "ShadowPriestStrategy.h"

class PriestStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PriestStrategyFactoryInternal()
    {
        Register<PriestNonCombatStrategy>("nc");
        Register<PullStrategy>("pull", "shoot");
        Register<ShadowPriestAoeStrategy>("aoe");
        Register<ShadowPriestAoeStrategy>("shadow aoe");
        Register<ShadowPriestDebuffStrategy>("dps debuff");
        Register<ShadowPriestDebuffStrategy>("shadow debuff");
        Register<PriestCureStrategy>("cure");
        Register<PriestBuffStrategy>("buff");
        Register<PriestBoostStrategy>("boost");
        Register<PriestShadowResistanceStrategy>("rshadow");
        Register<PriestCcStrategy>("cc");
        Register<PriestHealerDpsStrategy>("healer dps");
    }
};

class PriestCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PriestCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<DiscPriestStrategy>("disc");
        Register<DiscPriestStrategy>("heal");
        Register<ShadowPriestStrategy>("shadow");
        Register<ShadowPriestStrategy>("dps");
        Register<HolyDpsPriestStrategy>("holy dps");
        Register<HolyHealPriestStrategy>("holy");
        Register<HolyHealPriestStrategy>("holy heal");
    }
};

class PriestTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    PriestTriggerFactoryInternal()
    {
        Register<DevouringPlagueTrigger>("devouring plague");
        Register<ShadowWordPainTrigger>("shadow word: pain");
        Register<ShadowWordPainOnAttackerTrigger>("shadow word: pain on attacker");
        Register<DispelMagicTrigger>("dispel magic");
        Register<DispelMagicPartyMemberTrigger>("dispel magic on party");
        Register<CureDiseaseTrigger>("cure disease");
        Register<PartyMemberCureDiseaseTrigger>("party member cure disease");
        Register<PowerWordFortitudeTrigger>("power word: fortitude");
        Register<PowerWordFortitudeOnPartyTrigger>("power word: fortitude on party");
        Register<DivineSpiritTrigger>("divine spirit");
        Register<DivineSpiritOnPartyTrigger>("divine spirit on party");
        Register<InnerFireTrigger>("inner fire");
        Register<VampiricTouchTrigger>("vampiric touch");
        Register<VampiricTouchOnAttackerTrigger>("vampiric touch on attacker");
        Register<ShadowformTrigger>("shadowform");
        Register<VampiricEmbraceTrigger>("vampiric embrace");
        Register<PowerInfusionTrigger>("power infusion");
        Register<InnerFocusTrigger>("inner focus");
        Register<ShadowProtectionTrigger>("shadow protection");
        Register<ShadowProtectionOnPartyTrigger>("shadow protection on party");
        Register<ShackleUndeadTrigger>("shackle undead");
        Register<HolyFireTrigger>("holy fire");
        Register<TouchOfWeaknessTrigger>("touch of weakness");
        Register<HexOfWeaknessTrigger>("hex of weakness");
        Register<ShadowguardTrigger>("shadowguard");
        Register<FearWardOnMainTankTrigger>("fear ward on main tank");
        Register<FeedbackTrigger>("feedback");
        Register<BindingHealTrigger>("binding heal");
        Register<ChastiseTrigger>("chastise");
        Register<SilenceTrigger>("silence");
        Register<SilenceEnemyHealerTrigger>("silence on enemy healer");
        Register<ShadowfiendTrigger>("shadowfiend");
        Register<MindSearChannelCheckTrigger>("mind sear channel check");
    }
};

class PriestAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    PriestAiObjectContextInternal()
    {
        Register<CastPowerInfusionAction>("power infusion");
        Register<CastInnerFocusAction>("inner focus");
        Register<CastShadowWordPainAction>("shadow word: pain");
        Register<CastShadowWordPainOnAttackerAction>("shadow word: pain on attacker");
        Register<CastDevouringPlagueAction>("devouring plague");
        Register<CastMindFlayAction>("mind flay");
        Register<CastHolyFireAction>("holy fire");
        Register<CastSmiteAction>("smite");
        Register<CastMindBlastAction>("mind blast");
        Register<CastShadowformAction>("shadowform");
        Register<CastRemoveShadowformAction>("remove shadowform");
        Register<CastHolyNovaAction>("holy nova");
        Register<CastPowerWordFortitudeAction>("power word: fortitude");
        Register<CastPowerWordFortitudeOnPartyAction>("power word: fortitude on party");
        Register<CastDivineSpiritAction>("divine spirit");
        Register<CastDivineSpiritOnPartyAction>("divine spirit on party");
        Register<CastPowerWordShieldAction>("power word: shield");
        Register<CastPowerWordShieldOnPartyAction>("power word: shield on party");
        Register<CastPowerWordShieldOnNotFullAction>("power word: shield on not full");
        Register<CastRenewAction>("renew");
        Register<CastRenewOnPartyAction>("renew on party");
        Register<CastGreaterHealAction>("greater heal");
        Register<CastGreaterHealOnPartyAction>("greater heal on party");
        Register<CastHealAction>("heal");
        Register<CastHealOnPartyAction>("heal on party");
        Register<CastLesserHealAction>("lesser heal");
        Register<CastLesserHealOnPartyAction>("lesser heal on party");
        Register<CastFlashHealAction>("flash heal");
        Register<CastFlashHealOnPartyAction>("flash heal on party");
        Register<CastDispelMagicAction>("dispel magic");
        Register<CastDispelMagicOnPartyAction>("dispel magic on party");
        Register<CastDispelMagicOnTargetAction>("dispel magic on target");
        Register<CastCureDiseaseAction>("cure disease");
        Register<CastCureDiseaseOnPartyAction>("cure disease on party");
        Register<CastAbolishDiseaseAction>("abolish disease");
        Register<CastAbolishDiseaseOnPartyAction>("abolish disease on party");
        Register<CastFadeAction>("fade");
        Register<CastInnerFireAction>("inner fire");
        Register<CastResurrectionAction>("resurrection");
        Register<CastCircleOfHealingAction>("circle of healing on party");
        Register<CastPsychicScreamAction>("psychic scream");
        Register<CastVampiricTouchAction>("vampiric touch");
        Register<CastVampiricTouchOnAttackerAction>("vampiric touch on attacker");
        Register<CastVampiricEmbraceAction>("vampiric embrace");
        Register<CastDispersionAction>("dispersion");
        Register<CastShadowProtectionAction>("shadow protection");
        Register<CastShadowProtectionOnPartyAction>("shadow protection on party");
        Register<CastShackleUndeadAction>("shackle undead");
        Register<CastPowerInfusionOnPartyAction>("power infusion on party");
        Register<CastSilenceAction>("silence");
        Register<CastSilenceOnEnemyHealerAction>("silence on enemy healer");
        Register<CastManaBurnAction>("mana burn");
        Register<CastLevitateAction>("levitate");
        Register<CastPrayerOfHealingAction>("prayer of healing on party");
        Register<CastLightwellAction>("lightwell");
        Register<CastMindSootheAction>("mind soothe");
        Register<CastTouchOfWeaknessAction>("touch of weakness");
        Register<CastHexOfWeaknessAction>("hex of weakness");
        Register<CastShadowguardAction>("shadowguard");
        Register<CastDesperatePrayerAction>("desperate prayer");
        Register<CastFearWardOnMainTankAction>("fear ward on main tank");
        Register<CastStarshardsAction>("starshards");
        Register<CastElunesGraceAction>("elune's grace");
        Register<CastFeedbackAction>("feedback");
        Register<CastSymbolOfHopeAction>("symbol of hope");
        Register<CastConsumeMagicAction>("consume magic");
        Register<CastChastiseAction>("chastise");
        Register<CastShadowWordDeathAction>("shadow word: death");
        Register<CastShadowfiendAction>("shadowfiend");
        Register<CastMassDispelAction>("mass dispel");
        Register<CastPainSuppressionAction>("pain suppression");
        Register<CastPainSuppressionOnPartyAction>("pain suppression on party");
        Register<CastPrayerOfMendingAction>("prayer of mending on party");
        Register<CastBindingHealAction>("binding heal");
        Register<CastPenanceOnPartyAction>("penance on party");
        Register<CastHymnOfHopeAction>("hymn of hope");
        Register<CastDivineHymnAction>("divine hymn");
        Register<CastMindSearAction>("mind sear");
        Register<CastGuardianSpiritOnPartyAction>("guardian spirit on party");
    }
};

SharedNamedObjectContextList<Strategy> PriestAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> PriestAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> PriestAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> PriestAiObjectContext::sharedValueContexts;

PriestAiObjectContext::PriestAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void PriestAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void PriestAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new PriestStrategyFactoryInternal());
    strategyContexts.Add(new PriestCombatStrategyFactoryInternal());
}

void PriestAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new PriestAiObjectContextInternal());
}

void PriestAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new PriestTriggerFactoryInternal());
}

void PriestAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
