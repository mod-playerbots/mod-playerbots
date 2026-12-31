/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KaraMultipliers.h"
#include "AttackAction.h"
#include "ChooseTargetActions.h"
#include "DKActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "HunterActions.h"
#include "KaraActions.h"
#include "KaraHelpers.h"
#include "MageActions.h"
#include "PaladinActions.h"
#include "PetsAction.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "RogueFinishingActions.h"
#include "ShamanActions.h"
#include "ThreatHelpers.h"
#include "UseItemAction.h"
#include "WarlockActions.h"
#include "WarriorActions.h"
#include "WipeAction.h"
#include <array>
#include <cmath>

using namespace KaraHelpers;
using namespace EncounterHelpers;

// Shared

namespace
{

// How far from its target a standard reach action stops, edge to edge. The actions don't expose
// their range.
float GetReachActionRange(PlayerbotAI* botAI, Action* action)
{
    if (dynamic_cast<ReachMeleeAction*>(action))
        return sPlayerbotAIConfig.MeleeDistance;

    return botAI->GetRange(
        dynamic_cast<ReachPartyMemberToHealAction*>(action) ? "heal" : "spell");
}

} // end anonymous namespace (Shared)

float KarazhanKeepTremorTotemMultiplier::GetValue(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    // The totem bar has to keep Tremor Totem too, because Call of the Elements drops what it holds.
    if (!dynamic_cast<CastStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<SetStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<CastStoneskinTotemAction*>(action) &&
        !dynamic_cast<SetStoneskinTotemAction*>(action) &&
        !dynamic_cast<CastStoneclawTotemAction*>(action) &&
        !dynamic_cast<CastEarthbindTotemAction*>(action) &&
        !dynamic_cast<SetEarthbindTotemAction*>(action))
    {
        return 1.0f;
    }

    return IsKarazhanFearCasterActive(bot) ? 0.0f : 1.0f;
}

float KarazhanDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    bool const isBloodlust = bot->getClass() == CLASS_SHAMAN &&
        (dynamic_cast<CastBloodlustAction*>(action) || dynamic_cast<CastHeroismAction*>(action));

    std::optional<uint32> const bossId = GetBossInProgress(bot, MAP_KARAZHAN);
    if (!bossId)
        return 1.0f;

    KaraBosses const bossInProgress = static_cast<KaraBosses>(*bossId);
    Unit* boss = nullptr;
    switch (bossInProgress)
    {
        case KaraBosses::DATA_NIGHTBANE:
        {
            boss = GetKaraBoss(bot, KaraBosses::DATA_NIGHTBANE);
            if (IsNightbaneDpsHeld(bot, boss))
                return 0.0f;
            break;
        }
        case KaraBosses::DATA_NETHERSPITE:
        {
            boss = GetKaraBoss(bot, KaraBosses::DATA_NETHERSPITE);
            if (IsBanishPhase(boss))
                return 0.0f;
            break;
        }
        case KaraBosses::DATA_MALCHEZAAR:
        {
            constexpr float finalPhaseHealthPct = 30.0f;
            boss = GetKaraBoss(bot, KaraBosses::DATA_MALCHEZAAR);
            if (boss && isBloodlust)
                return boss->GetHealthPct() > finalPhaseHealthPct ? 0.0f : 1.0f;
            break;
        }
        case KaraBosses::DATA_CURATOR:
        {
            boss = GetKaraBoss(bot, KaraBosses::DATA_CURATOR);
            // Evocation triples the damage that he takes, and a bot can use only one potion per fight.
            if (boss && (isBloodlust || dynamic_cast<UseOffensivePotion*>(action)))
                return !boss->HasAura(Id(KaraSpells::SPELL_CURATOR_EVOCATION)) ? 0.0f : 1.0f;
            break;
        }
        case KaraBosses::DATA_OPERA_PERFORMANCE:
        {
            static constexpr std::array operaLeads = {
                "the big bad wolf",
                "dorothee",
                "romulo",
                "julianne",
            };
            for (char const* name : operaLeads)
            {
                boss = GetOperaActor(bot, name);
                if (boss)
                    break;
            }

            // In the Wizard of Oz, only Dorothee's HP is used for the hold. After she dies, there's
            // no hold for the other actors or the Crone.
            static constexpr std::array ozActors = { "roar", "strawman", "tinhead", "the crone" };
            for (char const* name : ozActors)
            {
                if (!boss && FindThreatTarget(bot, name))
                    return 1.0f;
            }
            break;
        }
        case KaraBosses::DATA_ATTUMEN:
        {
            boss = FindThreatTarget(bot, "midnight");
            break;
        }
        case KaraBosses::DATA_MOROES:
        case KaraBosses::DATA_MAIDEN:
        case KaraBosses::DATA_TERESTIAN:
        case KaraBosses::DATA_ARAN:
        {
            boss = GetKaraBoss(bot, bossInProgress);
            break;
        }
        default: // Exempt Chess, if it were to set IN_PROGRESS in AC (it currently never does).
            return 1.0f;
    }

    // Hold cooldowns until the boss is at 95% HP. Also hold if the boss is not on the bot's threat
    // list, which likely means the bot was just resurrected.
    return !boss || boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

float KarazhanDisableCombatFormationMoveMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    return dynamic_cast<SetBehindTargetAction*>(action) ? 1.0f : 0.0f;
}

// Trash (Mana Warps)

// Block all stuns used by the stun action for as long as a Mana Warp is among the attackers. Some
// of these stuns are not currently part of standard rotations but are included anyway in case they
// are eventually added to class strategies.
float ManaWarpSaveStunsMultiplier::GetValue(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT || !IsNearManaWarpPacks(bot))
        return 1.0f;

    bool isStun = false;
    switch (bot->getClass())
    {
        case CLASS_DRUID:
        {
            isStun = dynamic_cast<CastBashAction*>(action) ||
                dynamic_cast<CastBashOnEnemyHealerAction*>(action) ||
                dynamic_cast<CastMaimAction*>(action);
            break;
        }
        case CLASS_PALADIN:
        {
            isStun = dynamic_cast<CastHammerOfJusticeAction*>(action) ||
                dynamic_cast<CastHammerOfJusticeOnEnemyHealerAction*>(action) ||
                dynamic_cast<CastHammerOfJusticeSnareAction*>(action);
            break;
        }
        case CLASS_ROGUE:
        {
            isStun = dynamic_cast<CastKidneyShotAction*>(action);
            break;
        }
        case CLASS_WARLOCK:
        {
            isStun = dynamic_cast<CastShadowfuryAction*>(action);
            break;
        }
        case CLASS_WARRIOR:
        {
            isStun = dynamic_cast<CastConcussionBlowAction*>(action) ||
                dynamic_cast<CastShockwaveAction*>(action) ||
                dynamic_cast<CastShockwaveSnareAction*>(action);
            break;
        }
        default:
            break;
    }

    if (!isStun && (bot->getRace() != RACE_TAUREN || !dynamic_cast<CastWarStompAction*>(action)))
        return 1.0f;

    uint32 const manaWarpEntry = Id(KaraNpcs::NPC_MANA_WARP);
    for (ObjectGuid const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() == manaWarpEntry)
            return 0.0f;
    }

    return 1.0f;
}

// Attumen the Huntsman

float AttumenTheHuntsmanFocusMidnightMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    // Include Blade Flurry because it's also used as a pure DPS cooldown, not just for AoE, so the
    // target exclusion doesn't cover it entirely. Save it for phase 2.
    if (!dynamic_cast<DpsAssistAction*>(action) && !dynamic_cast<TankAssistAction*>(action) &&
        !(bot->getClass() == CLASS_ROGUE && dynamic_cast<CastBladeFlurryAction*>(action)))
    {
        return 1.0f;
    }

    // Mounted Attumen is the only valid target in phase 2, so standard targeting is fine.
    Unit* midnight = FindThreatTarget(bot, "midnight");
    return midnight && !IsAttumenMounted(midnight) ? 0.0f : 1.0f;
}

float AttumenTheHuntsmanStayStackedMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<AttumenTheHuntsmanStackBehindAction*>(action))
    {
        return 1.0f;
    }

    if (!dynamic_cast<MovementAction*>(action) && !IsBlinkOrDisengage(bot, action))
        return 1.0f;

    Unit* midnight = FindThreatTarget(bot, "midnight");
    if (!midnight || !IsAttumenMounted(midnight))
        return 1.0f;

    Unit* attumen = GetMountedAttumen(bot);
    if (attumen && attumen->GetVictim() == bot)
        return 1.0f;

    return PlayerbotAI::IsTank(bot) && PlayerbotAI::IsMainTank(bot) ? 1.0f : 0.0f;
}

float AttumenTheHuntsmanHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) || dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    return IsAttumenDpsHeld(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Maiden of Virtue

float MaidenOfVirtueKeepGroundingTotemMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    // The totem bar has to keep Grounding Totem too, because Call of the Elements drops what it
    // holds.
    return dynamic_cast<CastWrathOfAirTotemAction*>(action) ||
        dynamic_cast<SetWrathOfAirTotemAction*>(action) ||
        dynamic_cast<CastNatureResistanceTotemAction*>(action) ||
        dynamic_cast<SetNatureResistanceTotemAction*>(action) ||
        dynamic_cast<CastWindfuryTotemAction*>(action) ||
        dynamic_cast<SetWindfuryTotemAction*>(action) ? 0.0f : 1.0f;
}

// The Big Bad Wolf

// Feign Death must be held through the entire 20s chase sequence to keep the boss away. Moving,
// turning, or casting ends Feign Death, so a feigning Hood does nothing until Hood ends.
float BigBadWolfRedHoodHunterStayDownMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER || !bot->HasAura(Id(KaraSpells::SPELL_FEIGN_DEATH)))
        return 1.0f;

    if (!IsLittleRedRidingHood(bot))
        return 1.0f;

    return dynamic_cast<WipeAction*>(action) ? 1.0f : 0.0f;
}

// The Curator

float TheCuratorDisableTankAssistMultiplier::GetValueInEncounter(Action* action)
{
    return botAI->GetState() == BOT_STATE_COMBAT &&
        dynamic_cast<TankAssistAction*>(action) ? 0.0f : 1.0f;
}

// Terestian Illhoof

float TerestianIllhoofDisableDotsOnFiendishImpsMultiplier::GetValueInEncounter(Action* action)
{
    // This includes the DoTs that bots put on attackers other than their current target.
    if (!dynamic_cast<CastDebuffSpellAction*>(action))
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && target->GetEntry() == Id(KaraNpcs::NPC_FIENDISH_IMP) ? 0.0f : 1.0f;
}

// Shade of Aran

float ShadeOfAranArcaneExplosionDisableMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !IsKillingSpree(bot, action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<ShadeOfAranRunAwayFromArcaneExplosionAction*>(action))
    {
        return 1.0f;
    }

    Unit* aran = GetEncounterBoss();
    return aran && IsAranCastingArcaneExplosion(aran) ? 0.0f : 1.0f;
}

float ShadeOfAranDisableReactiveMovementMultiplier::GetValueInEncounter(Action* action)
{
    // Don't add the typical carve-out for set behind. Aran faces a random player with each cast.
    return dynamic_cast<CombatFormationMoveAction*>(action) ||
        dynamic_cast<AvoidAoeAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsBlinkOrDisengage(bot, action) ? 0.0f : 1.0f;
}

// I will not move when Flame Wreath is cast or the raid blows up.
float ShadeOfAranFlameWreathDisableMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !IsKillingSpree(bot, action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<ShadeOfAranStopMovingAction*>(action))
    {
        return 1.0f;
    }

    // Do not check for Aran here. A bot that does not find Aran (most likely due to being battle
    // rezzed between the 5s zone combat pulses) still needs to stop moving for Flame Wreath.
    Unit* aran = GetEncounterBoss();
    if (!IsFlameWreathInProgress(botAI, aran))
        return 1.0f;

    if (!dynamic_cast<ReachTargetAction*>(action))
        return 0.0f;

    // Check the action's own target because the bot could be moving to somebody else, such as a
    // healer moving to attack Aran.
    return CanReachTargetDuringFlameWreath(
        botAI, aran, action->GetTarget(), GetReachActionRange(botAI, action)) ? 1.0f : 0.0f;
}

namespace
{

// Hammer of Justice and Bash are left out because they're stuns, and Aran is immune to stuns.
bool IsAranInterruptAction(Player* bot, Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            return dynamic_cast<CastMindFreezeAction*>(action) ||
                dynamic_cast<CastMindFreezeOnEnemyHealerAction*>(action) ||
                dynamic_cast<CastStrangulateAction*>(action);
        case CLASS_HUNTER:
            return dynamic_cast<CastSilencingShotAction*>(action);
        case CLASS_MAGE:
            return dynamic_cast<CastCounterspellAction*>(action) ||
                dynamic_cast<CastCounterspellOnEnemyHealerAction*>(action);
        case CLASS_PRIEST:
            return dynamic_cast<CastSilenceAction*>(action) ||
                dynamic_cast<CastSilenceOnEnemyHealerAction*>(action);
        case CLASS_ROGUE:
            return dynamic_cast<CastKickAction*>(action) ||
                dynamic_cast<CastKickOnEnemyHealerAction*>(action);
        case CLASS_SHAMAN:
            return dynamic_cast<CastWindShearAction*>(action) ||
                dynamic_cast<CastWindShearOnEnemyHealerAction*>(action);
        case CLASS_WARLOCK:
            return dynamic_cast<CastSpellLockAction*>(action);
        case CLASS_WARRIOR:
            return dynamic_cast<CastPummelAction*>(action) ||
                dynamic_cast<CastPummelOnEnemyHealerAction*>(action) ||
                dynamic_cast<CastShieldBashAction*>(action) ||
                dynamic_cast<CastShieldBashOnEnemyHealerAction*>(action);
        default:
            return false;
    }
}

} // end anonymous namespace (Shade of Aran)

// Fireball and Frostbolt are interrupted late in the cast to waste as much of Aran's time as
// possible. This also saves his mana because he doesn't spend it until the cast finishes. If he
// runs low, he casts Mass Polymorph and then Pyroblasts the whole raid. Arcane Missiles is never
// interrupted because it spends his mana and starts doing damage as soon as he starts channeling.
float ShadeOfAranDelayInterruptsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsAranInterruptAction(bot, action))
        return 1.0f;

    Unit* aran = GetEncounterBoss();
    if (!aran || action->GetTarget() != aran)
        return 1.0f;

    if (aran->FindCurrentSpellBySpellId(Id(KaraSpells::SPELL_ARAN_ARCANE_MISSILES)))
        return 0.0f;

    for (KaraSpells const spell :
         { KaraSpells::SPELL_ARAN_FIREBALL, KaraSpells::SPELL_ARAN_FROSTBOLT })
    {
        if (Spell* cast = aran->FindCurrentSpellBySpellId(Id(spell)))
            return cast->GetCastTimeRemaining() > ARAN_INTERRUPT_CAST_REMAINING_MS ? 0.0f : 1.0f;
    }

    return 1.0f;
}

// Netherspite

namespace
{

// Where a standard reach or charge toward the target ends. The actions don't expose that position,
// and the void zone hold needs it before they run.
Position GetNetherspiteReachEndPosition(PlayerbotAI* botAI, Action* action, Unit& target)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() == CLASS_DRUID && dynamic_cast<CastFeralChargeCatAction*>(action))
    {
        float const landingDistance =
            FERAL_CHARGE_CAT_LANDING_DISTANCE + target.GetFloatValue(UNIT_FIELD_BOUNDINGRADIUS);
        return Position(
            target.GetPositionX() - std::cos(target.GetOrientation()) * landingDistance,
            target.GetPositionY() - std::sin(target.GetOrientation()) * landingDistance);
    }

    // Other charges stop at the target's combat reach. Reaches stop farther out, at the action's
    // range plus both combat reaches.
    float stopDistance = target.GetCombatReach();
    if (dynamic_cast<ReachTargetAction*>(action))
        stopDistance += bot->GetCombatReach() + GetReachActionRange(botAI, action);

    float const distance = bot->GetExactDist2d(target);
    if (distance <= stopDistance)
        return bot->GetPosition();

    float const fraction = stopDistance / distance;
    return Position(
        target.GetPositionX() + (bot->GetPositionX() - target.GetPositionX()) * fraction,
        target.GetPositionY() + (bot->GetPositionY() - target.GetPositionY()) * fraction);
}

} // end anonymous namespace (Netherspite)

// Positioning in and around the beams decides the outcome of the fight, and a tight formation is
// kept during the banish phase, so reactive and unpredictable movement is blocked.
float NetherspiteDisableReactiveMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isReactiveMovement =
        dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<AvoidAoeAction*>(action) ||
        dynamic_cast<FleeAction*>(action) || dynamic_cast<FollowAction*>(action);
    if (isReactiveMovement || IsKillingSpree(bot, action) || IsBlinkOrDisengage(bot, action))
        return 0.0f;

    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    KaraInstanceState const* state = FindKaraState(bot->GetInstanceId());
    if (!state || state->netherspiteBeams[Id(NetherspiteBeam::Red)].blocker == bot->GetGUID())
        return 1.0f;

    // Active blue and green blockers and those up next are blocked from reaching targets. Their
    // primary purpose is to keep blocking (or remain ready to block) a beam, so they need to
    // maintain their position along the beam while also staying alive (i.e., out of void zones),
    // which means the ability to DPS or heal might have to be sacrificed at times. The red blocker
    // does not have this constraint since it does not avoid void zones.
    if (IsNetherspiteBlockerOrNext(*state, bot->GetGUID()))
        return 0.0f;

    // Other bots' reach and charge are blocked if they would go through a void zone, since the
    // standard actions don't avoid them.
    Unit* target = action->GetTarget();
    if (!target)
        return 1.0f;

    // A void zone past where the move stops, between that point and the target, doesn't count.
    Position const end = GetNetherspiteReachEndPosition(botAI, action, *target);
    return CrossesVoidZone(*state, bot->GetPosition(), end) ? 0.0f : 1.0f;
}

float NetherspiteHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) || dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    Unit* netherspite = GetEncounterBoss();
    if (!netherspite || !IsNetherspiteDpsHeld(bot, netherspite))
        return 1.0f;

    return GetDpsHoldValue(bot, action);
}

// Prince Malchezaar

float PrinceMalchezaarDisableReactiveMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<AvoidAoeAction*>(action) && !dynamic_cast<FleeAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action))
    {
        return 1.0f;
    }

    if (!dynamic_cast<SetBehindTargetAction*>(action))
        return 0.0f;

    Unit* malchezaar = GetEncounterBoss();
    if (!malchezaar)
        return 1.0f;

    return IsClearOfInfernals(*malchezaar, GetLandedInfernals(bot), MALCHEZAAR_MELEE_CLEARANCE) ?
        1.0f : 0.0f;
}

float PrinceMalchezaarEnfeebledBotFocusOnEscapeMultiplier::GetValueInEncounter(Action* action)
{
    // Enfeeble's aura ends before Malchezaar's boss AI restores the player's health. Players update
    // every world tick, but dungeon creatures only about every third tick, and after players within
    // the same tick. So a bot can drop Enfeeble but still have 1 HP, and an aura check alone would
    // end the hold too early. Of course, this has the side effect of enforcing the hold in the
    // unlikely event that a bot legitimately has 1 HP.
    if (!bot->HasAura(Id(KaraSpells::SPELL_ENFEEBLE)) && bot->GetHealth() > 1)
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<PrinceMalchezaarEnfeebledBotRunToSafetyAction*>(action))
    {
        return 1.0f;
    }

    // Hold all movement other than the run to safety.
    if (dynamic_cast<MovementAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action) || IsBlinkOrDisengage(bot, action) ||
        IsKillingSpree(bot, action))
    {
        return 0.0f;
    }

    // Hold cooldowns meant for low health survival because Malchezaar restores the bot's health
    // after Enfeeble ends.
    bool isHeld = false;
    switch (bot->getClass())
    {
        case CLASS_MAGE:
        {
            isHeld = dynamic_cast<CastIceBlockAction*>(action) ||
                dynamic_cast<CastManaShieldAction*>(action);
            break;
        }
        case CLASS_PALADIN:
        {
            isHeld = dynamic_cast<CastDivineShieldAction*>(action) ||
                dynamic_cast<CastDivineProtectionAction*>(action) ||
                dynamic_cast<CastLayOnHandsAction*>(action);
            break;
        }
        case CLASS_ROGUE:
        {
            isHeld = dynamic_cast<CastCloakOfShadowsAction*>(action) ||
                dynamic_cast<CastEvasionAction*>(action);
            break;
        }
        case CLASS_SHAMAN:
        {
            isHeld = dynamic_cast<CastShamanisticRageAction*>(action);
            break;
        }
        case CLASS_PRIEST:
        {
            isHeld = dynamic_cast<CastBindingHealAction*>(action) ||
                dynamic_cast<CastDesperatePrayerAction*>(action) ||
                dynamic_cast<CastPainSuppressionAction*>(action) ||
                dynamic_cast<CastDispersionAction*>(action);
            break;
        }
        case CLASS_WARRIOR:
        {
            isHeld = dynamic_cast<CastEnragedRegenerationAction*>(action) ||
                dynamic_cast<CastLastStandAction*>(action) ||
                dynamic_cast<CastShieldWallAction*>(action);
            break;
        }
        case CLASS_DRUID:
        {
            isHeld = dynamic_cast<CastSurvivalInstinctsAction*>(action) ||
                dynamic_cast<CastFrenziedRegenerationAction*>(action);
            break;
        }
        case CLASS_HUNTER:
        {
            isHeld = dynamic_cast<CastDeterrenceAction*>(action);
            break;
        }
        case CLASS_DEATH_KNIGHT:
        {
            isHeld = dynamic_cast<CastIceboundFortitudeAction*>(action) ||
                dynamic_cast<CastRuneTapAction*>(action) ||
                dynamic_cast<CastVampiricBloodAction*>(action) ||
                dynamic_cast<CastDeathStrikeAction*>(action) ||
                dynamic_cast<CastDeathPactAction*>(action);
            break;
        }
        default:
            break;
    }

    return isHeld || dynamic_cast<UseItemAction*>(action) ? 0.0f : 1.0f;
}

float PrinceMalchezaarDisableHealingOnEnfeebledMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    // Enfeeble makes healing useless but not absorbs.
    if (dynamic_cast<CastPowerWordShieldOnPartyAction*>(action) ||
        dynamic_cast<CastPowerWordShieldOnNotFullAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && target->HasAura(Id(KaraSpells::SPELL_ENFEEBLE)) ? 0.0f : 1.0f;
}

// Nightbane

// A bespoke multiplier to manage pet issues with Nightbane (see NightbaneSetPetStanceAction).
float NightbaneDelaySummonsAndPetAttacksMultiplier::GetValueInEncounter(Action* action)
{
    bool isFireElementalTotem = false;
    bool isSummon = false;
    switch (bot->getClass())
    {
        case CLASS_SHAMAN:
        {
            isFireElementalTotem = dynamic_cast<CastFireElementalTotemAction*>(action) ||
                dynamic_cast<CastFireElementalTotemMeleeAction*>(action);
            isSummon = isFireElementalTotem || dynamic_cast<CastFeralSpiritAction*>(action);
            break;
        }
        case CLASS_PRIEST:
            isSummon = dynamic_cast<CastShadowfiendAction*>(action);
            break;
        case CLASS_MAGE:
            isSummon = dynamic_cast<CastSummonWaterElementalAction*>(action);
            break;
        case CLASS_DRUID:
            isSummon = dynamic_cast<CastForceOfNatureAction*>(action);
            break;
        default:
            break;
    }

    if (!isSummon && !dynamic_cast<PetAttackAction*>(action))
        return 1.0f;

    Unit* nightbane = GetEncounterBoss();
    if (!nightbane)
        return 1.0f;

    if (!isSummon)
        return IsNightbaneFlying(nightbane) ? 0.0f : 1.0f;

    if (IsNightbaneDpsHeld(bot, nightbane))
        return 0.0f;

    // Unlike the other summons, the Fire Elemental is controlled by its totem, so the shaman can't
    // call it back. It has to wait for the final ground phase.
    return (!isFireElementalTotem ||
        nightbane->GetHealthPct() <= NIGHTBANE_FINAL_PHASE_HEALTH_PCT) ? 1.0f : 0.0f;
}

float NightbaneHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    bool const isDropTarget = dynamic_cast<DropTargetAction*>(action);
    if (!isDropTarget && !IsDpsHoldCandidate(bot, action))
        return 1.0f;

    Unit* nightbane = GetEncounterBoss();
    if (!nightbane)
        return 1.0f;

    if (isDropTarget)
        return IsNightbaneFlightPhaseActive(nightbane) ? 0.0f : 1.0f;

    if (dynamic_cast<CastHealingSpellAction*>(action) || !IsNightbaneDpsHeld(bot, nightbane))
        return 1.0f;

    return action->GetTarget() == nightbane ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Movement is highly controlled on Nightbane. The most important note is that during the ground
// phase, melee targeting Nightbane (other than the tank) and ranged move only via raid actions.
float NightbaneDisableMovementMultiplier::GetValueInEncounter(Action* action)
{
    // Killing Spree puts a rogue right behind Nightbane, which can cause a Charred Earth to drop
    // in between both melee positions, forcing all melee out.
    bool const isReposition = IsBlinkOrDisengage(bot, action) || IsKillingSpree(bot, action);
    bool const isReachTargetSpell = dynamic_cast<CastReachTargetSpellAction*>(action);
    if (!dynamic_cast<MovementAction*>(action) && !isReachTargetSpell && !isReposition)
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<NightbaneRangedMoveFromCharredEarthAction*>(action) ||
        dynamic_cast<NightbaneMeleeMoveFromCharredEarthAction*>(action) ||
        dynamic_cast<NightbaneStackAwayFromRainOfBonesAction*>(action))
    {
        return 1.0f;
    }

    bool const isSetBehind = dynamic_cast<SetBehindTargetAction*>(action);
    if ((dynamic_cast<CombatFormationMoveAction*>(action) && !isSetBehind) ||
        isReposition || dynamic_cast<FleeAction*>(action) || dynamic_cast<AvoidAoeAction*>(action))
    {
        return 0.0f;
    }

    Unit* nightbane = GetEncounterBoss();
    if (!nightbane)
        return 1.0f;

    if (!IsNightbaneFlying(nightbane))
        return HoldsNightbaneGroundPosition(botAI, *nightbane) ? 0.0f : 1.0f;

    if (isReachTargetSpell || dynamic_cast<ReachTargetAction*>(action))
        return 0.0f;

    if (isSetBehind || dynamic_cast<FollowAction*>(action))
        return IsNightbaneFlightPhaseActive(nightbane) ? 0.0f : 1.0f;

    return 1.0f;
}
