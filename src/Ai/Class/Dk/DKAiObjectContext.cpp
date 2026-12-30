/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKAiObjectContext.h"
#include "BloodDKStrategy.h"
#include "DKActions.h"
#include "DKTriggers.h"
#include "DKValues.h"
#include "DeathKnightPullStrategy.h"
#include "FrostDKStrategy.h"
#include "GenericDKNonCombatStrategy.h"
#include "GenericTriggers.h"
#include "Playerbots.h"
#include "UnholyDKStrategy.h"

class DeathKnightStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DeathKnightStrategyFactoryInternal()
    {
        Register<GenericDKNonCombatStrategy>("nc");
        Register<DeathKnightPullStrategy>("pull");
        Register<FrostDKAoeStrategy>("frost aoe");
        Register<UnholyDKAoeStrategy>("unholy aoe");
    }
};

class DeathKnightCombatStrategyFactoryInternal : public NamedObjectContext<Strategy>
{
public:
    DeathKnightCombatStrategyFactoryInternal() : NamedObjectContext<Strategy>(false, true)
    {
        Register<BloodDKStrategy>("tank");
        Register<BloodDKStrategy>("blood");
        Register<FrostDKStrategy>("frost");
        Register<UnholyDKStrategy>("unholy");
    }
};

class DeathKnightTriggerFactoryInternal : public NamedObjectContext<Trigger>
{
public:
    DeathKnightTriggerFactoryInternal()
    {
        Register<BoneShieldTrigger>("bone shield");
        Register<PestilenceGlyphTrigger>("pestilence glyph");
        Register<BloodStrikeTrigger>("blood strike");
        Register<PlagueStrikeDebuffTrigger>("plague strike");
        Register<PlagueStrikeDebuffOnAttackerTrigger>("plague strike on attacker");
        Register<IcyTouchDebuffTrigger>("icy touch");
        Register<IcyTouch3sDebuffTrigger>("icy touch 3s");
        Register<TwoTriggers>("dd cd and icy touch 3s", "death and decay cooldown", "icy touch 3s");
        Register<DeathCoilTrigger>("death coil");
        Register<IcyTouchDebuffOnAttackerTrigger>("icy touch on attacker");
        Register<ImprovedIcyTalonsTrigger>("improved icy talons");
        Register<PlagueStrike3sDebuffTrigger>("plague strike 3s");
        Register<TwoTriggers>(
            "dd cd and plague strike 3s", "death and decay cooldown", "plague strike 3s");
        Register<HornOfWinterTrigger>("horn of winter");
        Register<MindFreezeInterruptSpellTrigger>("mind freeze");
        Register<MindFreezeOnEnemyHealerTrigger>("mind freeze on enemy healer");
        Register<StrangulateInterruptSpellTrigger>("strangulate");
        Register<StrangulateOnEnemyHealerTrigger>("strangulate on enemy healer");
        Register<BloodTapTrigger>("blood tap");
        Register<RaiseDeadTrigger>("raise dead");
        Register<ChainsOfIceSnareTrigger>("chains of ice");
        Register<UnbreakableArmorTrigger>("unbreakable armor");
        Register<HighBloodRuneTrigger>("high blood rune");
        Register<HighFrostRuneTrigger>("high frost rune");
        Register<HighUnholyRuneTrigger>("high unholy rune");
        Register<NoRuneTrigger>("no rune");
        Register<FreezingFogTrigger>("freezing fog");
        Register<DesolationTrigger>("no desolation");
        Register<TwoTriggers>(
            "dd cd and no desolation", "death and decay cooldown", "no desolation");
        Register<DeathAndDecayCooldownTrigger>("death and decay cooldown");
        Register<ArmyOfTheDeadTrigger>("army of the dead");
        Register<HysteriaTrigger>("hysteria");
    }
};

class DeathKnightAiObjectContextInternal : public NamedObjectContext<Action>
{
public:
    DeathKnightAiObjectContextInternal()
    {
        // Unholy
        Register<CastBoneShieldAction>("bone shield");
        Register<CastPlagueStrikeAction>("plague strike");
        Register<CastPlagueStrikeOnAttackerAction>("plague strike on attacker");
        Register<CastDeathGripAction>("death grip");
        Register<CastDeathCoilAction>("death coil");
        Register<CastDeathStrikeAction>("death strike");
        Register<CastUnholyBlightAction>("unholy blight");
        Register<CastScourgeStrikeAction>("scourge strike");
        Register<CastDeathAndDecayAction>("death and decay");
        Register<CastUnholyPresenceAction>("unholy presence");
        Register<CastRaiseDeadAction>("raise dead");
        Register<CastArmyOfTheDeadAction>("army of the dead");
        Register<CastSummonGargoyleAction>("summon gargoyle");
        Register<CastAntiMagicShellAction>("anti magic shell");
        Register<CastAntiMagicZoneAction>("anti magic zone");
        Register<CastGhoulFrenzyAction>("ghoul frenzy");
        Register<CastCorpseExplosionAction>("corpse explosion");

        // Frost
        Register<CastIcyTouchAction>("icy touch");
        Register<CastIcyTouchOnAttackerAction>("icy touch on attacker");
        Register<CastObliterateAction>("obliterate");
        Register<CastHowlingBlastAction>("howling blast");
        Register<CastFrostStrikeAction>("frost strike");
        Register<CastChainsOfIceAction>("chains of ice");
        Register<CastRuneStrikeAction>("rune strike");
        Register<CastHornOfWinterAction>("horn of winter");
        Register<CastKillingMachineAction>("killing machine");
        Register<CastFrostPresenceAction>("frost presence");
        Register<CastDeathchillAction>("deathchill");
        Register<CastIceboundFortitudeAction>("icebound fortitude");
        Register<CastMindFreezeAction>("mind freeze");
        Register<CastMindFreezeOnEnemyHealerAction>("mind freeze on enemy healer");
        Register<CastEmpowerRuneWeaponAction>("empower rune weapon");
        Register<CastHungeringColdAction>("hungering cold");
        Register<CastUnbreakableArmorAction>("unbreakable armor");
        Register<CastImprovedIcyTalonsAction>("improved icy talons");

        // blood
        Register<CastBloodStrikeAction>("blood strike");
        Register<CastBloodTapAction>("blood tap");
        Register<CastPestilenceAction>("pestilence");
        Register<CastStrangulateAction>("strangulate");
        Register<CastBloodBoilAction>("blood boil");
        Register<CastHeartStrikeAction>("heart strike");
        Register<CastMarkOfBloodAction>("mark of_blood");
        Register<CastBloodPresenceAction>("blood presence");
        Register<CastRuneTapAction>("rune tap");
        Register<CastVampiricBloodAction>("vampiric blood");
        Register<CastDeathPactAction>("death pact");
        Register<CastDeathRuneMasteryAction>("death rune_mastery");
        Register<CastHysteriaAction>("hysteria");
        Register<CastDancingRuneWeaponAction>("dancing rune weapon");
        Register<CastDarkCommandAction>("dark command");
    }
};

class DeathKnightValueContextInternal : public NamedObjectContext<UntypedValue>
{
public:
    DeathKnightValueContextInternal()
    {
        Register<HysteriaTargetGuidValue>("hysteria target guid");
        Register<HysteriaTargetValue>("hysteria target");
    }
};

SharedNamedObjectContextList<Strategy> DKAiObjectContext::sharedStrategyContexts;
SharedNamedObjectContextList<Action> DKAiObjectContext::sharedActionContexts;
SharedNamedObjectContextList<Trigger> DKAiObjectContext::sharedTriggerContexts;
SharedNamedObjectContextList<UntypedValue> DKAiObjectContext::sharedValueContexts;

DKAiObjectContext::DKAiObjectContext(PlayerbotAI* botAI)
    : AiObjectContext(botAI, sharedStrategyContexts, sharedActionContexts, sharedTriggerContexts, sharedValueContexts)
{
}

void DKAiObjectContext::BuildSharedContexts()
{
    BuildSharedStrategyContexts(sharedStrategyContexts);
    BuildSharedActionContexts(sharedActionContexts);
    BuildSharedTriggerContexts(sharedTriggerContexts);
    BuildSharedValueContexts(sharedValueContexts);
}

void DKAiObjectContext::BuildSharedStrategyContexts(SharedNamedObjectContextList<Strategy>& strategyContexts)
{
    AiObjectContext::BuildSharedStrategyContexts(strategyContexts);
    strategyContexts.Add(new DeathKnightStrategyFactoryInternal());
    strategyContexts.Add(new DeathKnightCombatStrategyFactoryInternal());
}

void DKAiObjectContext::BuildSharedActionContexts(SharedNamedObjectContextList<Action>& actionContexts)
{
    AiObjectContext::BuildSharedActionContexts(actionContexts);
    actionContexts.Add(new DeathKnightAiObjectContextInternal());
}

void DKAiObjectContext::BuildSharedTriggerContexts(SharedNamedObjectContextList<Trigger>& triggerContexts)
{
    AiObjectContext::BuildSharedTriggerContexts(triggerContexts);
    triggerContexts.Add(new DeathKnightTriggerFactoryInternal());
}

void DKAiObjectContext::BuildSharedValueContexts(SharedNamedObjectContextList<UntypedValue>& valueContexts)
{
    AiObjectContext::BuildSharedValueContexts(valueContexts);
    valueContexts.Add(new DeathKnightValueContextInternal());
}
