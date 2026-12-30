/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RogueAiObjectContext.h"
#include "AiObjectContext.h"
#include "AssassinationRogueStrategy.h"
#include "CombatRogueStrategy.h"
#include "GenericRogueNonCombatStrategy.h"
#include "GenericRogueStrategy.h"
#include "LockpickAction.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "PullStrategy.h"
#include "RogueActions.h"
#include "RogueComboActions.h"
#include "RogueFinishingActions.h"
#include "RogueOpeningActions.h"
#include "RogueTriggers.h"

class RogueStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    RogueStrategyFactoryInternal()
    {
        Register<GenericRogueNonCombatStrategy>("nc");
        Register<PullStrategy>("pull", "shoot");
        Register<RogueAoeStrategy>("aoe");
        Register<RogueBoostStrategy>("boost");
        Register<StealthedRogueStrategy>("stealthed");
        Register<StealthStrategy>("stealth");
        Register<RogueCcStrategy>("cc");
    }
};

class RogueCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    RogueCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<CombatRogueStrategy>("combat");
        Register<AssassinationRogueStrategy>("assassin");
    }
};

class RogueTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    RogueTriggerFactoryInternal()
    {
        Register<KickInterruptSpellTrigger>("kick");
        Register<RiposteAvailableTrigger>("riposte");
        Register<RuptureTrigger>("rupture");
        Register<SliceAndDiceTrigger>("slice and dice");
        Register<HungerForBloodTrigger>("hunger for blood");
        Register<RuptureForHungerTrigger>("rupture for hunger");
        Register<ExposeArmorTrigger>("expose armor");
        Register<KickInterruptEnemyHealerSpellTrigger>("kick on enemy healer");
        Register<UnstealthTrigger>("unstealth");
        Register<SapTrigger>("sap");
        Register<InStealthTrigger>("in stealth");
        Register<NoStealthTrigger>("no stealth");
        Register<StealthTrigger>("stealth");
        Register<SprintTrigger>("sprint");
        Register<MainHandWeaponNoEnchantTrigger>("main hand weapon no enchant");
        Register<OffHandWeaponNoEnchantTrigger>("off hand weapon no enchant");
        Register<TricksOfTheTradeOnMainTankTrigger>("tricks of the trade on main tank");
        Register<AdrenalineRushTrigger>("adrenaline rush");
        Register<BladeFlurryTrigger>("blade flurry");
        Register<LockpickTargetTrigger>("lockpick target");
    }
};

class RogueAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    RogueAiObjectContextInternal()
    {
        Register<CastRiposteAction>("riposte");
        Register<CastMutilateAction>("mutilate");
        Register<CastSinisterStrikeAction>("sinister strike");
        Register<CastGougeAction>("gouge");
        Register<CastKidneyShotAction>("kidney shot");
        Register<CastRuptureAction>("rupture");
        Register<CastSliceAndDiceAction>("slice and dice");
        Register<CastHungerForBloodAction>("hunger for blood");
        Register<CastEviscerateAction>("eviscerate");
        Register<CastVanishAction>("vanish");
        Register<CastEvasionAction>("evasion");
        Register<CastCloakOfShadowsAction>("cloak of shadows");
        Register<CastKickAction>("kick");
        Register<CastFeintAction>("feint");
        Register<CastBackstabAction>("backstab");
        Register<CastExposeArmorAction>("expose armor");
        Register<CastKickOnEnemyHealerAction>("kick on enemy healer");
        Register<CastBladeFlurryAction>("blade flurry");
        Register<CastAdrenalineRushAction>("adrenaline rush");
        Register<CastAmbushAction>("ambush");
        Register<CastStealthAction>("stealth");
        Register<CastSprintAction>("sprint");
        Register<CastGarroteAction>("garrote");
        Register<CastCheapShotAction>("cheap shot");
        Register<CastBlindAction>("blind");
        Register<UnstealthAction>("unstealth");
        Register<CastSapAction>("sap");
        Register<CheckStealthAction>("check stealth");
        Register<CastEnvenomAction>("envenom");
        Register<CastTricksOfTheTradeOnMainTankAction>("tricks of the trade on main tank");
        Register<UseBestMainHandPoisonAction>("use best main hand poison");
        Register<UseBestOffHandPoisonAction>("use best off hand poison");
        Register<FanOfKnivesAction>("fan of knives");
        Register<CastKillingSpreeAction>("killing spree");
        Register<CastColdBloodAction>("cold blood");
        Register<PickLockTargetAction>("pick lock target");
    }
};

SharedNamedObjectContextList<Strategy> RogueAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> RogueAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> RogueAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> RogueAiObjectContext::sharedValueContexts;

RogueAiObjectContext::RogueAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts,
                      sharedTriggerContexts, sharedValueContexts)
{
}

void RogueAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void RogueAiObjectContext::BuildSharedStrategyContexts(
    SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new RogueStrategyFactoryInternal());
    strategyContexts.Add(new RogueCombatStrategyFactoryInternal());
}

void RogueAiObjectContext::BuildSharedActionContexts(
    SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new RogueAiObjectContextInternal());
}

void RogueAiObjectContext::BuildSharedTriggerContexts(
    SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new RogueTriggerFactoryInternal());
}

void RogueAiObjectContext::BuildSharedValueContexts(
    SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
