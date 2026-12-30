/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SSCMultipliers.h"
#include "ChooseTargetActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "FishingAction.h"
#include "FollowActions.h"
#include "FoodActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "LootAction.h"
#include "MageActions.h"
#include "MoveSpline.h"
#include "PaladinActions.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "SSCActions.h"
#include "SSCHelpers.h"
#include "ShamanActions.h"
#include "ThreatHelpers.h"
#include "WarlockActions.h"
#include "WarriorActions.h"
#include <algorithm>
#include <initializer_list>

using namespace SscHelpers;
using namespace EncounterHelpers;

namespace
{

bool IsEnchantedElemental(Unit* unit)
{
    return unit && unit->GetEntry() == Id(SscNpcs::NPC_ENCHANTED_ELEMENTAL);
}

bool IsAoeTauntAction(Player* bot, Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return dynamic_cast<CastChallengingRoarAction*>(action);
        case CLASS_PALADIN:
            return dynamic_cast<CastRighteousDefenseAction*>(action);
        case CLASS_WARRIOR:
            return dynamic_cast<CastChallengingShoutAction*>(action);
        default:
            return false;
    }
}

bool IsMeleeReachSpell(Player* bot, Action* action)
{
    return dynamic_cast<CastReachTargetSpellAction*>(action) || IsKillingSpree(bot, action);
}

} // end anonymous namespace

// Shared

float SscControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, SSC_MAP_ID);
    if (!bossId)
        return 1.0f;

    switch (static_cast<SscBosses>(*bossId))
    {
        case SscBosses::DATA_LADY_VASHJ:
        {
            Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
            return vashj && GetLadyVashjPhase(vashj) != 1 ? 0.0f : 1.0f;
        }
        case SscBosses::DATA_LEOTHERAS_THE_BLIND:
        {
            if (HasInnerDemon(bot))
                return 0.0f;

            if (IsLeotherasChannelingWhirlwind(GetLeotheras(botAI)))
                return 0.0f;

            return GetLeotherasDemonOrShadow(botAI) && GetLeotherasWarlockTank(bot) ? 0.0f : 1.0f;
        }
        case SscBosses::DATA_HYDROSS_THE_UNSTABLE:
        case SscBosses::DATA_FATHOM_LORD_KARATHRESS:
            return 0.0f;
        default:
            return 1.0f;
    }
}

float SscDelayDpsCooldownsMultiplier::GetValue(Action* action)
{
    // This can't be an SscEncounterMultiplier because it has to apply to Leotheras before he is
    // IN_PROGRESS (see IsSpellbinderPhase), so it checks the map itself.
    if (botAI->GetState() == BOT_STATE_NON_COMBAT || bot->GetMapId() != SSC_MAP_ID)
        return 1.0f;

    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, SSC_MAP_ID);
    if (!bossId)
    {
        // Leotheras's Spellbinder pull, before his encounter starts.
        if (bot->GetExactDist(LEOTHERAS_SPAWN_POSITION) > LEOTHERAS_SEARCH_DISTANCE)
            return 1.0f;

        if (!FindThreatTarget(bot, "greyheart spellbinder"))
            return 1.0f;

        Unit* leotheras = GetLeotheras(botAI);
        return leotheras && leotheras->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
    }

    bool const isBloodlust = bot->getClass() == CLASS_SHAMAN &&
        (dynamic_cast<CastBloodlustAction*>(action) || dynamic_cast<CastHeroismAction*>(action));

    SscBosses const bossInProgress = static_cast<SscBosses>(*bossId);
    Unit* boss = GetSscBoss(bot, bossInProgress);

    // A boss the bot can't find mid-encounter usually means the bot was just resurrected and isn't
    // on the boss's threat list yet, so hold cooldowns.
    if (!boss)
        return 0.0f;

    switch (bossInProgress)
    {
        // Vashj: Bloodlust/Heroism are phase 3 only; other DPS cooldowns can be used from phase 2.
        case SscBosses::DATA_LADY_VASHJ:
        {
            int8 const phase = GetLadyVashjPhase(boss);
            if (phase == 3)
                return 1.0f;

            return !isBloodlust && phase == 2 ? 1.0f : 0.0f;
        }
        // Tidewalker: Bloodlust/Heroism are phase 2 only, once the raid is stacked in the corner.
        case SscBosses::DATA_MOROGRIM_TIDEWALKER:
        {
            if (isBloodlust)
                return boss->GetHealthPct() <= TIDEWALKER_PHASE_2_HEALTH_PCT ? 1.0f : 0.0f;
            break;
        }
        // Karathress: Hold until Tidalvess, first in the kill order, is under 95%. The standard
        // hold would go by Karathress's health, and he is the last to be attacked.
        case SscBosses::DATA_FATHOM_LORD_KARATHRESS:
        {
            if (IsKarathressStartDpsHoldActive(bot))
                return 0.0f;

            // Melee with only Karathress left to attack are idle during the Blessing hold.
            if (IsKarathressBlessingHoldActive(bot) && AI_VALUE(Unit*, "current target") == boss)
                return 0.0f;

            Unit* tidalvess = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS);
            return tidalvess && tidalvess->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
        }
        // Lurker: No DPS cooldowns while spouting or submerged.
        case SscBosses::DATA_THE_LURKER_BELOW:
        {
            if (!IsLurkerSurfacedAndCalm(boss))
                return 0.0f;
            break;
        }
        // Hydross: No DPS cooldowns during the DPS hold around a phase change.
        case SscBosses::DATA_HYDROSS_THE_UNSTABLE:
        {
            if (GetHydrossDpsHoldWindow(boss) != HydrossDpsHoldWindow::None)
                return 0.0f;
            break;
        }
        // Leotheras: No DPS cooldowns during DPS holds, Whirlwind, or the transition to the final
        // phase.
        case SscBosses::DATA_LEOTHERAS_THE_BLIND:
        {
            if (HasInnerDemon(bot))
                break;

            if (boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
                IsLeotherasChannelingWhirlwind(boss) || IsLeotherasDpsHoldActive(botAI, boss))
            {
                return 0.0f;
            }
            break;
        }
        default:
            break;
    }

    // Everybody but Karathress and Vashj: standard hold on pull until 95%.
    return boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

// Practically, just for Lurker. Bots can briefly transition to non-combat engines during avoidance,
// and if they have +master fishing, they can drift to look for water to fish in.
float SscNoFishingDuringEncounterMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_COMBAT)
        return 1.0f;

    return dynamic_cast<MoveNearWaterAction*>(action) || dynamic_cast<FishingAction*>(action) ?
        0.0f : 1.0f;
}

// Trash

float UnderbogColossusHoldNearToxicPoolMultiplier::GetValue(Action* action)
{
    if (bot->GetMapId() != SSC_MAP_ID || IsEncounterInProgress(bot, SSC_MAP_ID))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) && !IsMeleeReachSpell(bot, action) &&
        !IsBlinkOrDisengage(bot, action) && !dynamic_cast<DrinkAction*>(action) &&
        !dynamic_cast<EatAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<UnderbogColossusEscapeToxicPoolAction*>(action))
    {
        return 1.0f;
    }

    return IsNearToxicPool(botAI, TOXIC_POOL_HOLDING_RADIUS) ? 0.0f : 1.0f;
}

// Hydross the Unstable <Duke of Currents>

float HydrossTheUnstableDisableOffPhaseTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (dynamic_cast<HydrossTheUnstablePositionAndSwapTanksAction*>(action))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) && !IsTauntAction(bot, action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    Unit* hydross = GetEncounterBoss();
    if (!hydross)
        return 1.0f;

    bool const isOffPhaseTank =
        IsHydrossInFrostPhase(hydross) ? IsHydrossNatureTank(bot) : IsHydrossFrostTank(bot);
    return isOffPhaseTank ? 0.0f : 1.0f;
}

float HydrossTheUnstableDisablePhaseTankAssistMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!dynamic_cast<TankAssistAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action))
    {
        return 1.0f;
    }

    return IsHydrossPhaseTank(bot) ? 0.0f : 1.0f;
}

// Hydross's threat resets when he changes phases, so DPS hold from 1s after the current tank's Mark
// reaches 100% until 5s after the phase change. They also hold for the first 5s of the fight.
float HydrossTheUnstableHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    if (dynamic_cast<HydrossTheUnstablePositionAndSwapTanksAction*>(action))
        return 1.0f;

    Unit* hydross = GetEncounterBoss();
    if (!hydross)
        return 1.0f;

    // Each phase tank stops attacking for its entire off-phase.
    bool const isOffPhaseTank =
        IsHydrossInFrostPhase(hydross) ? IsHydrossNatureTank(bot) : IsHydrossFrostTank(bot);
    if (isOffPhaseTank)
        return GetDpsHoldValue(bot, action);

    if (GetHydrossDpsHoldWindow(hydross) == HydrossDpsHoldWindow::None)
        return 1.0f;

    // Add tanks stay off Hydross but keep tanking adds.
    if (IsHydrossAddTank(bot))
        return action->GetTarget() == hydross ? GetDpsHoldValue(bot, action) : 1.0f;

    return PlayerbotAI::IsTank(bot) ? 1.0f : GetDpsHoldValue(bot, action);
}

// The Lurker Below

float TheLurkerBelowStayAwayFromSpoutMultiplier::GetValueInEncounter(Action* action)
{
    bool const castTotem =
        bot->getClass() == CLASS_SHAMAN && dynamic_cast<CastTotemAction*>(action);

    if (!castTotem && !dynamic_cast<MovementAction*>(action) &&
        !IsMeleeReachSpell(bot, action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<TheLurkerBelowRunAroundBehindBossAction*>(action))
    {
        return 1.0f;
    }

    Unit* lurker = GetEncounterBoss();
    return lurker && IsLurkerSpouting(lurker) ? 0.0f : 1.0f;
}

// Formation, flee, and follow moves, as well as Blink and Disengage, can take a bot into the water.
float TheLurkerBelowMaintainPositionsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action) && !dynamic_cast<FleeAction*>(action) &&
        !dynamic_cast<FollowAction*>(action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    return dynamic_cast<SetBehindTargetAction*>(action) ? 1.0f : 0.0f;
}

float TheLurkerBelowTanksFocusAssignedGuardianMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!dynamic_cast<TankAssistAction*>(action) &&
        !IsTauntAction(bot, action) && !IsAoeThreatAction(bot, action))
    {
        return 1.0f;
    }

    SscInstanceState const* state = FindSscState(bot->GetInstanceId());
    if (!state || !state->lurkerGuardianTankAssignments)
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return 1.0f;

    LurkerGuardianTankAssignments const& assignments = *state->lurkerGuardianTankAssignments;
    return std::find(assignments.begin(), assignments.end(), target->GetGUID()) !=
        assignments.end() ? 0.0f : 1.0f;
}

// Killing Spree puts bots right at the center of Lurker, and then they don't move back.
float TheLurkerBelowDisableKillingSpreeMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsKillingSpree(bot, action))
        return 1.0f;

    Unit* lurker = GetEncounterBoss();
    return lurker && action->GetTarget() == lurker ? 0.0f : 1.0f;
}

// Lurker may still be turning until his tank is in position, so the area behind him can be in the
// water. On an islet, melee don't move behind anything because that can put them in the water too.
float TheLurkerBelowMeleeWaitToSetBehindMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    if (!dynamic_cast<SetBehindTargetAction*>(action))
        return 1.0f;

    Unit* lurker = GetEncounterBoss();
    if (!lurker)
        return 1.0f;

    if (bot->GetExactDist2d(lurker) > LURKER_ISLET_DISTANCE)
        return 0.0f;

    if (AI_VALUE(Unit*, "current target") != lurker)
        return 1.0f;

    constexpr float tankPositionTolerance = 3.0f;
    Unit* victim = lurker->GetVictim();
    return victim && victim->GetExactDist2d(LURKER_MAIN_TANK_POSITION) <= tankPositionTolerance ?
        1.0f : 0.0f;
}

// The standard reach melee path takes bots off the islets and into the water, so they use
// TheLurkerBelowMeleeMoveDirectlyToTargetAction instead.
float TheLurkerBelowMeleeDisableReachMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    return dynamic_cast<ReachMeleeAction*>(action) ? 0.0f : 1.0f;
}

// Leotheras the Blind

float LeotherasTheBlindAvoidWhirlwindMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsTank(bot) || HasInnerDemon(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) && !IsMeleeReachSpell(bot, action))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<LeotherasTheBlindRunAwayFromWhirlwindAction*>(action))
    {
        return 1.0f;
    }

    Unit* leotheras = GetLeotheras(botAI);
    return leotheras && IsLeotherasChannelingWhirlwind(leotheras) ? 0.0f : 1.0f;
}

float LeotherasTheBlindControlTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    bool const isDropTarget = dynamic_cast<DropTargetAction*>(action);
    if (!isDropTarget && !dynamic_cast<DpsAssistAction*>(action))
        return 1.0f;

    // There is no valid target during the brief transition into the final phase. Keep bots in the
    // combat engine through the transition.
    if (isDropTarget)
        return 0.0f;

    // No dps assist while there is more than one valid target.
    return HasInnerDemon(bot) || IsLeotherasFinalPhase(botAI) ? 0.0f : 1.0f;
}

float LeotherasTheBlindDisableTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    bool const isTankAssist = dynamic_cast<TankAssistAction*>(action);
    bool const isTaunt = IsTauntAction(bot, action);
    if (!isTankAssist && !isTaunt && !dynamic_cast<CastSpellAction*>(action))
        return 1.0f;

    // Leotheras is immune to taunts, but the Shadow isn't. It has to stay on the warlock tank if
    // there is one.
    if (isTaunt)
        return IsLeotherasFinalPhase(botAI) && !GetLeotherasWarlockTank(bot) ? 1.0f : 0.0f;

    // Tanks stay on their Inner Demons and, in the final phase, on Leotheras. Tank assist could
    // switch them to Demon Leo or Shadow Leo instead.
    if (isTankAssist)
        return HasInnerDemon(bot) || IsLeotherasFinalPhase(botAI) ? 0.0f : 1.0f;

    // AoE threat spells can also hit Demon Leo and pull threat from the warlock tank.
    if (HasInnerDemon(bot))
        return IsAoeThreatAction(bot, action) ? 0.0f : 1.0f;

    uint8 const botClass = bot->getClass();

    // Disable all spells from tanks in demon phase if there is a warlock tank, other than shifting
    // into bear form. Allow auto attacks to build rage in case the tank gets an Inner Demon.
    if (IsLeotherasDemonPhase(botAI) && GetLeotherasWarlockTank(bot))
    {
        return botClass == CLASS_DRUID &&
            (dynamic_cast<CastDireBearFormAction*>(action) ||
             dynamic_cast<CastBearFormAction*>(action)) ? 1.0f : 0.0f;
    }

    // In the final phase, AoE threat spells can also pull the Shadow off the warlock tank because
    // it spawns right on top of Leotheras.
    if (IsAoeThreatAction(bot, action) && GetLeotherasWarlockTank(bot))
    {
        Creature* shadow = GetShadowOfLeotheras(botAI);
        Unit* target = action->GetTarget();
        if (shadow && (bot->GetDistance(shadow) < LEOTHERAS_SHADOW_AOE_THREAT_CLEARANCE ||
            (target && target->GetDistance(shadow) < LEOTHERAS_SHADOW_AOE_THREAT_CLEARANCE)))
        {
            return 0.0f;
        }
    }

    // Don't put Vigilance on the warlock tank in any phase because it would transfer some of the
    // warlock's threat to the warrior.
    if (botClass == CLASS_WARRIOR && dynamic_cast<CastVigilanceAction*>(action))
    {
        Player* warlockTank = GetLeotherasWarlockTank(bot);
        return warlockTank && action->GetTarget() == warlockTank ? 0.0f : 1.0f;
    }

    // Save Berserk for an Inner Demon or the final phase.
    if (botClass == CLASS_DRUID && dynamic_cast<CastBerserkAction*>(action))
        return IsLeotherasFinalPhase(botAI) ? 1.0f : 0.0f;

    return 1.0f;
}

float LeotherasTheBlindMeleeAvoidChaosBlastMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    if (!dynamic_cast<ReachTargetAction*>(action) && !IsMeleeReachSpell(bot, action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<LeotherasTheBlindDestroyInnerDemonAction*>(action))
        return 1.0f;

    if (!HasTooManyChaosBlastStacks(bot))
        return 1.0f;

    Creature* leotherasDemon = GetLeotherasDemonOrShadow(botAI);
    return leotherasDemon && leotherasDemon->GetVictim() != bot ? 0.0f : 1.0f;
}

float LeotherasTheBlindFocusOnInnerDemonMultiplier::GetValueInEncounter(Action* action)
{
    if (!HasInnerDemon(bot))
        return 1.0f;

    if (action->getThreatType() == Action::ActionThreatType::Aoe)
        return 0.0f;

    if (dynamic_cast<MovementAction*>(action) && !dynamic_cast<MeleeAction*>(action) &&
        !dynamic_cast<LeotherasTheBlindDestroyInnerDemonAction*>(action) &&
        !dynamic_cast<LeotherasTheBlindMeleeRunFromChaosBlastAction*>(action) &&
        !dynamic_cast<LeotherasTheBlindRangedKeepDistanceAction*>(action))
    {
        return 0.0f;
    }

    if (IsBlinkOrDisengage(bot, action))
        return 0.0f;

    // Exclude spells that prevent attacking or drop threat, AoEs with no threat type, useless
    // spells, and spells that would interfere with the Inner Demon action.
    switch (bot->getClass())
    {
        case CLASS_DRUID:
        {
            if (dynamic_cast<CastTreeFormAction*>(action))
                return 0.0f;
            break;
        }
        case CLASS_HUNTER:
        {
            if (dynamic_cast<CastDeterrenceAction*>(action) ||
                dynamic_cast<CastFeignDeathAction*>(action) ||
                dynamic_cast<CastWingClipAction*>(action) ||
                dynamic_cast<CastFreezingTrap*>(action) ||
                dynamic_cast<CastExplosiveTrapAction*>(action) ||
                dynamic_cast<CastImmolationTrapAction*>(action) ||
                dynamic_cast<CastAspectOfTheHawkAction*>(action) ||
                dynamic_cast<CastAspectOfTheWildAction*>(action) ||
                dynamic_cast<CastAspectOfTheDragonhawkAction*>(action) ||
                dynamic_cast<CastAspectOfThePackAction*>(action) ||
                dynamic_cast<CastAspectOfTheCheetahAction*>(action) ||
                dynamic_cast<CastAspectOfTheMonkeyAction*>(action))
            {
                return 0.0f;
            }
            break;
        }
        case CLASS_MAGE:
        {
            if (dynamic_cast<CastIceBlockAction*>(action) ||
                dynamic_cast<CastInvisibilityAction*>(action))
            {
                return 0.0f;
            }
            break;
        }
        case CLASS_PALADIN:
        {
            if (dynamic_cast<CastDivineShieldAction*>(action))
                return 0.0f;
            break;
        }
        case CLASS_PRIEST:
        {
            if (dynamic_cast<CastFadeAction*>(action))
                return 0.0f;
            break;
        }
        case CLASS_ROGUE:
        {
            if (dynamic_cast<CastFeintAction*>(action) || dynamic_cast<CastVanishAction*>(action))
                return 0.0f;
            break;
        }
        case CLASS_WARLOCK:
        {
            if (dynamic_cast<CastCurseOfDoomAction*>(action))
                return 0.0f;
            break;
        }
        case CLASS_WARRIOR:
        {
            if (dynamic_cast<CastThunderClapAction*>(action) ||
                dynamic_cast<CastCleaveAction*>(action) ||
                dynamic_cast<CastChallengingShoutAction*>(action) ||
                dynamic_cast<CastDemoralizingShoutAction*>(action) ||
                dynamic_cast<CastDemoralizingShoutWithoutLifeTimeCheckAction*>(action) ||
                dynamic_cast<CastShockwaveAction*>(action) ||
                dynamic_cast<CastPiercingHowlAction*>(action) ||
                dynamic_cast<CastIntimidatingShoutAction*>(action) ||
                dynamic_cast<CastSweepingStrikesAction*>(action) ||
                dynamic_cast<CastVigilanceAction*>(action))
            {
                return 0.0f;
            }
            break;
        }
        default:
            break;
    }

    // Exclude abilities with a target that isn't the bot or the Inner Demon, plus self heals.
    return dynamic_cast<CastSnareSpellAction*>(action) ||
        dynamic_cast<CastHealingSpellAction*>(action) ||
        dynamic_cast<CastCureSpellAction*>(action) ||
        dynamic_cast<CurePartyMemberAction*>(action) ||
        dynamic_cast<ResurrectPartyMemberAction*>(action) ||
        dynamic_cast<PartyMemberActionNameSupport*>(action) ||
        dynamic_cast<MainTankActionNameSupport*>(action) ||
        dynamic_cast<GroupBuffSpellAction*>(action) ||
        dynamic_cast<CastProtectSpellAction*>(action) ||
        dynamic_cast<CastInnervateOnHealerAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnMeleeAttackerAction*>(action) ? 0.0f : 1.0f;
}

float LeotherasTheBlindHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    if (HasInnerDemon(bot))
        return 1.0f;

    Unit* leotheras = GetLeotheras(botAI);
    if (!leotheras || !IsLeotherasDpsHoldActive(botAI, leotheras))
        return 1.0f;

    return GetDpsHoldValue(bot, action);
}

float LeotherasTheBlindDisableTankSoulshatterMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_WARLOCK)
        return 1.0f;

    if (!dynamic_cast<CastSoulshatterAction*>(action))
        return 1.0f;

    return GetLeotherasDemonOrShadow(botAI) && IsLeotherasWarlockTank(bot) ? 0.0f : 1.0f;
}

// Fathom-Lord Karathress

float FathomLordKarathressDisableTankActionsMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    bool const isCombatMove =
        dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<AvoidAoeAction*>(action);
    if (!isCombatMove && !IsAoeThreatAction(bot, action) && !IsAoeTauntAction(bot, action))
        return 1.0f;

    if (isCombatMove)
        return 0.0f;

    return IsAnotherCouncilMemberWithin(
        botAI, action->GetTarget(), KARATHRESS_AOE_THREAT_CLEARANCE) ? 0.0f : 1.0f;
}

float FathomLordKarathressDisableAssistTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    return dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ?
        0.0f : 1.0f;
}

float FathomLordKarathressDisableAoeMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsDps(bot))
        return 1.0f;

    return action->getThreatType() == Action::ActionThreatType::Aoe ? 0.0f : 1.0f;
}

float FathomLordKarathressStartHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) ||
        dynamic_cast<FathomLordKarathressAssignDpsPriorityAction*>(action))
    {
        return 1.0f;
    }

    return IsKarathressStartDpsHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float FathomLordKarathressBlessingHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) || !IsKarathressBlessingHoldActive(bot))
        return 1.0f;

    // Totems target the bot itself, but fire totems can attack Karathress.
    Unit* karathress = GetEncounterBoss();
    return action->GetTarget() == karathress || dynamic_cast<CastTotemAction*>(action) ?
        GetDpsHoldValue(bot, action) : 1.0f;
}

float FathomLordKarathressMaintainPositionMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action))
        return 0.0f;

    if (dynamic_cast<FathomLordKarathressPositionCaribdisTankHealerAction*>(action) ||
        dynamic_cast<FathomLordKarathressDropToGroundAfterCycloneAction*>(action))
    {
        return 1.0f;
    }

    if (!PlayerbotAI::IsHeal(bot))
        return 1.0f;

    if (!GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS))
        return 1.0f;

    return PlayerbotAI::IsAssistHealOfIndex(bot, 0, true) ? 0.0f : 1.0f;
}

// Casts are blocked during the Cyclone and the fall, both for realism and so the bot doesn't get
// stuck in midair (point moves fail mid-cast).
float FathomLordKarathressNoCastingWhileLiftedMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) &&
        !dynamic_cast<FathomLordKarathressHealCaribdisTankAction*>(action))
    {
        return 1.0f;
    }

    if (bot->HasAura(Id(SscSpells::SPELL_CYCLONE)))
        return 0.0f;

    if (bot->movespline->Finalized())
        return 1.0f;

    float const floorZ = bot->GetMapHeight(
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true, MAX_FALL_DISTANCE);
    return floorZ > INVALID_HEIGHT && bot->GetPositionZ() - floorZ > CARIBDIS_CYCLONE_DROP_HEIGHT ?
        0.0f : 1.0f;
}

float FathomLordKarathressApproachingCaribdisMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsRangedDps(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) ||
        dynamic_cast<FathomLordKarathressAssignDpsPriorityAction*>(action) ||
        dynamic_cast<FathomLordKarathressDropToGroundAfterCycloneAction*>(action))
    {
        return 1.0f;
    }

    Unit* caribdis = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);
    if (!caribdis)
        return 1.0f;

    if (ShouldAttackSpitfireTotem(botAI, GetNearestSpitfireTotem(botAI)) ||
        GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS))
    {
        return 1.0f;
    }

    return bot->IsWithinLOSInMap(caribdis) ? 1.0f : 0.0f;
}

// Moving to the totem or to Caribdis can take a bot out of LoS of its target. Make bots keep
// their assigned targets anyway, because otherwise they switch to a council member they can see.
float FathomLordKarathressDontDropOutOfSightTargetMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<DropTargetAction*>(action))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return 1.0f;

    if (target->IsAlive() && target->GetEntry() == Id(SscNpcs::NPC_SPITFIRE_TOTEM))
        return 0.0f;

    return target == GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS) ?
        0.0f : 1.0f;
}

// Morogrim Tidewalker

float MorogrimTidewalkerControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action) && !dynamic_cast<FleeAction*>(action) &&
        !dynamic_cast<FollowAction*>(action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    return dynamic_cast<SetBehindTargetAction*>(action) ? 1.0f : 0.0f;
}

float MorogrimTidewalkerStayStackedMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsRanged(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<MorogrimTidewalkerStackRangedBehindBossAction*>(action))
    {
        return 1.0f;
    }

    Unit* tidewalker = GetEncounterBoss();
    if (!tidewalker || tidewalker->GetHealthPct() > TIDEWALKER_PHASE_2_MOVE_HEALTH_PCT)
        return 1.0f;

    return bot->GetExactDist(GetTidewalkerStackPoint(bot, *tidewalker)) <=
        TIDEWALKER_RANGED_STACK_RADIUS ? 0.0f : 1.0f;
}

// Lady Vashj <Coilfang Matron>

float LadyVashjKeepGroundingTotemMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    bool const isCallOfTheElements = dynamic_cast<CastCallOfTheElementsAction*>(action);
    if (!isCallOfTheElements && !dynamic_cast<CastWindfuryTotemAction*>(action) &&
        !dynamic_cast<SetWindfuryTotemAction*>(action) &&
        !dynamic_cast<CastWrathOfAirTotemAction*>(action) &&
        !dynamic_cast<SetWrathOfAirTotemAction*>(action) &&
        !dynamic_cast<CastNatureResistanceTotemAction*>(action) &&
        !dynamic_cast<SetNatureResistanceTotemAction*>(action))
    {
        return 1.0f;
    }

    if (GetVashjGroundingShaman(bot) != bot)
        return 1.0f;

    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return 1.0f;

    int8 const phase = GetLadyVashjPhase(vashj);
    if (phase != 1 && phase != 3)
        return 1.0f;

    if (!isCallOfTheElements)
        return 0.0f;

    // The totem bar holds Grounding Totem, so out of range of the main tank, Call of the Elements
    // would waste its cooldown.
    Player* mainTank = GetGroupMainTank(bot);
    return mainTank && bot->GetDistance(mainTank) <= VASHJ_GROUNDING_MAX_DISTANCE_FROM_TANK ?
        1.0f : 0.0f;
}

float LadyVashjMaintainPhase1RangedSpreadMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsRanged(bot))
        return 1.0f;

    if (!dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<FleeAction*>(action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 1 ? 0.0f : 1.0f;
}

float LadyVashjStaticChargeStayAwayFromGroupMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<FollowAction*>(action) && !IsMeleeReachSpell(bot, action))
    {
        return 1.0f;
    }

    if (PlayerbotAI::IsRanged(bot))
        return HasVashjStaticCharge(bot) ? 0.0f : 1.0f;

    Unit* vashj = GetEncounterBoss();
    return vashj && ShouldAvoidVashjStaticCharge(bot, vashj) ? 0.0f : 1.0f;
}

// Bots won't pick up the Core, so ninja looting is not a concern. This multiplier is instead to
// keep them from wasting time moving to the corpse to check for loot.
float LadyVashjNoUnauthorizedLootingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_COMBAT)
        return 1.0f;

    return dynamic_cast<LootAction*>(action) || dynamic_cast<OpenLootAction*>(action) ? 0.0f : 1.0f;
}

float LadyVashjCoreHandlersPrioritizePositioningMultiplier::GetValueInEncounter(Action* action)
{
    VashjCorePassingChain const* chain = GetVashjCorePassingChain(bot);
    if (!chain)
        return 1.0f;

    int8 const index = GetVashjCoreCatcherIndex(*chain, bot);
    bool const isOriginBot = chain->originBot == bot->GetGUID();
    if (index < 0 && !isOriginBot)
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !IsMeleeReachSpell(bot, action) && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<LadyVashjPassTheTaintedCoreAction*>(action) ||
        dynamic_cast<LadyVashjLootTaintedCoreAction*>(action))
    {
        return 1.0f;
    }

    if (Unit* vashj = GetEncounterBoss(); !vashj || GetLadyVashjPhase(vashj) != 2)
        return 1.0f;

    if (HasTaintedCore(bot))
        return 0.0f;

    if (isOriginBot)
    {
        Creature* tainted = GetAssignedTaintedElemental(bot);
        if (tainted && IsTaintedCoreStillToLoot(tainted))
            return 0.0f;
    }

    return index >= 0 && IsVashjCoreCatcherActive(bot, *chain, index) ? 0.0f : 1.0f;
}

float LadyVashjPhase2ControlTargetingAndMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isAlwaysBlocked =
        dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
        dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action);
    bool const isReachAction = dynamic_cast<ReachTargetAction*>(action);
    bool const isNonCombatHeal = botAI->GetState() == BOT_STATE_NON_COMBAT &&
        dynamic_cast<CastHealingSpellAction*>(action);
    bool const isCombatFormationAction = dynamic_cast<CombatFormationMoveAction*>(action);
    bool const isDropTarget = dynamic_cast<DropTargetAction*>(action);

    if (!isAlwaysBlocked && !isReachAction && !isNonCombatHeal && !isCombatFormationAction &&
        !isDropTarget && !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2)
        return 1.0f;

    if (isAlwaysBlocked)
        return 0.0f;

    // A bot with no allowed target stays in its combat engine.
    if (isDropTarget)
        return 0.0f;

    // Tanks and DPS should not waste mana on healing in their non-combat engines.
    if (isNonCombatHeal)
        return PlayerbotAI::IsHeal(bot) ? 1.0f : 0.0f;

    // Disable disperse and tank face and, if the target is an Enchanted Elemental, set behind.
    if (isCombatFormationAction)
    {
        return dynamic_cast<SetBehindTargetAction*>(action) &&
            !IsEnchantedElemental(AI_VALUE(Unit*, "current target")) ? 1.0f : 0.0f;
    }

    // Ranged DPS attack only from where they stand (their station slot, if they have one), unless
    // they're sent after a Tainted Elemental or stepping in to cast range of a tanked Strider.
    if (PlayerbotAI::IsRangedDps(bot))
    {
        if (isReachAction && IsTankedStriderInStepInReach(bot, AI_VALUE(Unit*, "current target")))
            return 1.0f;

        return GetTaintedElementalToKill(bot) ? 1.0f : 0.0f;
    }

    // Healers with a station slot don't move in range to attack or heal. Unassigned healers move in
    // range to heal but not to attack.
    if (isReachAction && PlayerbotAI::IsHeal(bot))
    {
        if (GetVashjStationSlot(bot).station >= 0 ||
            !dynamic_cast<ReachPartyMemberToHealAction*>(action))
        {
            return 0.0f;
        }
    }

    return 1.0f;
}

float LadyVashjPhase3ControlTargetingAndMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isAssistAction =
        dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action);
    bool const isHealerSpellReach =
        dynamic_cast<ReachSpellAction*>(action) && PlayerbotAI::IsHeal(bot);
    bool const isDropTarget = dynamic_cast<DropTargetAction*>(action);

    if (!isAssistAction && !isHealerSpellReach && !isDropTarget &&
        !dynamic_cast<AvoidAoeAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<FollowAction*>(action) && !dynamic_cast<FleeAction*>(action) &&
        !IsBlinkOrDisengage(bot, action))
    {
        return 1.0f;
    }

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3)
        return 1.0f;

    // Healers move in range to heal but not to attack. A bot with no allowed target stays in its
    // combat engine.
    if (isAssistAction || isHealerSpellReach || isDropTarget)
        return 0.0f;

    // It's a waste of time to move behind Enchanted Elementals.
    Unit* target = AI_VALUE(Unit*, "current target");
    if (dynamic_cast<SetBehindTargetAction*>(action))
        return IsEnchantedElemental(target) ? 0.0f : 1.0f;

    // In phase 3, tanks turn a target away from the raid with tank face only if it's an Elite, for
    // Cleave. Phase 2 blocks tank face entirely because Elites are tanked at fixed positions.
    if (dynamic_cast<TankFaceAction*>(action))
        return target && target->GetEntry() == Id(SscNpcs::NPC_COILFANG_ELITE) ? 1.0f : 0.0f;

    return 0.0f;
}

// Elementals die too fast for debuffs to be worth casting on them. Debuffing an Elite or Strider
// before a tank has aggro can easily result in the bot's death. This multiplier handles debuffs on
// the primary target. AppendLadyVashjDebuffExclusions addresses debuffs on secondary targets (i.e.,
// those cast by "on attackers" actions).
float LadyVashjNoDebuffsOnAddsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastDebuffSpellAction*>(action))
        return 1.0f;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) < 2)
        return 1.0f;

    return ShouldNotDebuffVashjAdd(bot, action->GetTarget()) ? 0.0f : 1.0f;
}

// Hand of Freedom is saved for the custom action in phases 1 and 3. In phase 2, Paralyze roots the
// Tainted Core holder and cannot be removed, but bots will try anyway without this multiplier.
float LadyVashjSaveHandOfFreedomMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_PALADIN)
        return 1.0f;

    return dynamic_cast<CastHandOfFreedomOnPartyAction*>(action) ? 0.0f : 1.0f;
}

// Use only the custom melee reach action when near a Toxic Spore pool.
float LadyVashjMeleeControlSporeAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !IsMeleeReachSpell(bot, action))
        return 1.0f;

    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<LadyVashjMeleeMoveAroundToxicSporesAction*>(action) ||
        dynamic_cast<LadyVashjPhase3MoveIntoSightAction*>(action) ||
        dynamic_cast<LadyVashjSetGroundingTotemInMainTankGroupAction*>(action))
    {
        return 1.0f;
    }

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3 || !IsVashjRingMelee(bot, vashj))
        return 1.0f;

    return IsNearToxicSpores(botAI, TOXIC_SPORES_MELEE_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

// Use only the custom ranged DPS and healer reach actions when a straight line to the target is
// not entirely clear of Toxic Spore pools.
float LadyVashjRangedDoNotReachThroughSporesMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsCaster(bot))
        return 1.0f;

    bool const isHealerReach = dynamic_cast<ReachPartyMemberToHealAction*>(action);
    bool const isSpellReach = dynamic_cast<ReachSpellAction*>(action);

    if (PlayerbotAI::IsHeal(bot) ? !isHealerReach : !isSpellReach)
        return 1.0f;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3)
        return 1.0f;

    Unit* target;
    float range;
    return GetVashjReachBlockedBySpores(botAI, target, range) ? 0.0f : 1.0f;
}
