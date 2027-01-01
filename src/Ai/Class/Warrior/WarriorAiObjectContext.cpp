/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarriorAiObjectContext.h"
#include "ArmsWarriorStrategy.h"
#include "FuryWarriorStrategy.h"
#include "GenericWarriorNonCombatStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "TankWarriorStrategy.h"
#include "WarriorActions.h"
#include "WarriorPullStrategy.h"
#include "WarriorTriggers.h"

class WarriorStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarriorStrategyFactoryInternal()
    {
        Register<GenericWarriorNonCombatStrategy>("nc");
        Register<WarriorPullStrategy>("pull");
        Register<WarriorAoeStrategy>("aoe");
    }
};

class WarriorCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarriorCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<TankWarriorStrategy>("prot");
        Register<TankWarriorStrategy>("tank");
        Register<ArmsWarriorStrategy>("arms");
        Register<FuryWarriorStrategy>("fury");
    }
};

class WarriorTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    WarriorTriggerFactoryInternal()
    {
        Register<HamstringTrigger>("hamstring");
        Register<VictoryRushTrigger>("victory rush");
        Register<DeathWishTrigger>("death wish");
        Register<RecklessnessTrigger>("recklessness");
        Register<BattleShoutTrigger>("battle shout");
        Register<RendDebuffTrigger>("rend");
        Register<RendDebuffOnAttackerTrigger>("rend on attacker");
        Register<BloodrageBuffTrigger>("bloodrage");
        Register<ShieldBashInterruptSpellTrigger>("shield bash");
        Register<DisarmDebuffTrigger>("disarm");
        Register<ConcussionBlowTrigger>("concussion blow");
        Register<SwordAndBoardTrigger>("sword and board");
        Register<ShieldBashInterruptEnemyHealerSpellTrigger>("shield bash on enemy healer");
        Register<BattleStanceTrigger>("battle stance");
        Register<DefensiveStanceTrigger>("defensive stance");
        Register<BerserkerStanceTrigger>("berserker stance");
        Register<ShieldBlockTrigger>("shield block");
        Register<SunderArmorDebuffTrigger>("sunder armor");
        Register<RevengeAvailableTrigger>("revenge");
        Register<OverpowerAvailableTrigger>("overpower");
        Register<MockingBlowTrigger>("mocking blow");
        Register<RampageAvailableTrigger>("rampage");
        Register<MortalStrikeDebuffTrigger>("mortal strike");
        Register<ThunderClapSnareTrigger>("thunder clap on snare target");
        Register<ThunderClapTrigger>("thunder clap");
        Register<BloodthirstBuffTrigger>("bloodthirst");
        Register<WhirlwindTrigger>("whirlwind");
        Register<BerserkerRageBuffTrigger>("berserker rage");
        Register<PummelInterruptEnemyHealerSpellTrigger>("pummel on enemy healer");
        Register<PummelInterruptSpellTrigger>("pummel");
        Register<InterceptInterruptEnemyHealerSpellTrigger>("intercept on enemy healer");
        Register<InterceptInterruptSpellTrigger>("intercept");
        Register<TauntSnareTrigger>("taunt on snare target");
        Register<CommandingShoutTrigger>("commanding shout");
        Register<InterceptSnareTrigger>("intercept on snare target");
        Register<SpellReflectionTrigger>("spell reflection");
        Register<SuddenDeathTrigger>("sudden death");
        Register<SlamInstantTrigger>("instant slam");
        Register<ShockwaveTrigger>("shockwave");
        Register<ShockwaveSnareTrigger>("shockwave on snare target");
        Register<TasteForBloodTrigger>("taste for blood");
        Register<TwoTriggers>("thunder clap and rage", "thunder clap", "light rage available");
        Register<InterceptCanCastTrigger>("intercept can cast");
        Register<TwoTriggers>(
            "intercept and far enemy", "enemy is out of melee", "intercept can cast");
        Register<TwoTriggers>(
            "intercept and rage", "intercept and far enemy", "light rage available");
        Register<VigilanceTrigger>("vigilance");
        Register<ShatteringThrowTrigger>("shattering throw trigger");
    }
};

class WarriorAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    WarriorAiObjectContextInternal()
    {
        Register<CastDevastateAction>("devastate");
        Register<CastOverpowerAction>("overpower");
        Register<CastChargeAction>("charge");
        Register<CastBloodthirstAction>("bloodthirst");
        Register<CastRendAction>("rend");
        Register<CastRendOnAttackerAction>("rend on attacker");
        Register<CastMockingBlowAction>("mocking blow");
        Register<CastDeathWishAction>("death wish");
        Register<CastRecklessnessAction>("recklessness");
        Register<CastBerserkerRageAction>("berserker rage");
        Register<CastVictoryRushAction>("victory rush");
        Register<CastExecuteAction>("execute");
        Register<CastDefensiveStanceAction>("defensive stance");
        Register<CastHamstringAction>("hamstring");
        Register<CastShieldBashAction>("shield bash");
        Register<CastShieldBlockAction>("shield block");
        Register<CastBloodrageAction>("bloodrage");
        Register<CastBattleStanceAction>("battle stance");
        Register<CastHeroicStrikeAction>("heroic strike");
        Register<CastIntimidatingShoutAction>("intimidating shout");
        Register<CastDemoralizingShoutAction>("demoralizing shout");
        Register<CastDemoralizingShoutWithoutLifeTimeCheckAction>(
            "demoralizing shout without life time check");
        Register<CastChallengingShoutAction>("challenging shout");
        Register<CastShieldWallAction>("shield wall");
        Register<CastBattleShoutAction>("battle shout");
        Register<CastThunderClapAction>("thunder clap");
        Register<CastTauntAction>("taunt");
        Register<CastRevengeAction>("revenge");
        Register<CastSlamAction>("slam");
        Register<CastShieldSlamAction>("shield slam");
        Register<CastDisarmAction>("disarm");
        Register<CastSunderArmorAction>("sunder armor");
        Register<CastLastStandAction>("last stand");
        Register<CastShockwaveSnareAction>("shockwave on snare target");
        Register<CastShockwaveAction>("shockwave");
        Register<CastCleaveAction>("cleave");
        Register<CastConcussionBlowAction>("concussion blow");
        Register<CastShieldBashOnEnemyHealerAction>("shield bash on enemy healer");
        Register<CastBerserkerStanceAction>("berserker stance");
        Register<CastCommandingShoutAction>("commanding shout");
        Register<CastRetaliationAction>("retaliation");
        Register<CastMortalStrikeAction>("mortal strike");
        Register<CastSweepingStrikesAction>("sweeping strikes");
        Register<CastInterceptAction>("intercept");
        Register<CastWhirlwindAction>("whirlwind");
        Register<CastPummelAction>("pummel");
        Register<CastPummelOnEnemyHealerAction>("pummel on enemy healer");
        Register<CastPiercingHowlAction>("piercing howl");
        Register<CastRampageAction>("rampage");
        Register<CastSpellReflectionAction>("spell reflection");
        Register<CastThunderClapSnareAction>("thunder clap on snare target");
        Register<CastTauntOnSnareTargetAction>("taunt on snare target");
        Register<CastInterceptOnEnemyHealerAction>("intercept on enemy healer");
        Register<CastInterceptOnSnareTargetAction>("intercept on snare target");
        Register<CastBladestormAction>("bladestorm");
        Register<CastHeroicThrowAction>("heroic throw");
        Register<CastHeroicThrowSnareAction>("heroic throw on snare target");
        Register<CastShatteringThrowAction>("shattering throw");
        Register<CastVigilanceAction>("vigilance");
        Register<CastEnragedRegenerationAction>("enraged regeneration");
    }
};

SharedNamedObjectContextList<Strategy> WarriorAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> WarriorAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> WarriorAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> WarriorAiObjectContext::sharedValueContexts;

WarriorAiObjectContext::WarriorAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void WarriorAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void WarriorAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new WarriorStrategyFactoryInternal());
    strategyContexts.Add(new WarriorCombatStrategyFactoryInternal());
}

void WarriorAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new WarriorAiObjectContextInternal());
}

void WarriorAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new WarriorTriggerFactoryInternal());
}

void WarriorAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
