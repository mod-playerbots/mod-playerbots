/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HunterAiObjectContext.h"
#include "BeastMasteryHunterStrategy.h"
#include "GenericHunterNonCombatStrategy.h"
#include "GenericHunterStrategy.h"
#include "HunterActions.h"
#include "HunterBuffStrategies.h"
#include "HunterTriggers.h"
#include "MarksmanshipHunterStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "SurvivalHunterStrategy.h"

class HunterStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    HunterStrategyFactoryInternal()
    {
        Register<GenericHunterNonCombatStrategy>("nc");
        Register<HunterPetStrategy>("pet");
        Register<HunterCcStrategy>("cc");
        Register<HunterTrapWeaveStrategy>("trap weave");
        Register<BeastMasteryHunterStrategy>("bm");
        Register<MarksmanshipHunterStrategy>("mm");
        Register<SurvivalHunterStrategy>("surv");
        Register<AoEHunterStrategy>("aoe");
    }
};

class HunterBuffStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    HunterBuffStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<HunterBuffSpeedStrategy>("bspeed");
        Register<HunterBuffDpsStrategy>("bdps");
        Register<HunterNatureResistanceStrategy>("rnature");
    }
};

class HunterTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    HunterTriggerFactoryInternal()
    {
        Register<BlackArrowTrigger>("black arrow");
        Register<HunterNoStingsActiveTrigger>("no stings");
        Register<HuntersPetDeadTrigger>("hunters pet dead");
        Register<HuntersPetLowHealthTrigger>("hunters pet low health");
        Register<HuntersPetMediumHealthTrigger>("hunters pet medium health");
        Register<HuntersMarkTrigger>("hunter's mark");
        Register<FreezingTrapTrigger>("freezing trap");
        Register<RapidFireTrigger>("rapid fire");
        Register<HunterAspectOfThePackTrigger>("aspect of the pack");
        Register<HunterAspectOfTheDragonhawkTrigger>("aspect of the dragonhawk");
        Register<HunterAspectOfTheWildTrigger>("aspect of the wild");
        Register<HunterAspectOfTheViperTrigger>("aspect of the viper");
        Register<TrueshotAuraTrigger>("trueshot aura");
        Register<NoTrackTrigger>("no track");
        Register<SerpentStingOnAttackerTrigger>("serpent sting on attacker");
        Register<HunterPetNotHappy>("pet not happy");
        Register<ConcussiveShotOnSnareTargetTrigger>("concussive shot on snare target");
        Register<ScareBeastTrigger>("scare beast");
        Register<HunterLowAmmoTrigger>("low ammo");
        Register<MisdirectionOnMainTankTrigger>("misdirection on main tank");
        Register<TargetRemoveEnrageTrigger>("tranquilizing shot enrage");
        Register<TargetRemoveMagicTrigger>("tranquilizing shot magic");
        Register<ImmolationTrapNoCdTrigger>("immolation trap no cd");
        Register<KillCommandTrigger>("kill command");
        Register<ExplosiveShotTrigger>("explosive shot");
        Register<LockAndLoadTrigger>("lock and load");
        Register<SilencingShotTrigger>("silencing shot");
        Register<IntimidationTrigger>("intimidation");
        Register<VolleyChannelCheckTrigger>("volley channel check");
    }
};

class HunterAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    HunterAiObjectContextInternal()
    {
        Register<CastAutoShotAction>("auto shot");
        Register<CastAimedShotAction>("aimed shot");
        Register<CastChimeraShotAction>("chimera shot");
        Register<CastArcaneShotAction>("arcane shot");
        Register<CastConcussiveShotAction>("concussive shot");
        Register<CastDistractingShotAction>("distracting shot");
        Register<CastMultiShotAction>("multi-shot");
        Register<CastVolleyAction>("volley");
        Register<CastSerpentStingAction>("serpent sting");
        Register<CastSerpentStingOnAttackerAction>("serpent sting on attacker");
        Register<CastWyvernStingAction>("wyvern sting");
        Register<CastViperStingAction>("viper sting");
        Register<CastScorpidStingAction>("scorpid sting");
        Register<CastHuntersMarkAction>("hunter's mark");
        Register<CastMendPetAction>("mend pet");
        Register<CastKillCommandAction>("kill command");
        Register<CastRevivePetAction>("revive pet");
        Register<CastCallPetAction>("call pet");
        Register<CastBlackArrowAction>("black arrow");
        Register<CastFreezingTrap>("freezing trap");
        Register<CastRapidFireAction>("rapid fire");
        Register<CastRapidFireAction>("boost");
        Register<CastDeterrenceAction>("deterrence");
        Register<CastReadinessAction>("readiness");
        Register<CastAspectOfTheHawkAction>("aspect of the hawk");
        Register<CastAspectOfTheDragonhawkAction>("aspect of the dragonhawk");
        Register<CastAspectOfTheMonkeyAction>("aspect of the monkey");
        Register<CastAspectOfTheWildAction>("aspect of the wild");
        Register<CastAspectOfTheViperAction>("aspect of the viper");
        Register<CastAspectOfThePackAction>("aspect of the pack");
        Register<CastAspectOfTheCheetahAction>("aspect of the cheetah");
        Register<CastTrueshotAuraAction>("trueshot aura");
        RegisterNamed<CastBuffSpellAction>("track humanoids");
        Register<CastFeignDeathAction>("feign death");
        Register<CastWingClipAction>("wing clip");
        Register<CastRaptorStrikeAction>("raptor strike");
        Register<CastMongooseBiteAction>("mongoose bite");
        Register<FeedPetAction>("feed pet");
        Register<CastBestialWrathAction>("bestial wrath");
        Register<CastScareBeastAction>("scare beast");
        Register<CastScareBeastCcAction>("scare beast on cc");
        Register<CastTranquilizingShotAction>("tranquilizing shot");
        Register<CastSteadyShotAction>("steady shot");
        Register<CastKillShotAction>("kill shot");
        Register<CastMisdirectionOnMainTankAction>("misdirection on main tank");
        Register<CastSilencingShotAction>("silencing shot");
        Register<CastDisengageAction>("disengage");
        Register<CastImmolationTrapAction>("immolation trap");
        Register<CastExplosiveTrapAction>("explosive trap");
        Register<CastExplosiveShotBaseAction>("explosive shot base");
        Register<CastExplosiveShotRank4Action>("explosive shot rank 4");
        Register<CastExplosiveShotRank3Action>("explosive shot rank 3");
        Register<CastExplosiveShotRank2Action>("explosive shot rank 2");
        Register<CastExplosiveShotRank1Action>("explosive shot rank 1");
        Register<CastIntimidationAction>("intimidation");
    }
};

SharedNamedObjectContextList<Strategy> HunterAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> HunterAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> HunterAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> HunterAiObjectContext::sharedValueContexts;

HunterAiObjectContext::HunterAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void HunterAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void HunterAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new HunterStrategyFactoryInternal());
    strategyContexts.Add(new HunterBuffStrategyFactoryInternal());
}

void HunterAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new HunterAiObjectContextInternal());
}

void HunterAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new HunterTriggerFactoryInternal());
}

void HunterAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
