/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PaladinAiObjectContext.h"
#include "DpsPaladinStrategy.h"
#include "GenericPaladinNonCombatStrategy.h"
#include "HealPaladinStrategy.h"
#include "NamedObjectContext.h"
#include "OffhealRetPaladinStrategy.h"
#include "PaladinActions.h"
#include "PaladinBlessingAction.h"
#include "PaladinBuffStrategies.h"
#include "PaladinPullStrategy.h"
#include "PaladinTriggers.h"
#include "Playerbots.h"
#include "TankPaladinStrategy.h"

class PaladinStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PaladinStrategyFactoryInternal()
    {
        Register<GenericPaladinNonCombatStrategy>("nc");
        Register<PaladinPullStrategy>("pull");
        Register<PaladinCureStrategy>("cure");
        Register<PaladinBoostStrategy>("boost");
        Register<PaladinCcStrategy>("cc");
        Register<PaladinBuffThreatStrategy>("bthreat");
        Register<PaladinHealerDpsStrategy>("healer dps");
    }
};

class PaladinResistanceStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PaladinResistanceStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<PaladinShadowResistanceStrategy>("rshadow");
        Register<PaladinFrostResistanceStrategy>("rfrost");
        Register<PaladinFireResistanceStrategy>("rfire");
        Register<PaladinBuffAoeStrategy>("baoe");
        Register<PaladinBuffArmorStrategy>("barmor");
        Register<PaladinBuffCastStrategy>("bcast");
        Register<PaladinBuffSpeedStrategy>("bspeed");
    }
};

class PaladinBuffStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PaladinBuffStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<PaladinBuffHealthStrategy>("bsanc");
        Register<PaladinBuffManaStrategy>("bwisdom");
        Register<PaladinBuffDpsStrategy>("bmight");
        Register<PaladinBuffStatsStrategy>("bkings");
    }
};

class PaladinCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    PaladinCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<TankPaladinStrategy>("prot");
        Register<TankPaladinStrategy>("tank");
        Register<DpsPaladinStrategy>("ret");
        Register<DpsPaladinStrategy>("dps");
        Register<HealPaladinStrategy>("holy");
        Register<HealPaladinStrategy>("heal");
        Register<OffhealRetPaladinStrategy>("offheal");
    }
};

class PaladinTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    PaladinTriggerFactoryInternal()
    {
        Register<JudgementTrigger>("judgement");
        Register<JudgementOfWisdomTrigger>("judgement of wisdom");
        Register<JudgementOfLightTrigger>("judgement of light");
        Register<SealTrigger>("seal");
        Register<ArtOfWarTrigger>("art of war");
        Register<CrusaderAuraTrigger>("crusader aura");
        Register<RetributionAuraTrigger>("retribution aura");
        Register<DevotionAuraTrigger>("devotion aura");
        Register<SanctityAuraTrigger>("sanctity aura");
        Register<ConcentrationAuraTrigger>("concentration aura");
        Register<ShadowResistanceAuraTrigger>("shadow resistance aura");
        Register<FrostResistanceAuraTrigger>("frost resistance aura");
        Register<FireResistanceAuraTrigger>("fire resistance aura");
        Register<HammerOfJusticeSnareTrigger>("hammer of justice snare");
        Register<HammerOfJusticeInterruptSpellTrigger>("hammer of justice interrupt");
        Register<CleanseCureDiseaseTrigger>("cleanse cure disease");
        Register<CleanseCurePartyMemberDiseaseTrigger>("cleanse party member cure disease");
        Register<CleanseCurePoisonTrigger>("cleanse cure poison");
        Register<CleanseCurePartyMemberPoisonTrigger>("cleanse party member cure poison");
        Register<CleanseCureMagicTrigger>("cleanse cure magic");
        Register<CleanseCurePartyMemberMagicTrigger>("cleanse party member cure magic");
        Register<RighteousFuryTrigger>("righteous fury");
        Register<HolyShieldTrigger>("holy shield");
        Register<HammerOfJusticeEnemyHealerTrigger>("hammer of justice on enemy healer");
        Register<HammerOfJusticeSnareTrigger>("hammer of justice on snare target");
        Register<NotSensingUndeadTrigger>("not sensing undead");
        Register<DivineFavorTrigger>("divine favor");
        Register<DivineShieldLowHealthTrigger>("divine shield low health");
        Register<TurnUndeadTrigger>("turn undead");
        Register<AvengerShieldTrigger>("avenger's shield");
        Register<ConsecrationTrigger>("consecration");
        Register<RepentanceOnHealerTrigger>("repentance on enemy healer");
        Register<RepentanceSnareTrigger>("repentance on snare target");
        Register<RepentanceInterruptTrigger>("repentance interrupt");
        Register<BeaconOfLightOnMainTankTrigger>("beacon of light on main tank");
        Register<SacredShieldOnMainTankTrigger>("sacred shield on main tank");
        Register<HandOfFreedomOnPartyTrigger>("hand of freedom on party");

        Register<AvengingWrathTrigger>("avenging wrath");
        Register<BlessingNeededTrigger>("blessing needed");
    }
};

class PaladinAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    PaladinAiObjectContextInternal()
    {
        Register<CastSealOfCommandAction>("seal of command");
        Register<CastSealOfVengeanceAction>("seal of vengeance");
        Register<CastSealOfCorruptionAction>("seal of corruption");
        Register<CastDivineStormAction>("divine storm");
        Register<CastRedemptionAction>("redemption");
        Register<CastCrusaderStrikeAction>("crusader strike");
        Register<CastCrusaderAuraAction>("crusader aura");
        Register<CastSealOfLightAction>("seal of light");
        Register<CastDevotionAuraAction>("devotion aura");
        Register<CastConcentrationAuraAction>("concentration aura");
        Register<CastHolyWrathAction>("holy wrath");
        Register<CastConsecrationAction>("consecration");
        Register<CastCleanseDiseaseAction>("cleanse disease");
        Register<CastCleansePoisonAction>("cleanse poison");
        Register<CastCleanseMagicAction>("cleanse magic");
        Register<CastPurifyDiseaseAction>("purify disease");
        Register<CastPurifyPoisonAction>("purify poison");
        Register<CastCleansePoisonOnPartyAction>("cleanse poison on party");
        Register<CastCleanseDiseaseOnPartyAction>("cleanse disease on party");
        Register<CastCleanseMagicOnPartyAction>("cleanse magic on party");
        Register<CastPurifyPoisonOnPartyAction>("purify poison on party");
        Register<CastPurifyDiseaseOnPartyAction>("purify disease on party");
        Register<CastSealOfWisdomAction>("seal of wisdom");
        Register<CastSealOfJusticeAction>("seal of justice");
        Register<CastSealOfRighteousnessAction>("seal of righteousness");
        Register<CastFlashOfLightAction>("flash of light");
        Register<CastHandOfReckoningAction>("hand of reckoning");
        Register<CastAvengersShieldAction>("avenger's shield");
        Register<CastExorcismAction>("exorcism");
        Register<CastJudgementAction>("judgement");
        Register<CastJudgementOfLightAction>("judgement of light");
        Register<CastJudgementOfWisdomAction>("judgement of wisdom");
        Register<CastDivineShieldAction>("divine shield");
        Register<CastDivineProtectionAction>("divine protection");
        Register<CastDivineProtectionOnPartyAction>("divine protection on party");
        Register<CastHammerOfJusticeAction>("hammer of justice");
        Register<CastFlashOfLightOnPartyAction>("flash of light on party");
        Register<CastHolyLightAction>("holy light");
        Register<CastHolyLightOnPartyAction>("holy light on party");
        Register<CastLayOnHandsAction>("lay on hands");
        Register<CastLayOnHandsOnPartyAction>("lay on hands on party");
        Register<CastJudgementOfJusticeAction>("judgement of justice");
        Register<CastHammerOfWrathAction>("hammer of wrath");
        Register<CastHolyShieldAction>("holy shield");
        Register<CastHammerOfTheRighteousAction>("hammer of the righteous");
        Register<CastRetributionAuraAction>("retribution aura");
        Register<CastShadowResistanceAuraAction>("shadow resistance aura");
        Register<CastFrostResistanceAuraAction>("frost resistance aura");
        Register<CastFireResistanceAuraAction>("fire resistance aura");
        Register<CastRighteousFuryAction>("righteous fury");
        Register<CastHammerOfJusticeOnEnemyHealerAction>("hammer of justice on enemy healer");
        Register<CastHammerOfJusticeSnareAction>("hammer of justice on snare target");
        Register<CastDivineFavorAction>("divine favor");
        Register<CastSenseUndeadAction>("sense undead");
        Register<CastTurnUndeadAction>("turn undead");
        Register<CastHandOfProtectionOnPartyAction>("hand of protection on party");
        Register<CastRighteousDefenseAction>("righteous defense");
        Register<CastRepentanceAction>("repentance");
        Register<CastRepentanceSnareAction>("repentance on snare target");
        Register<CastRepentanceOnHealerAction>("repentance on enemy healer");
        Register<CastSanctityAuraAction>("sanctity aura");
        Register<CastHolyShockAction>("holy shock");
        Register<CastHolyShockOnPartyAction>("holy shock on party");
        Register<CastDivinePleaAction>("divine plea");
        Register<ShieldOfRighteousnessAction>("shield of righteousness");
        Register<CastBeaconOfLightOnMainTankAction>("beacon of light on main tank");
        Register<CastSacredShieldOnMainTankAction>("sacred shield on main tank");
        Register<CastAvengingWrathAction>("avenging wrath");
        Register<CastDivineIlluminationAction>("divine illumination");
        Register<CastDivineSacrificeAction>("divine sacrifice");
        Register<CastCancelDivineSacrificeAction>("cancel divine sacrifice");
        Register<CastHandOfFreedomOnPartyAction>("hand of freedom on party");
        Register<CastBlessingAction>("cast blessing");
    }
};

SharedNamedObjectContextList<Strategy> PaladinAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> PaladinAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> PaladinAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> PaladinAiObjectContext::sharedValueContexts;

PaladinAiObjectContext::PaladinAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void PaladinAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void PaladinAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new PaladinStrategyFactoryInternal());
    strategyContexts.Add(new PaladinCombatStrategyFactoryInternal());
    strategyContexts.Add(new PaladinBuffStrategyFactoryInternal());
    strategyContexts.Add(new PaladinResistanceStrategyFactoryInternal());
}

void PaladinAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new PaladinAiObjectContextInternal());
}

void PaladinAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new PaladinTriggerFactoryInternal());
}

void PaladinAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
