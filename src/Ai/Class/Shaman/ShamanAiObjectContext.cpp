/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ShamanAiObjectContext.h"
#include "ElementalShamanStrategy.h"
#include "EnhancementShamanStrategy.h"
#include "GenericShamanStrategy.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "RestoShamanStrategy.h"
#include "ShamanActions.h"
#include "ShamanNonCombatStrategy.h"
#include "ShamanTriggers.h"
#include "TotemsShamanStrategy.h"

class ShamanStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanStrategyFactoryInternal()
    {
        Register<ShamanNonCombatStrategy>("nc");
        Register<ShamanAoeStrategy>("aoe");
        Register<ShamanCureStrategy>("cure");
        Register<ShamanHealerDpsStrategy>("healer dps");
        Register<ShamanBoostStrategy>("boost");
    }
};

class ShamanCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<RestoShamanStrategy>("heal");
        Register<EnhancementShamanStrategy>("melee");
        Register<EnhancementShamanStrategy>("dps");
        Register<ElementalShamanStrategy>("caster");
        Register<RestoShamanStrategy>("resto");
        Register<EnhancementShamanStrategy>("enh");
        Register<ElementalShamanStrategy>("ele");
    }
};

class ShamanEarthTotemStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanEarthTotemStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<StrengthOfEarthTotemStrategy>("strength of earth");
        Register<StoneskinTotemStrategy>("stoneskin");
        Register<EarthTotemStrategy>("tremor");
        Register<EarthbindTotemStrategy>("earthbind");
    }
};

class ShamanFireTotemStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanFireTotemStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<SearingTotemStrategy>("searing");
        Register<MagmaTotemStrategy>("magma");
        Register<FlametongueTotemStrategy>("flametongue");
        Register<TotemOfWrathStrategy>("wrath");
        Register<FrostResistanceTotemStrategy>("frost resistance");
    }
};

class ShamanWaterTotemStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanWaterTotemStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<HealingStreamTotemStrategy>("healing stream");
        Register<ManaSpringTotemStrategy>("mana spring");
        Register<CleansingTotemStrategy>("cleansing");
        Register<FireResistanceTotemStrategy>("fire resistance");
    }
};

class ShamanAirTotemStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    ShamanAirTotemStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<WrathOfAirTotemStrategy>("wrath of air");
        Register<WindfuryTotemStrategy>("windfury");
        Register<NatureResistanceTotemStrategy>("nature resistance");
        Register<GroundingTotemStrategy>("grounding");
    }
};

class ShamanATriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    ShamanATriggerFactoryInternal()
    {
        Register<WindShearInterruptSpellTrigger>("wind shear");
        Register<PurgeTrigger>("purge");
        Register<MainHandWeaponNoImbueTrigger>("main hand weapon no imbue");
        Register<OffHandWeaponNoImbueTrigger>("off hand weapon no imbue");
        Register<WaterShieldTrigger>("water shield");
        Register<LightningShieldTrigger>("lightning shield");
        Register<WaterBreathingTrigger>("water breathing");
        Register<WaterWalkingTrigger>("water walking");
        Register<WaterBreathingOnPartyTrigger>("water breathing on party");
        Register<WaterWalkingOnPartyTrigger>("water walking on party");
        Register<CleanseSpiritPoisonTrigger>("cleanse spirit poison");
        Register<CleanseSpiritCurseTrigger>("cleanse spirit curse");
        Register<CleanseSpiritDiseaseTrigger>("cleanse spirit disease");
        Register<PartyMemberCleanseSpiritPoisonTrigger>("party member cleanse spirit poison");
        Register<PartyMemberCleanseSpiritCurseTrigger>("party member cleanse spirit curse");
        Register<PartyMemberCleanseSpiritDiseaseTrigger>("party member cleanse spirit disease");
        Register<ShockTrigger>("shock");
        Register<FrostShockSnareTrigger>("frost shock snare");
        Register<HeroismTrigger>("heroism");
        Register<BloodlustTrigger>("bloodlust");
        Register<ElementalMasteryTrigger>("elemental mastery");
        Register<WindShearInterruptEnemyHealerSpellTrigger>("wind shear on enemy healer");
        Register<EarthShieldOnMainTankTrigger>("earth shield on main tank");
        Register<MaelstromWeaponTrigger>("maelstrom weapon 3", 3);
        Register<MaelstromWeaponTrigger>("maelstrom weapon 4", 4);
        Register<MaelstromWeaponTrigger>("maelstrom weapon 5", 5);
        Register<FlameShockTrigger>("flame shock");
        Register<FireElementalTotemTrigger>("fire elemental totem");
        Register<EarthShockExecuteTrigger>("earth shock execute");
        Register<SpiritWalkTrigger>("spirit walk ready");
        Register<ChainLightningNoCdTrigger>("chain lightning no cd");
        Register<CallOfTheElementsAndEnemyWithinMeleeTrigger>(
            "call of the elements and enemy within melee");
        Register<MaelstromWeapon5AndMediumAoeTrigger>("maelstrom weapon 5 and medium aoe");
        Register<MaelstromWeapon4AndMediumAoeTrigger>("maelstrom weapon 4 and medium aoe");
        Register<CallOfTheElementsTrigger>("call of the elements");
        Register<TotemicRecallTrigger>("totemic recall");
        Register<NoEarthTotemTrigger>("no earth totem");
        Register<NoFireTotemTrigger>("no fire totem");
        Register<NoWaterTotemTrigger>("no water totem");
        Register<NoAirTotemTrigger>("no air totem");
        RegisterNamed<AssignedTotemTrigger>("tremor totem duty", SUMMON_SLOT_TOTEM_EARTH, true);
        RegisterNamed<AssignedTotemTrigger>("other earth totem", SUMMON_SLOT_TOTEM_EARTH);
        RegisterNamed<AssignedTotemTrigger>("other water totem", SUMMON_SLOT_TOTEM_WATER);
        RegisterNamed<AssignedTotemTrigger>("other air totem", SUMMON_SLOT_TOTEM_AIR);
        Register<SetStrengthOfEarthTotemTrigger>("set strength of earth totem");
        Register<SetStoneskinTotemTrigger>("set stoneskin totem");
        Register<SetTremorTotemTrigger>("set tremor totem");
        Register<SetEarthbindTotemTrigger>("set earthbind totem");
        Register<SetSearingTotemTrigger>("set searing totem");
        Register<SetMagmaTotemTrigger>("set magma totem");
        Register<SetFlametongueTotemTrigger>("set flametongue totem");
        Register<SetTotemOfWrathTrigger>("set totem of wrath");
        Register<SetFrostResistanceTotemTrigger>("set frost resistance totem");
        Register<SetHealingStreamTotemTrigger>("set healing stream totem");
        Register<SetManaSpringTotemTrigger>("set mana spring totem");
        Register<SetCleansingTotemTrigger>("set cleansing totem");
        Register<SetFireResistanceTotemTrigger>("set fire resistance totem");
        Register<SetWrathOfAirTotemTrigger>("set wrath of air totem");
        Register<SetWindfuryTotemTrigger>("set windfury totem");
        Register<SetNatureResistanceTotemTrigger>("set nature resistance totem");
        Register<SetGroundingTotemTrigger>("set grounding totem");
    }
};

class ShamanAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    ShamanAiObjectContextInternal()
    {
        Register<CastWaterShieldAction>("water shield");
        Register<CastLightningShieldAction>("lightning shield");
        Register<CastWindShearAction>("wind shear");
        Register<CastWindShearOnEnemyHealerAction>("wind shear on enemy healer");
        Register<CastRockbiterWeaponMainHandAction>("rockbiter weapon main hand");
        Register<CastFlametongueWeaponMainHandAction>("flametongue weapon main hand");
        Register<CastFlametongueWeaponOffHandAction>("flametongue weapon off hand");
        Register<CastWindfuryWeaponMainHandAction>("windfury weapon main hand");
        Register<CastEarthlivingWeaponMainHandAction>("earthliving weapon main hand");
        Register<CastPurgeAction>("purge");
        Register<CastHealingWaveAction>("healing wave");
        Register<CastLesserHealingWaveAction>("lesser healing wave");
        Register<CastHealingWaveOnPartyAction>("healing wave on party");
        Register<CastLesserHealingWaveOnPartyAction>("lesser healing wave on party");
        Register<CastEarthShieldAction>("earth shield");
        Register<CastEarthShieldOnPartyAction>("earth shield on party");
        Register<CastChainHealAction>("chain heal on party");
        Register<CastRiptideAction>("riptide");
        Register<CastRiptideOnPartyAction>("riptide on party");
        Register<CastStormstrikeAction>("stormstrike");
        Register<CastLavaLashAction>("lava lash");
        Register<CastFireNovaAction>("fire nova");
        Register<CastAncestralSpiritAction>("ancestral spirit");
        Register<CastWaterWalkingAction>("water walking");
        Register<CastWaterBreathingAction>("water breathing");
        Register<CastWaterWalkingOnPartyAction>("water walking on party");
        Register<CastWaterBreathingOnPartyAction>("water breathing on party");
        Register<CastCleanseSpiritAction>("cleanse spirit");
        Register<CastCleanseSpiritPoisonOnPartyAction>("cleanse spirit poison on party");
        Register<CastCleanseSpiritDiseaseOnPartyAction>("cleanse spirit disease on party");
        Register<CastCleanseSpiritCurseOnPartyAction>("cleanse spirit curse on party");
        Register<CastFlameShockAction>("flame shock");
        Register<CastEarthShockAction>("earth shock");
        Register<CastFrostShockAction>("frost shock");
        Register<CastChainLightningAction>("chain lightning");
        Register<CastLightningBoltAction>("lightning bolt");
        Register<CastThunderstormAction>("thunderstorm");
        Register<CastHeroismAction>("heroism");
        Register<CastBloodlustAction>("bloodlust");
        Register<CastElementalMasteryAction>("elemental mastery");
        Register<CastCureToxinsActionSham>("cure toxins");
        Register<CastCureToxinsPoisonOnPartyActionSham>("cure toxins poison on party");
        Register<CastCureToxinsDiseaseOnPartyActionSham>("cure toxins disease on party");
        Register<CastLavaBurstAction>("lava burst");
        Register<CastEarthShieldOnMainTankAction>("earth shield on main tank");
        Register<CastShamanisticRageAction>("shamanistic rage");
        Register<CastFeralSpiritAction>("feral spirit");
        Register<CastSpiritWalkAction>("spirit walk");
        Register<CastCallOfTheElementsAction>("call of the elements");
        Register<CastTotemicRecallAction>("totemic recall");
        Register<CastStrengthOfEarthTotemAction>("strength of earth totem");
        Register<CastStoneskinTotemAction>("stoneskin totem");
        Register<CastTremorTotemAction>("tremor totem");
        Register<CastEarthbindTotemAction>("earthbind totem");
        Register<CastStoneclawTotemAction>("stoneclaw totem");
        Register<CastSearingTotemAction>("searing totem");
        Register<CastMagmaTotemAction>("magma totem");
        Register<CastFlametongueTotemAction>("flametongue totem");
        Register<CastTotemOfWrathAction>("totem of wrath");
        Register<CastFrostResistanceTotemAction>("frost resistance totem");
        Register<CastFireElementalTotemAction>("fire elemental totem");
        Register<CastFireElementalTotemMeleeAction>("fire elemental totem melee");
        Register<CastHealingStreamTotemAction>("healing stream totem");
        Register<CastManaSpringTotemAction>("mana spring totem");
        Register<CastCleansingTotemAction>("cleansing totem");
        Register<CastManaTideTotemAction>("mana tide totem");
        Register<CastFireResistanceTotemAction>("fire resistance totem");
        Register<CastWrathOfAirTotemAction>("wrath of air totem");
        Register<CastWindfuryTotemAction>("windfury totem");
        Register<CastNatureResistanceTotemAction>("nature resistance totem");
        Register<SetStrengthOfEarthTotemAction>("set strength of earth totem");
        Register<SetStoneskinTotemAction>("set stoneskin totem");
        Register<SetTremorTotemAction>("set tremor totem");
        Register<SetEarthbindTotemAction>("set earthbind totem");
        Register<SetSearingTotemAction>("set searing totem");
        Register<SetMagmaTotemAction>("set magma totem");
        Register<SetFlametongueTotemAction>("set flametongue totem");
        Register<SetTotemOfWrathAction>("set totem of wrath");
        Register<SetFrostResistanceTotemAction>("set frost resistance totem");
        Register<SetHealingStreamTotemAction>("set healing stream totem");
        Register<SetManaSpringTotemAction>("set mana spring totem");
        Register<SetCleansingTotemAction>("set cleansing totem");
        Register<SetFireResistanceTotemAction>("set fire resistance totem");
        Register<SetWrathOfAirTotemAction>("set wrath of air totem");
        Register<SetWindfuryTotemAction>("set windfury totem");
        Register<SetNatureResistanceTotemAction>("set nature resistance totem");
        Register<SetGroundingTotemAction>("set grounding totem");
    }
};

class ShamanValueContextInternal : public NamedObjectContext<UntypedValue>
{
public:
    ShamanValueContextInternal() { Register<AssignedTotemValue>("assigned totem"); }
};

SharedNamedObjectContextList<Strategy> ShamanAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> ShamanAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> ShamanAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> ShamanAiObjectContext::sharedValueContexts;

ShamanAiObjectContext::ShamanAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void ShamanAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void ShamanAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new ShamanStrategyFactoryInternal());
    strategyContexts.Add(new ShamanCombatStrategyFactoryInternal());
    strategyContexts.Add(new ShamanEarthTotemStrategyFactoryInternal());
    strategyContexts.Add(new ShamanFireTotemStrategyFactoryInternal());
    strategyContexts.Add(new ShamanWaterTotemStrategyFactoryInternal());
    strategyContexts.Add(new ShamanAirTotemStrategyFactoryInternal());
}

void ShamanAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new ShamanAiObjectContextInternal());
}

void ShamanAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new ShamanATriggerFactoryInternal());
}

void ShamanAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
    valueContexts.Add(new ShamanValueContextInternal());
}
