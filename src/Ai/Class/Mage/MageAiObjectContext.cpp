/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MageAiObjectContext.h"
#include "ArcaneMageStrategy.h"
#include "FireMageStrategy.h"
#include "FrostFireMageStrategy.h"
#include "FrostMageStrategy.h"
#include "GenericMageNonCombatStrategy.h"
#include "MageActions.h"
#include "MageTriggers.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "PullStrategy.h"

class MageStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    MageStrategyFactoryInternal()
    {
        Register<GenericMageNonCombatStrategy>("nc");
        Register<PullStrategy>("pull", "shoot");
        Register<MageAoeStrategy>("aoe");
        Register<MageCureStrategy>("cure");
        Register<MageBuffStrategy>("buff");
        Register<MageBoostStrategy>("boost");
        Register<MageCcStrategy>("cc");
        Register<FirestarterStrategy>("firestarter");
    }
};

class MageCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    MageCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<FrostMageStrategy>("frost");
        Register<FireMageStrategy>("fire");
        Register<FrostFireMageStrategy>("frostfire");
        Register<ArcaneMageStrategy>("arcane");
    }
};

class MageBuffStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    MageBuffStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<MageBuffManaStrategy>("bmana");
        Register<MageBuffDpsStrategy>("bdps");
    }
};

class MageTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    MageTriggerFactoryInternal()
    {
        Register<FireballTrigger>("fireball");
        Register<PyroblastTrigger>("pyroblast");
        Register<CombustionTrigger>("combustion");
        Register<FingersOfFrostTrigger>("fingers of frost");
        Register<BrainFreezeTrigger>("brain freeze");
        Register<IcyVeinsTrigger>("icy veins");
        Register<ColdSnapTrigger>("cold snap");
        Register<IceBarrierTrigger>("ice barrier");
        Register<ArcaneIntellectTrigger>("arcane intellect");
        Register<ArcaneIntellectOnPartyTrigger>("arcane intellect on party");
        Register<MageArmorTrigger>("mage armor");
        Register<MoltenArmorTrigger>("molten armor");
        Register<RemoveCurseTrigger>("remove curse");
        Register<PartyMemberRemoveCurseTrigger>("remove curse on party");
        Register<CounterspellInterruptSpellTrigger>("counterspell");
        Register<PolymorphTrigger>("polymorph");
        Register<SpellstealTrigger>("spellsteal");
        Register<HotStreakTrigger>("hot streak");
        Register<LivingBombTrigger>("living bomb");
        Register<LivingBombOnAttackersTrigger>("living bomb on attackers");
        Register<MissileBarrageTrigger>("missile barrage");
        Register<CounterspellEnemyHealerTrigger>("counterspell on enemy healer");
        Register<ArcanePowerTrigger>("arcane power");
        Register<PresenceOfMindTrigger>("presence of mind");
        Register<FireWardTrigger>("fire ward");
        Register<FrostWardTrigger>("frost ward");
        Register<ArcaneBlastStackTrigger>("arcane blast stack");
        Register<MirrorImageTrigger>("mirror image");
        Register<FrostNovaOnTargetTrigger>("frost nova on target");
        Register<FrostbiteOnTargetTrigger>("frostbite on target");
        Register<NoFocusMagicTrigger>("no focus magic");
        Register<FrostfireBoltTrigger>("frostfire bolt");
        Register<FirestarterTrigger>("firestarter");
        Register<ImprovedScorchTrigger>("improved scorch");
        Register<FlamestrikeNearbyTrigger>("flamestrike nearby");
        Register<FlamestrikeBlizzardTrigger>("flamestrike active and medium aoe");
        Register<ArcaneBlast4StacksAndMissileBarrageTrigger>(
            "arcane blast 4 stacks and missile barrage");
        Register<IcyVeinsCooldownTrigger>("icy veins on cd");
        Register<DeepFreezeCooldownTrigger>("deep freeze on cd");
        Register<NoManaGemTrigger>("no mana gem");
        Register<BlizzardChannelCheckTrigger>("blizzard channel check");
        Register<BlastWaveOffCdTrigger>("blast wave off cd");
        Register<BlastWaveOffCdTriggerAndMediumAoeTrigger>("blast wave off cd and medium aoe");
        Register<NoFirestarterStrategyTrigger>("no firestarter strategy");
        Register<EnemyIsCloseAndNoFirestarterStrategyTrigger>(
            "enemy is close and no firestarter strategy");
        Register<EnemyTooCloseForSpellAndNoFirestarterStrategyTrigger>(
            "enemy too close for spell and no firestarter strategy");
    }
};

class MageAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    MageAiObjectContextInternal()
    {
        Register<CastArcanePowerAction>("arcane power");
        Register<CastPresenceOfMindAction>("presence of mind");
        Register<CastFrostboltAction>("frostbolt");
        Register<CastFrostfireBoltAction>("frostfire bolt");
        Register<CastIceLanceAction>("ice lance");
        Register<CastDeepFreezeAction>("deep freeze");
        Register<CastBlizzardAction>("blizzard");
        Register<CastConeOfColdAction>("cone of cold");
        Register<CastFrostNovaAction>("frost nova");
        Register<CastArcaneIntellectAction>("arcane intellect");
        Register<CastArcaneIntellectOnPartyAction>("arcane intellect on party");
        Register<CastConjureWaterAction>("conjure water");
        Register<CastConjureFoodAction>("conjure food");
        Register<CastConjureManaGemAction>("conjure mana gem");
        Register<CastMoltenArmorAction>("molten armor");
        Register<CastMageArmorAction>("mage armor");
        Register<CastIceArmorAction>("ice armor");
        Register<CastFrostArmorAction>("frost armor");
        Register<CastFireballAction>("fireball");
        Register<CastPyroblastAction>("pyroblast");
        Register<CastFlamestrikeAction>("flamestrike");
        Register<CastFireBlastAction>("fire blast");
        Register<CastScorchAction>("scorch");
        Register<CastCounterspellAction>("counterspell");
        Register<CastRemoveCurseAction>("remove curse");
        Register<CastRemoveCurseOnPartyAction>("remove curse on party");
        Register<CastRemoveLesserCurseAction>("remove lesser curse");
        Register<CastRemoveLesserCurseOnPartyAction>("remove lesser curse on party");
        Register<CastIcyVeinsAction>("icy veins");
        Register<CastColdSnapAction>("cold snap");
        Register<CastIceBarrierAction>("ice barrier");
        Register<CastSummonWaterElementalAction>("summon water elemental");
        Register<CastCombustionAction>("combustion");
        Register<CastIceBlockAction>("ice block");
        Register<CastPolymorphAction>("polymorph");
        Register<CastSpellstealAction>("spellsteal");
        Register<CastLivingBombAction>("living bomb");
        Register<CastLivingBombOnAttackersAction>("living bomb on attackers");
        Register<CastDragonsBreathAction>("dragon's breath");
        Register<CastBlastWaveAction>("blast wave");
        Register<CastInvisibilityAction>("invisibility");
        Register<CastEvocationAction>("evocation");
        Register<CastArcaneBlastAction>("arcane blast");
        Register<CastArcaneBarrageAction>("arcane barrage");
        Register<CastArcaneMissilesAction>("arcane missiles");
        Register<CastCounterspellOnEnemyHealerAction>("counterspell on enemy healer");
        Register<CastFireWardAction>("fire ward");
        Register<CastFrostWardAction>("frost ward");
        Register<CastMirrorImageAction>("mirror image");
        Register<CastFocusMagicOnPartyAction>("focus magic on party");
        Register<CastBlinkBackAction>("blink back");
        Register<UseManaSapphireAction>("use mana sapphire");
        Register<UseManaEmeraldAction>("use mana emerald");
        Register<UseManaRubyAction>("use mana ruby");
        Register<UseManaCitrineAction>("use mana citrine");
        Register<UseManaJadeAction>("use mana jade");
        Register<UseManaAgateAction>("use mana agate");
        Register<CastManaShieldAction>("mana shield");
    }
};

SharedNamedObjectContextList<Strategy> MageAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> MageAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> MageAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> MageAiObjectContext::sharedValueContexts;

MageAiObjectContext::MageAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void MageAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void MageAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new MageStrategyFactoryInternal());
    strategyContexts.Add(new MageCombatStrategyFactoryInternal());
    strategyContexts.Add(new MageBuffStrategyFactoryInternal());
}

void MageAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new MageAiObjectContextInternal());
}

void MageAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new MageTriggerFactoryInternal());
}

void MageAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
}
