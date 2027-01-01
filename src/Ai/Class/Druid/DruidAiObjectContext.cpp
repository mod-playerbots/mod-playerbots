/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DruidAiObjectContext.h"
#include "BalanceDruidStrategy.h"
#include "BearDruidStrategy.h"
#include "CatDruidStrategy.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "DruidPullStrategy.h"
#include "DruidShapeshiftActions.h"
#include "DruidTriggers.h"
#include "GenericDruidNonCombatStrategy.h"
#include "GenericDruidStrategy.h"
#include "Playerbots.h"
#include "RestoDruidStrategy.h"

class DruidStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DruidStrategyFactoryInternal()
    {
        Register<GenericDruidNonCombatStrategy>("nc");
        Register<DruidPullStrategy>("pull");
        Register<DruidAoeStrategy>("aoe");
        Register<DruidCureStrategy>("cure");
        Register<GenericDruidBuffStrategy>("buff");
        Register<DruidBoostStrategy>("boost");
        Register<DruidCcStrategy>("cc");
        Register<DruidHealerDpsStrategy>("healer dps");
        Register<CatOffhealStrategy>("offheal");
        Register<DruidBlanketStrategy>("blanketing");
        Register<DruidTranquilityStrategy>("tranquility");
        Register<FeralChargeDruidStrategy>("feral charge");
    }
};

class DruidDruidStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DruidDruidStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<BearDruidStrategy>("bear");
        Register<BearDruidStrategy>("tank");
        Register<CatDruidStrategy>("cat");
        Register<CatDruidStrategy>("dps");
        Register<BalanceDruidStrategy>("balance");
        Register<RestoDruidStrategy>("resto");
        Register<RestoDruidStrategy>("heal");
    }
};

class DruidTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    DruidTriggerFactoryInternal()
    {
        Register<ClearcastingTrigger>("clearcasting");
        Register<ThornsTrigger>("thorns");
        Register<ThornsOnPartyTrigger>("thorns on party");
        Register<ThornsOnMainTankTrigger>("thorns on main tank");
        Register<BashInterruptSpellTrigger>("bash");
        Register<FaerieFireFeralTrigger>("faerie fire (feral)");
        Register<FaerieFireTrigger>("faerie fire");
        Register<InsectSwarmTrigger>("insect swarm");
        Register<InsectSwarmOnAttackerTrigger>("insect swarm on attacker");
        Register<MoonfireTrigger>("moonfire");
        Register<MoonfireOnAttackerTrigger>("moonfire on attacker");
        Register<NaturesGraspTrigger>("nature's grasp");
        Register<BerserkTrigger>("berserk");
        Register<BerserkActiveTrigger>("berserk active");
        Register<SavageRoarTrigger>("savage roar");
        Register<RakeTrigger>("rake");
        Register<MarkOfTheWildTrigger>("mark of the wild");
        Register<MarkOfTheWildOnPartyTrigger>("mark of the wild on party");
        Register<CurePoisonTrigger>("cure poison");
        Register<PartyMemberCurePoisonTrigger>("party member cure poison");
        Register<EntanglingRootsTrigger>("entangling roots");
        Register<EntanglingRootsKiteTrigger>("entangling roots kite");
        Register<HibernateTrigger>("hibernate");
        Register<BearFormTrigger>("bear form");
        Register<CatFormTrigger>("cat form");
        Register<TreeFormTrigger>("tree form");
        Register<EclipseSolarTrigger>("eclipse (solar)");
        Register<EclipseLunarTrigger>("eclipse (lunar)");
        Register<BashInterruptEnemyHealerSpellTrigger>("bash on enemy healer");
        Register<NaturesSwiftnessTrigger>("nature's swiftness");
        Register<NaturesSwiftnessActiveTrigger>("nature's swiftness active");
        Register<DruidPartyMemberRemoveCurseTrigger>("party member remove curse");
        Register<MangleBearTrigger>("mangle (bear)");
        Register<LacerateTrigger>("lacerate");
        Register<DemoralizeRoarTrigger>("demoralizing roar");
        Register<MangleCatTrigger>("mangle (cat)");
        Register<FerociousBiteTimeTrigger>("ferocious bite time");
        Register<FerociousBiteExecuteTrigger>("ferocious bite execute");
        Register<HurricaneChannelCheckTrigger>("hurricane channel check");
        Register<NoHealerDpsStrategyTrigger>("no healer dps strategy");
        Register<StarfallTrigger>("starfall");
        Register<ForceOfNatureTrigger>("force of nature");
        Register<CycloneTrigger>("cyclone");
        Register<PredatorsSwiftnessTrigger>("predator's swiftness");
        Register<TwoTriggers>(
            "predator's swiftness and cyclone", "predator's swiftness", "cyclone");
        Register<TwoTriggers>(
            "predator's swiftness and hibernate", "predator's swiftness", "hibernate");
        Register<TwoTriggers>(
            "predator's swiftness and entangling roots", "predator's swiftness",
            "entangling roots");
        Register<TwoTriggers>(
            "predator's swiftness and combat party member dead", "predator's swiftness",
            "combat party member dead");
        Register<TwoTriggers>("clearcasting and medium aoe", "clearcasting", "medium aoe");
        Register<ProwlTrigger>("prowl");
        RegisterNamed<BlanketHotTrigger>("rejuvenation blanket", "rejuvenation");
        RegisterNamed<BlanketHotTrigger>("wild growth blanket", "wild growth");
        Register<HealerShouldAttackAndNotBlanketingTrigger>(
            "healer should attack and not blanketing");
        Register<AquaticFormTrigger>("aquatic form");
    }
};

class DruidAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    DruidAiObjectContextInternal()
    {
        Register<CastFeralChargeBearAction>("feral charge - bear");
        Register<CastFeralChargeCatAction>("feral charge - cat");
        Register<CastSwipeBearAction>("swipe (bear)");
        Register<CastFaerieFireFeralAction>("faerie fire (feral)");
        Register<CastFaerieFireAction>("faerie fire");
        Register<CastBearFormAction>("bear form");
        Register<CastDireBearFormAction>("dire bear form");
        Register<CastMoonkinFormAction>("moonkin form");
        Register<CastCatFormAction>("cat form");
        Register<CastTreeFormAction>("tree form");
        Register<CastTravelFormAction>("travel form");
        Register<CastAquaticFormAction>("aquatic form");
        Register<CastCasterFormAction>("caster form");
        Register<CastCancelTreeFormAction>("cancel tree form");
        Register<CastCancelTravelFormAction>("cancel travel form");
        Register<CastCancelBearFormAction>("cancel bear form");
        Register<CastCancelDireBearFormAction>("cancel dire bear form");
        Register<CastCancelCatFormAction>("cancel cat form");
        Register<CastCancelMoonkinFormAction>("cancel moonkin form");
        Register<CastCancelAquaticFormAction>("cancel aquatic form");
        Register<CastMangleBearAction>("mangle (bear)");
        Register<CastMaulAction>("maul");
        Register<CastBashAction>("bash");
        Register<CastGrowlAction>("growl");
        Register<CastChallengingRoarAction>("challenging roar");
        Register<CastDemoralizingRoarAction>("demoralizing roar");
        Register<CastHibernateAction>("hibernate");
        Register<CastEntanglingRootsAction>("entangling roots");
        Register<CastEntanglingRootsCcAction>("entangling roots on cc");
        Register<CastHibernateCcAction>("hibernate on cc");
        Register<CastCycloneCcAction>("cyclone on cc");
        Register<CastWrathAction>("wrath");
        Register<CastStarfallAction>("starfall");
        Register<CastInsectSwarmAction>("insect swarm");
        Register<CastMoonfireAction>("moonfire");
        Register<CastStarfireAction>("starfire");
        Register<CastNaturesGraspAction>("nature's grasp");
        Register<CastClawAction>("claw");
        Register<CastMangleCatAction>("mangle (cat)");
        Register<CastSwipeCatAction>("swipe (cat)");
        Register<CastRakeAction>("rake");
        Register<CastFerociousBiteAction>("ferocious bite");
        Register<CastRipAction>("rip");
        Register<CastMaimAction>("maim");
        Register<CastCowerAction>("cower");
        Register<CastSurvivalInstinctsAction>("survival instincts");
        Register<CastFrenziedRegenerationAction>("frenzied regeneration");
        Register<CastThornsAction>("thorns");
        Register<CastThornsOnPartyAction>("thorns on party");
        Register<CastThornsOnMainTankAction>("thorns on main tank");
        Register<CastLifebloomOnMainTankAction>("lifebloom on main tank");
        Register<CastCurePoisonAction>("cure poison");
        Register<CastCurePoisonOnPartyAction>("cure poison on party");
        Register<CastAbolishPoisonAction>("abolish poison");
        Register<CastAbolishPoisonOnPartyAction>("abolish poison on party");
        Register<CastBerserkAction>("berserk");
        Register<CastTigersFuryAction>("tiger's fury");
        Register<CastSavageRoarAction>("savage roar");
        Register<CastMarkOfTheWildAction>("mark of the wild");
        Register<CastMarkOfTheWildOnPartyAction>("mark of the wild on party");
        Register<CastRegrowthAction>("regrowth");
        Register<CastRejuvenationAction>("rejuvenation");
        Register<CastHealingTouchAction>("healing touch");
        Register<CastRegrowthOnPartyAction>("regrowth on party");
        Register<CastRejuvenationOnPartyAction>("rejuvenation on party");
        Register<CastRejuvenationOnNotFullAction>("rejuvenation on not full");
        Register<CastHealingTouchOnPartyAction>("healing touch on party");
        Register<CastRebirthAction>("rebirth");
        Register<CastReviveAction>("revive");
        Register<CastBarkskinAction>("barkskin");
        Register<CastLacerateAction>("lacerate");
        Register<CastHurricaneAction>("hurricane");
        Register<CastInnervateAction>("innervate");
        Register<CastInnervateOnHealerAction>("innervate on healer");
        Register<CastTranquilityAction>("tranquility");
        Register<CastBashOnEnemyHealerAction>("bash on enemy healer");
        Register<CastNaturesSwiftnessAction>("nature's swiftness");
        Register<CastProwlAction>("prowl");
        Register<CastDashAction>("dash");
        Register<CastShredAction>("shred");
        Register<CastRavageAction>("ravage");
        Register<CastPounceAction>("pounce");
        Register<CastWildGrowthOnPartyAction>("wild growth on party");
        Register<CastPartySwiftmendAction>("swiftmend on party");
        Register<CastPartyNourishAction>("nourish on party");
        Register<CastDruidRemoveCurseOnPartyAction>("remove curse on party");
        Register<CastInsectSwarmOnAttackerAction>("insect swarm on attacker");
        Register<CastMoonfireOnAttackerAction>("moonfire on attacker");
        Register<CastEnrageAction>("enrage");
        Register<CastForceOfNatureAction>("force of nature");
        Register<CastTyphoonAction>("typhoon");
        Register<CastRejuvenationBlanketAction>("rejuvenation blanket");
        Register<CastWildGrowthBlanketAction>("wild growth blanket");
    }
};

SharedNamedObjectContextList<Strategy> DruidAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> DruidAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> DruidAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> DruidAiObjectContext::sharedValueContexts;

DruidAiObjectContext::DruidAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void DruidAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void DruidAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new DruidStrategyFactoryInternal());
    strategyContexts.Add(new DruidDruidStrategyFactoryInternal());
}

void DruidAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new DruidAiObjectContextInternal());
}

void DruidAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new DruidTriggerFactoryInternal());
}

class DruidValueContextInternal : public NamedObjectContext<UntypedValue>
{
public:
    DruidValueContextInternal()
    {
        Register<EclipseSolarProcTimeValue>("eclipse solar proc time");
        Register<EclipseLunarProcTimeValue>("eclipse lunar proc time");
        Register<BlanketHotTargetValue>("blanket hot target");
    }
};

void DruidAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
    valueContexts.Add(new DruidValueContextInternal());
}
