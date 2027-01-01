/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WarlockAiObjectContext.h"
#include "AfflictionWarlockStrategy.h"
#include "DemonologyWarlockStrategy.h"
#include "DestructionWarlockStrategy.h"
#include "GenericTriggers.h"
#include "GenericWarlockNonCombatStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "PullStrategy.h"
#include "Strategy.h"
#include "UseItemAction.h"
#include "WarlockActions.h"
#include "WarlockTriggers.h"
#include "WarlockValues.h"

class WarlockStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockStrategyFactoryInternal()
    {
        Register<GenericWarlockNonCombatStrategy>("nc");
        Register<WarlockRitualOfSoulsStrategy>("ritualofsouls");
        Register<PullStrategy>("pull", "shoot");
        Register<WarlockBoostStrategy>("boost");
        Register<WarlockCcStrategy>("cc");
        Register<WarlockPetStrategy>("pet");
        Register<MetaMeleeAoeStrategy>("meta melee");
        Register<AoEWarlockStrategy>("aoe");
    }
};

class WarlockCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<AfflictionWarlockStrategy>("affli");
        Register<DemonologyWarlockStrategy>("demo");
        Register<DestructionWarlockStrategy>("destro");
    }
};

class WarlockPetStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockPetStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<SummonImpStrategy>("imp");
        Register<SummonVoidwalkerStrategy>("voidwalker");
        Register<SummonSuccubusStrategy>("succubus");
        Register<SummonFelhunterStrategy>("felhunter");
        Register<SummonFelguardStrategy>("felguard");
    }
};

class WarlockSoulstoneStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockSoulstoneStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<SoulstoneSelfStrategy>("ss self");
        Register<SoulstoneMasterStrategy>("ss master");
        Register<SoulstoneTankStrategy>("ss tank");
        Register<SoulstoneHealerStrategy>("ss healer");
    }
};

class WarlockCurseStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockCurseStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<WarlockCurseOfAgonyStrategy>("curse of agony");
        Register<WarlockCurseOfTheElementsStrategy>("curse of elements");
        Register<WarlockCurseOfDoomStrategy>("curse of doom");
        Register<WarlockCurseOfExhaustionStrategy>("curse of exhaustion");
        Register<WarlockCurseOfTonguesStrategy>("curse of tongues");
        Register<WarlockCurseOfWeaknessStrategy>("curse of weakness");
    }
};

class WarlockWeaponStoneStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    WarlockWeaponStoneStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<UseFirestoneStrategy>("firestone");
        Register<UseSpellstoneStrategy>("spellstone");
    }
};

class WarlockTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    WarlockTriggerFactoryInternal()
    {
        Register<ShadowTranceTrigger>("shadow trance");
        Register<DemonArmorTrigger>("demon armor");
        Register<SoulLinkTrigger>("soul link");
        Register<UnendingBreathTrigger>("unending breath");
        Register<UnendingBreathOnPartyTrigger>("unending breath on party");
        Register<OutOfSoulShardsTrigger>("no soul shard");
        Register<TooManySoulShardsTrigger>("too many soul shards");
        Register<HasHealthstoneTrigger>("no healthstone");
        Register<RitualOfSoulsTrigger>("group needs healthstones");
        Register<HasFirestoneTrigger>("no firestone");
        Register<HasSpellstoneTrigger>("no spellstone");
        Register<OutOfSoulstoneTrigger>("no soulstone");
        Register<FirestoneTrigger>("firestone");
        Register<SpellstoneTrigger>("spellstone");
        Register<SoulstoneTrigger>("soulstone");
        Register<BanishTrigger>("banish");
        Register<FearTrigger>("fear");
        Register<SpellLockInterruptSpellTrigger>("spell lock");
        Register<DevourMagicPurgeTrigger>("devour magic purge");
        Register<DevourMagicCleanseTrigger>("devour magic cleanse");
        Register<BacklashTrigger>("backlash");
        Register<CorruptionTrigger>("corruption");
        Register<CorruptionOnAttackerTrigger>("corruption on attacker");
        Register<ImmolateTrigger>("immolate");
        Register<ImmolateOnAttackerTrigger>("immolate on attacker");
        Register<UnstableAfflictionTrigger>("unstable affliction");
        Register<UnstableAfflictionOnAttackerTrigger>("unstable affliction on attacker");
        Register<HauntTrigger>("haunt");
        Register<DecimationTrigger>("decimation");
        Register<LifeTapTrigger>("life tap");
        Register<LifeTapGlyphBuffTrigger>("life tap glyph buff");
        Register<MoltenCoreTrigger>("molten core");
        Register<MetamorphosisTrigger>("metamorphosis");
        Register<DemonicEmpowermentTrigger>("demonic empowerment");
        Register<ImmolationAuraActiveTrigger>("immolation aura active");
        Register<MetamorphosisNotActiveTrigger>("metamorphosis not active");
        Register<MetaMeleeEnemyTooCloseForSpellTrigger>("meta melee flee check");
        Register<CurseOfAgonyTrigger>("curse of agony");
        Register<CurseOfAgonyOnAttackerTrigger>("curse of agony on attacker");
        Register<CurseOfTheElementsTrigger>("curse of the elements");
        Register<CurseOfDoomTrigger>("curse of doom");
        Register<CurseOfExhaustionTrigger>("curse of exhaustion");
        Register<CurseOfTonguesTrigger>("curse of tongues");
        Register<CurseOfWeaknessTrigger>("curse of weakness");
        Register<WrongPetTrigger>("wrong pet");
        Register<RainOfFireChannelCheckTrigger>("rain of fire channel check");
    }
};

class WarlockAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    WarlockAiObjectContextInternal()
    {
        Register<CastFelArmorAction>("fel armor");
        Register<CastDemonArmorAction>("demon armor");
        Register<CastDemonSkinAction>("demon skin");
        Register<CastSoulLinkAction>("soul link");
        Register<CastUnendingBreathAction>("unending breath");
        Register<CastUnendingBreathOnPartyAction>("unending breath on party");
        Register<CreateSoulShardAction>("create soul shard");
        Register<DestroySoulShardAction>("destroy soul shard");
        Register<CastCreateHealthstoneAction>("create healthstone");
        Register<CastRitualOfSoulsAction>("ritual of souls");
        Register<RitualOfSoulsCommandAction>("ritual of souls command");
        Register<CastCreateFirestoneAction>("create firestone");
        Register<CastCreateSpellstoneAction>("create spellstone");
        Register<CastCreateSoulstoneAction>("create soulstone");
        RegisterNamed<UseSpellItemAction>("firestone", true);
        RegisterNamed<UseSpellItemAction>("spellstone", true);
        Register<UseSoulstoneSelfAction>("soulstone self");
        Register<UseSoulstoneMasterAction>("soulstone master");
        Register<UseSoulstoneTankAction>("soulstone tank");
        Register<UseSoulstoneHealerAction>("soulstone healer");
        Register<CastSummonVoidwalkerAction>("summon voidwalker");
        Register<CastSummonFelguardAction>("summon felguard");
        Register<CastSummonFelhunterAction>("summon felhunter");
        Register<CastSummonSuccubusAction>("summon succubus");
        Register<CastSummonImpAction>("summon imp");
        Register<CastFelDominationAction>("fel domination");
        Register<CastImmolateAction>("immolate");
        Register<CastImmolateOnAttackerAction>("immolate on attacker");
        Register<CastCorruptionAction>("corruption");
        Register<CastCorruptionOnAttackerAction>("corruption on attacker");
        Register<CastShadowBoltAction>("shadow bolt");
        Register<CastDrainSoulAction>("drain soul");
        Register<CastDrainManaAction>("drain mana");
        Register<CastDrainLifeAction>("drain life");
        Register<CastBanishOnCcAction>("banish on cc");
        Register<CastFearOnCcAction>("fear on cc");
        Register<CastSpellLockAction>("spell lock");
        Register<CastDevourMagicPurgeAction>("devour magic purge");
        Register<CastDevourMagicCleanseAction>("devour magic cleanse");
        Register<CastSeedOfCorruptionAction>("seed of corruption");
        Register<CastSeedOfCorruptionOnAttackerAction>("seed of corruption on attacker");
        Register<CastRainOfFireAction>("rain of fire");
        Register<CastHellfireAction>("hellfire");
        Register<CastShadowfuryAction>("shadowfury");
        Register<CastLifeTapAction>("life tap");
        Register<CastIncinerateAction>("incinerate");
        Register<CastConflagrateAction>("conflagrate");
        Register<CastUnstableAfflictionAction>("unstable affliction");
        Register<CastUnstableAfflictionOnAttackerAction>("unstable affliction on attacker");
        Register<CastHauntAction>("haunt");
        Register<CastDemonicEmpowermentAction>("demonic empowerment");
        Register<CastMetamorphosisAction>("metamorphosis");
        Register<CastSoulFireAction>("soul fire");
        Register<DemonChargeAction>("demon charge");
        Register<ShadowCleaveAction>("shadow cleave");
        Register<CastShadowburnAction>("shadowburn");
        Register<CastShadowflameAction>("shadowflame");
        Register<CastImmolationAuraAction>("immolation aura");
        Register<CastChaosBoltAction>("chaos bolt");
        Register<CastSoulshatterAction>("soulshatter");
        Register<CastCurseOfAgonyAction>("curse of agony");
        Register<CastCurseOfAgonyOnAttackerAction>("curse of agony on attacker");
        Register<CastCurseOfTheElementsAction>("curse of the elements");
        Register<CastCurseOfDoomAction>("curse of doom");
        Register<CastCurseOfExhaustionAction>("curse of exhaustion");
        Register<CastCurseOfTonguesAction>("curse of tongues");
        Register<CastCurseOfWeaknessAction>("curse of weakness");
    }
};

class WarlockValueContextInternal : public NamedObjectContext<UntypedValue>
{
public:
    WarlockValueContextInternal()
    {
        Register<ShouldCastRitualOfSoulsValue>("should cast ritual of souls");
    }
};

SharedNamedObjectContextList<Strategy> WarlockAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> WarlockAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> WarlockAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> WarlockAiObjectContext::sharedValueContexts;

WarlockAiObjectContext::WarlockAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void WarlockAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void WarlockAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new WarlockStrategyFactoryInternal());
    strategyContexts.Add(new WarlockCombatStrategyFactoryInternal());
    strategyContexts.Add(new WarlockPetStrategyFactoryInternal());
    strategyContexts.Add(new WarlockSoulstoneStrategyFactoryInternal());
    strategyContexts.Add(new WarlockCurseStrategyFactoryInternal());
    strategyContexts.Add(new WarlockWeaponStoneStrategyFactoryInternal());
}

void WarlockAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new WarlockAiObjectContextInternal());
}

void WarlockAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new WarlockTriggerFactoryInternal());
}

void WarlockAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
    valueContexts.Add(new WarlockValueContextInternal());
}
