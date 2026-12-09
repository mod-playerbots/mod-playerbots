/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPMultipliers.h"
#include "ChooseTargetActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "FoodActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "InstanceScript.h"
#include "MageActions.h"
#include "PaladinActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "ShamanActions.h"
#include "SWPActions.h"
#include "SWPEncounter_Brut.h"
#include "SWPEncounter_Felmyst.h"
#include "SWPEncounter_Kalec.h"
#include "SWPEncounter_KJ.h"
#include "SWPEncounter_Muru.h"
#include "SWPEncounter_Twins.h"
#include "SWPShared.h"
#include "ThreatHelpers.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "WarriorActions.h"
#include "WipeAction.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

// Shared

namespace
{

bool IsRepositionAction(Player* bot, Action* action)
{
    uint8 const botClass = bot->getClass();
    return (botClass == CLASS_HUNTER && dynamic_cast<CastDisengageAction*>(action)) ||
        (botClass == CLASS_MAGE && dynamic_cast<CastBlinkBackAction*>(action));
}

bool IsKillingSpree(Player* bot, Action* action)
{
    return bot->getClass() == CLASS_ROGUE && dynamic_cast<CastKillingSpreeAction*>(action);
}

} // end anonymous namespace (Shared)

// Without this, bots are able to drink after Kil'jaeden's Hands go down. I assume it's due to the
// issue reported here: https://github.com/azerothcore/azerothcore-wotlk/issues/22122.
float SunwellNoDrinkingInEncounterMultiplier::GetValueInEncounter(Action* action)
{
    return dynamic_cast<DrinkAction*>(action) || dynamic_cast<EatAction*>(action) ? 0.0f : 1.0f;
}

// Holds the standard Misdirection on the main tank for bosses where some targets are intended to
// be held by other tanks.
float SunwellControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action))
        return 1.0f;

    bool isHeldBoss = false;
    for (auto const& [guid, ref] : bot->GetThreatMgr().GetThreatenedByMeList())
    {
        Unit* unit = ref->GetOwner();
        if (!unit)
            continue;

        switch (unit->GetEntry())
        {
            case Id(SwpNpcs::NPC_ENTROPIUS):
                return 1.0f;
            case Id(SwpNpcs::NPC_KALECGOS_DRAGON):
            case Id(SwpNpcs::NPC_BRUTALLUS):
            case Id(SwpNpcs::NPC_GRAND_WARLOCK_ALYTHESS):
            case Id(SwpNpcs::NPC_MURU):
            case Id(SwpNpcs::NPC_KILJAEDEN):
                isHeldBoss = true;
                break;
            default:
                break;
        }
    }

    return isHeldBoss ? 0.0f : 1.0f;
}

float SunwellDelayDpsCooldownsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, SWP_MAP_ID);
    if (!bossId)
        return 1.0f;

    bool const isBloodlust = bot->getClass() == CLASS_SHAMAN &&
        (dynamic_cast<CastHeroismAction*>(action) || dynamic_cast<CastBloodlustAction*>(action));

    // A boss the bot can't find mid-encounter usually means the bot was just resurrected and isn't
    // on the boss's threat list yet, so hold cooldowns. Kil'jaeden is also not found while the
    // Hands are up, as he is summoned only when the last Hand dies.
    SwpBosses const bossInProgress = static_cast<SwpBosses>(*bossId);
    Unit* boss = GetSwpBoss(bot, bossInProgress);
    if (!boss)
        return 0.0f;

    switch (bossInProgress)
    {
        case SwpBosses::DATA_KILJAEDEN:
        {
            // Bloodlust is saved for phase 4 (55% HP), which is the tightest DPS race of the fight.
            if (isBloodlust)
                return boss->GetHealthPct() > KILJAEDEN_PHASE4_HEALTH_PCT ? 0.0f : 1.0f;

            // Other DPS cooldowns can be used beginning in phase 3 (85% HP).
            return boss->GetHealthPct() > KILJAEDEN_PHASE3_HEALTH_PCT ? 0.0f : 1.0f;
        }
        case SwpBosses::DATA_MURU:
        {
            Unit* entropius = FindThreatTarget(bot, "entropius");
            if (entropius && entropius->GetHealthPct() < BOSS_ENGAGED_HEALTH_PCT)
                return 1.0f;

            if (isBloodlust) // Bloodlust is saved for Entropius.
                return 0.0f;

            // Other DPS cooldowns can be used on M'uru just after the pull.
            return boss->GetHealthPct() > MURU_MAX_DPS_HEALTH_PCT ? 0.0f : 1.0f;
        }
        case SwpBosses::DATA_EREDAR_TWINS:
        {
            Unit* sacrolash = FindSacrolash(bot);
            return sacrolash && sacrolash->GetHealthPct() > EREDAR_TWINS_MAX_DPS_HEALTH_PCT ?
                0.0f : 1.0f;
        }
        case SwpBosses::DATA_KALECGOS:
        {
            if (GetKalecgosDpsHoldWindow(bot) != KalecgosDpsHold::None)
                return 0.0f;

            // Cooldowns are always available against Sathrovarr.
            if (IsInSpectralRealm(bot))
                return 1.0f;

            return boss->GetHealthPct() < KALECGOS_ENRAGE_HEALTH_PCT ? 1.0f : 0.0f;
        }
        case SwpBosses::DATA_FELMYST:
            return IsFelmystDpsCooldownWindowOpen(bot, boss) ? 1.0f : 0.0f;
        case SwpBosses::DATA_BRUTALLUS:
            return boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
        default:
            break;
    }

    return 1.0f;
}

float SunwellSaveCloakOfShadowsMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_ROGUE || !dynamic_cast<CastCloakOfShadowsAction*>(action))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, SWP_MAP_ID);
    if (!bossId)
        return 1.0f;

    switch (static_cast<SwpBosses>(*bossId))
    {
        case SwpBosses::DATA_KALECGOS:
        case SwpBosses::DATA_BRUTALLUS:
        case SwpBosses::DATA_EREDAR_TWINS:
        case SwpBosses::DATA_KILJAEDEN:
            return 0.0f;
        default:
            return 1.0f;
    }
}

// Trash

float VolatileFiendRestrictApproachMultiplier::GetValue(Action* action)
{
    if (bot->GetMapId() != SWP_MAP_ID || IsEncounterInProgress(bot, SWP_MAP_ID))
        return 1.0f;

    if (!dynamic_cast<CastReachTargetSpellAction*>(action) &&
        !dynamic_cast<ReachTargetAction*>(action))
    {
        return 1.0f;
    }

    if (PlayerbotAI::IsTank(bot))
        return 1.0f;

    Creature* volatileFiend = GetNearestVolatileFiend(botAI);
    if (!volatileFiend)
        return 1.0f;

    return bot->GetExactDist(volatileFiend) < VOLATILE_FIEND_APPROACH_SUPPRESSION_RADIUS ?
        0.0f : 1.0f;
}

// Kalecgos

float KalecgosWaitToDecurseMultiplier::GetValueInEncounter(Action* action)
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_DRUID && botClass != CLASS_MAGE && botClass != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastRemoveCurseAction*>(action) &&
        !dynamic_cast<CastRemoveCurseOnPartyAction*>(action) &&
        !dynamic_cast<CastCleanseSpiritAction*>(action) &&
        !dynamic_cast<CastCleanseSpiritCurseOnPartyAction*>(action) &&
        !dynamic_cast<CastDruidRemoveCurseOnPartyAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    if (!target)
        return 1.0f;

    Aura const* curse = target->GetAura(Id(SwpSpells::SPELL_CURSE_OF_BOUNDLESS_AGONY));
    if (!curse)
        curse = target->GetAura(Id(SwpSpells::SPELL_CURSE_OF_BOUNDLESS_AGONY_JUMP));

    return curse && curse->GetDuration() >= KALECGOS_DISPEL_REMAINING_MS ? 0.0f : 1.0f;
}

float KalecgosControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action) && !dynamic_cast<FleeAction*>(action) &&
        !dynamic_cast<FollowAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<SetBehindTargetAction*>(action))
        return 1.0f;

    Unit* kalecgos = GetEncounterBoss();
    return kalecgos && !kalecgos->IsFriendlyTo(bot) ? 0.0f : 1.0f;
}

// Avoid dueling taunts between tanks in both realms.
float KalecgosRestrictTauntMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!IsTauntAction(bot, action))
        return 1.0f;

    if (!IsInSpectralRealm(bot))
        return FindKalecgosDesignatedTank(bot) == bot ? 1.0f : 0.0f;

    Unit* sathrovarr = FindSathrovarr(bot);
    if (!sathrovarr)
        return 1.0f;

    Unit* victim = sathrovarr->GetVictim();
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    return victimPlayer && PlayerbotAI::IsTank(victimPlayer) ? 0.0f : 1.0f;
}

float KalecgosSuppressAssistTankPullThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    if (!PlayerbotAI::IsAssistTank(bot))
        return 1.0f;

    KalecgosEncounterState const* state = FindKalecgosState(bot->GetInstanceId());
    if (!state || !state->encounterStartMs)
        return 0.0f;

    return getMSTimeDiff(*state->encounterStartMs, getMSTime()) <
        KALECGOS_PULL_THREAT_SUPPRESSION_MS ? 0.0f : 1.0f;
}

float KalecgosEnterSpectralRiftMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<KalecgosEnterSpectralRiftAction*>(action))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) &&
        !dynamic_cast<KalecgosSurfaceTankPositionDragonAction*>(action))
    {
        return 1.0f;
    }

    if (!ShouldEnterKalecgosRift(bot))
        return 1.0f;

    return botAI->GetGameObject(AI_VALUE(ObjectGuid, "kalecgos spectral rift")) ? 0.0f : 1.0f;
}

float KalecgosHoldDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    return GetKalecgosDpsHold(bot) != KalecgosDpsHold::None ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Brutallus

float BrutallusControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<ReachTargetAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        // Melee positions are all within Brutallus's melee range, so no need to block their reach.
        if (!PlayerbotAI::IsMelee(bot))
            return 0.0f;

        Unit* brutallus = GetEncounterBoss();
        // Brutallus's victim might not be in melee range, because while the tank action tries to
        // stay in it, the process of positioning can temporarily result in a gap.
        return brutallus && brutallus->GetVictim() == bot ? 0.0f : 1.0f;
    }

    return dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsRepositionAction(bot, action) || dynamic_cast<FollowAction*>(action) ? 0.0f : 1.0f;
}

// Killing Spree teleports the rogue 8 yd behind Brutallus, and its move back to its slot can pass
// within 2 yd of a burning melee player.
float BrutallusNoKillingSpreeWhenNearbyBurnMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsKillingSpree(bot, action))
        return 1.0f;

    Group* group = bot->GetGroup();
    if (!group)
        return 1.0f;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !HasBrutallusBurn(member))
            continue;

        if (PlayerbotAI::IsMelee(member) && !IsBrutallusTank(member))
            return 0.0f;
    }

    return 1.0f;
}

float BrutallusRestrictTauntMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsTauntAction(bot, action))
        return 1.0f;

    Unit* brutallus = GetEncounterBoss();
    Unit* victim = brutallus ? brutallus->GetVictim() : nullptr;
    return victim && victim->IsPlayer() && PlayerbotAI::IsTank(victim->ToPlayer()) ? 0.0f : 1.0f;
}

// Casting Rebirth while burned puts Burn on the newly resurrected player.
float BrutallusNoRebirthWhileBurningMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_DRUID)
        return 1.0f;

    if (!HasBrutallusBurn(bot))
        return 1.0f;

    return dynamic_cast<CastRebirthAction*>(action) ? 0.0f : 1.0f;
}

// Felmyst

float FelmystControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    return dynamic_cast<CombatFormationMoveAction*>(action) ||
        dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsRepositionAction(bot, action) ? 0.0f : 1.0f;
}

float FelmystWaitForLandingDpsMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action))
        return 1.0f;

    return IsFelmystLandingDpsHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float FelmystHoldGroundPositionsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || felmyst->IsFlying())
        return 1.0f;

    if (ShouldPositionInFelmystGroundStack(bot, felmyst))
    {
        if (bot->getClass() == CLASS_PRIEST && IsFelmystMassDispelReady(bot) &&
            GetFelmystGasNovaDispelTarget(bot))
        {
            return dynamic_cast<FelmystMoveIntoMassDispelReachAction*>(action) ? 1.0f : 0.0f;
        }

        return dynamic_cast<FelmystRangedStackInThreeGroupsAction*>(action) ||
            dynamic_cast<FelmystMeleeStackBehindBossAction*>(action) ||
            dynamic_cast<FelmystMoveToAirGroupPositionAction*>(action) ? 1.0f : 0.0f;
    }

    Player* encapsulateTarget = GetFelmystEncapsulateTarget(bot);
    if (!encapsulateTarget || dynamic_cast<FelmystRunAwayFromEncapsulatedPlayerAction*>(action))
        return 1.0f;

    // A healer at one side stack is out of range of the other side stack.
    return dynamic_cast<ReachPartyMemberToHealAction*>(action) &&
        action->GetTarget() == encapsulateTarget ? 1.0f : 0.0f;
}

float FelmystPrioritizeDemonicVaporAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || !felmyst->IsFlying())
        return 1.0f;

    if (GetFelmystFogLaneToClear(bot, felmyst) != FogLane::None)
        return 1.0f;

    return IsFelmystLanding(felmyst) ? 1.0f : 0.0f;
}

float FelmystPrioritizeFogAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<FelmystMoveToSafeFogLaneAction*>(action))
    {
        return 1.0f;
    }

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst || !felmyst->IsFlying())
        return 1.0f;

    return IsFelmystFogMovementSuppressed(felmyst) ? 0.0f : 1.0f;
}

float FelmystFocusAttacksOnCharmedPlayerMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsDps(bot))
        return 1.0f;

    // The charmed player is still friendly to group members so is considered to be an invalid
    // target by bots. Blocking drop target allows a charmed player to be attacked.
    if (!dynamic_cast<DropTargetAction*>(action) && !dynamic_cast<DpsAssistAction*>(action))
        return 1.0f;

    return GetFelmystCharmedTarget(botAI) ? 0.0f : 1.0f;
}

// DoTs go only on Felmyst, because skeletons and charmed players die too quickly under the raid's
// damage for a DoT to pay off.
float FelmystDisableDotsOnAddsMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastDebuffSpellOnAttackerAction*>(action))
        return 1.0f;

    Unit* felmyst = GetEncounterBoss();
    if (!felmyst)
        return 1.0f;

    return action->GetTarget() == felmyst ? 1.0f : 0.0f;
}

// Eredar Twins

// Twins actions select every bot's target. Because the balcony Conflagration position is out of
// sight of the twins, stopping drop target keeps Conflagration-targeted bots in combat.
float EredarTwinsDisableDefaultTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    return dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
        dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
        dynamic_cast<DropTargetAction*>(action) ? 0.0f : 1.0f;
}

float EredarTwinsHoldDpsAtStartMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) ||
        dynamic_cast<EredarTwinsDpsPrioritizeSacrolashAction*>(action))
    {
        return 1.0f;
    }

    return IsEredarTwinsStartHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float EredarTwinsControlThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsHeal(bot) || !IsDpsHoldCandidate(bot, action))
        return 1.0f;

    if (dynamic_cast<EredarTwinsDpsPrioritizeSacrolashAction*>(action))
        return 1.0f;

    EredarTwinsThreatHolds const holds =
        AI_VALUE(EredarTwinsThreatHolds, "eredar twins threat holds");
    if (holds.sacrolash.IsEmpty() && holds.alythess.IsEmpty())
        return 1.0f;

    auto const isHeldTwin = [&holds](Unit* unit)
    {
        return unit && (unit->GetGUID() == holds.sacrolash || unit->GetGUID() == holds.alythess);
    };

    if (!isHeldTwin(action->GetTarget()) && !isHeldTwin(AI_VALUE(Unit*, "current target")))
        return 1.0f;

    return GetDpsHoldValue(bot, action);
}

float EredarTwinsControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (IsKillingSpree(bot, action))
    {
        // The phase 2 block is needed because Killing Spree puts the rogue in active Blaze range.
        Unit* sacrolash = FindSacrolash(bot);
        return !sacrolash || IsEredarTwinsConflagrationTarget(bot, FindAlythess(bot), sacrolash) ?
            0.0f : 1.0f;
    }

    if (dynamic_cast<CombatFormationMoveAction*>(action) ||
        dynamic_cast<AvoidAoeAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsRepositionAction(bot, action) || dynamic_cast<FollowAction*>(action))
    {
        return 0.0f;
    }

    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    // In phase 2, a reach or charge on the way to the stack would cross Alythess's tank positions.
    return PlayerbotAI::IsRanged(bot) || IsAlythessTank(bot) || !FindSacrolash(bot) ? 0.0f : 1.0f;
}

float EredarTwinsIsolateConflagrationMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    Unit* sacrolash = FindSacrolash(bot);
    if (!sacrolash)
        return 1.0f;

    ObjectGuid const conflagrationTargetGuid =
        GetEredarTwinsConflagrationTargetGuid(FindAlythess(bot), sacrolash);
    if (conflagrationTargetGuid.IsEmpty())
        return 1.0f;

    if (conflagrationTargetGuid == bot->GetGUID())
        return 0.0f;

    // If Sacrolash's victim is targeted by Conflagration, keep others from moving toward Sacrolash.
    Unit* victim = sacrolash->GetVictim();
    return victim && victim->GetGUID() == conflagrationTargetGuid ? 0.0f : 1.0f;
}

// M'uru

float MuruDisableDefaultTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (dynamic_cast<DpsAssistAction*>(action))
        return 0.0f;

    // As the designated Sentinel tank, when one is up, the first assist tank ignores other targets.
    if (dynamic_cast<TankAssistAction*>(action))
    {
        return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) &&
            FindThreatTarget(bot, "void sentinel") ? 0.0f : 1.0f;
    }

    if (!dynamic_cast<CastDebuffSpellOnAttackerAction*>(action))
        return 1.0f;

    // Secondary DoTs shouldn't be placed on Void Spawn, which have low HP and die very quickly.
    Unit* target = action->GetTarget();
    return target && target->GetEntry() == Id(SwpNpcs::NPC_VOID_SPAWN) ? 0.0f : 1.0f;
}

float MuruControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (dynamic_cast<SetBehindTargetAction*>(action))
        return 1.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        IsRepositionAction(bot, action) || dynamic_cast<FollowAction*>(action))
    {
        return 0.0f;
    }

    if (!dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();

    // The first assist tank is the designated Sentinel tank so is always permitted to reach them.
    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && target &&
        target->GetEntry() == Id(SwpNpcs::NPC_VOID_SENTINEL))
    {
        return 1.0f;
    }

    Unit* muru = GetEncounterBoss();
    if (!muru)
        return 1.0f;

    // Ranged stay stacked through phase 1. The DPS assignment action ensures targets are in range.
    if (PlayerbotAI::IsRanged(bot) && IsMuruPhaseActive(muru))
        return 0.0f;

    // Tanks keep M'uru selected during an attack hold only to stay in combat, so they shouldn't
    // move to it.
    if (target == muru && PlayerbotAI::IsTank(bot) && IsMuruHeldForBot(botAI, muru))
        return 0.0f;

    if (!IsMuruDarknessActive(muru))
        return 1.0f;

    // Moving into Darkness to pick up a target is permitted only for the main tank to pick up
    // Entropius if a phase transition happens during Darkness.
    if (target && IsMeleeTargetInMuruDarkness(muru, target))
    {
        if (target->GetEntry() != Id(SwpNpcs::NPC_ENTROPIUS) || !PlayerbotAI::IsTank(bot) ||
            !PlayerbotAI::IsMainTank(bot))
        {
            return 0.0f;
        }
    }
    else if (target &&
        target->GetExactDist2d(GetMuruHoldingPosition(bot)) < MURU_HOLDING_POSITION_RADIUS)
    {
        return 1.0f;
    }

    // Any other reach action during Darkness: tanks only, after the early window.
    return PlayerbotAI::IsTank(bot) && !IsMuruDarknessEarlyWindowActive(muru) ? 1.0f : 0.0f;
}

// A brief hold, on Entropius only (not adds), for ENTROPIUS_DPS_HOLD_MS at the start of phase 2.
float MuruHoldDpsOnEntropiusMultiplier::GetValueInEncounter(Action* action)
{
    if (PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!IsDpsHoldCandidate(bot, action) || dynamic_cast<MuruAssignDpsPriorityAction*>(action))
        return 1.0f;

    Unit* target = action->GetTarget();
    if (!target || target->GetEntry() != Id(SwpNpcs::NPC_ENTROPIUS))
        return 1.0f;

    return IsEntropiusDpsHoldActive(bot) ? GetDpsHoldValue(bot, action) : 1.0f;
}

// Unlike most DPS holds, this one covers tanks, because M'uru can't be tanked.
float MuruHoldDpsOnMuruMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) || dynamic_cast<MuruAssignDpsPriorityAction*>(action))
        return 1.0f;

    Unit* muru = GetEncounterBoss();
    if (!muru || action->GetTarget() != muru)
        return 1.0f;

    return IsMuruHeldForBot(botAI, muru) ? GetDpsHoldValue(bot, action) : 1.0f;
}

float MuruLetMagesStealSpellFuryMultiplier::GetValueInEncounter(Action* action)
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_HUNTER && botClass != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastPurgeAction*>(action) &&
        !dynamic_cast<CastTranquilizingShotAction*>(action))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    if (!target || target->GetEntry() != Id(SwpNpcs::NPC_SHADOWSWORD_FURY_MAGE))
        return 1.0f;

    return IsSpellFuryReservedForMages(target) ? 0.0f : 1.0f;
}

// M'uru turns unselectable when defeated, 9s before Entropius appears. If no adds are up during
// that period, bots switch to their non-combat engines. Keeping them in combat stops undesirable
// non-combat actions (e.g., healers using weak heals, tanks and DPS wasting mana healing).
float MuruHoldCombatThroughTransitionMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<DropTargetAction*>(action))
        return 1.0f;

    Unit* muru = GetEncounterBoss();
    if (!muru || !muru->IsAlive() || IsMuruPhaseActive(muru))
        return 1.0f;

    return FindThreatTarget(bot, "entropius") ? 1.0f : 0.0f;
}

// Kil'jaeden <The Deceiver>

float KiljaedenSingleTargetHandsMultiplier::GetValueInEncounter(Action* action)
{
    // The only Shaman spell classified as ActionThreatType::Aoe is Chain Lightning, which is a
    // strong single-target spell in addition to providing AoE damage.
    if (bot->getClass() == CLASS_SHAMAN)
        return 1.0f;

    if (!PlayerbotAI::IsDps(bot))
        return 1.0f;

    if (!dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) &&
        action->getThreatType() != Action::ActionThreatType::Aoe)
    {
        return 1.0f;
    }

    return GetKiljaedenHands(botAI).empty() ? 1.0f : 0.0f;
}

// With a tank for each Hand, only a Hand's own tank taunts it, and no hunter misdirects a Hand
// onto the main tank.
float KiljaedenHandsControlThreatMultiplier::GetValueInEncounter(Action* action)
{
    bool const isMainTankMisdirect = bot->getClass() == CLASS_HUNTER &&
        dynamic_cast<CastMisdirectionOnMainTankAction*>(action);
    if (!isMainTankMisdirect && !IsTauntAction(bot, action))
        return 1.0f;

    if (GetKiljaedenHands(botAI).empty() || !AreKiljaedenHandTanksAssigned(botAI))
        return 1.0f;

    if (isMainTankMisdirect)
        return 0.0f;

    if (dynamic_cast<CastChallengingShoutAction*>(action) ||
        dynamic_cast<CastChallengingRoarAction*>(action) ||
        dynamic_cast<CastRighteousDefenseAction*>(action))
    {
        return 0.0f;
    }

    std::optional<KiljaedenHand> const which = GetKiljaedenHandIdentity(action->GetTarget());
    if (!which)
        return 1.0f;

    // Any tank may taunt a Hand whose assigned tank is dead.
    Player* const handTank = GetKiljaedenHandTank(botAI, *which);
    return !handTank || handTank == bot ? 1.0f : 0.0f;
}

float KiljaedenDisableMainTankAssistMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!dynamic_cast<TankAssistAction*>(action))
        return 1.0f;

    Unit* kiljaeden = GetEncounterBoss();
    return kiljaeden && kiljaeden->GetVictim() == bot ? 0.0f : 1.0f;
}

float KiljaedenHoldDpsAtStartMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDpsHoldCandidate(bot, action) || !IsKiljaedenStartDpsHoldActive(botAI))
        return 1.0f;

    Unit* kiljaeden = GetEncounterBoss();
    if (!kiljaeden)
        return 1.0f;

    // Ranged are not held from attacking remaining Volatile Felfire Fiends.
    if (PlayerbotAI::IsRanged(bot) && action->GetTarget() != kiljaeden &&
        AI_VALUE(Unit*, "current target") != kiljaeden)
    {
        return 1.0f;
    }

    return GetDpsHoldValue(bot, action);
}

float KiljaedenControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    bool const isReachSpell = dynamic_cast<CastReachTargetSpellAction*>(action);
    bool const isTeleport = IsRepositionAction(bot, action) || IsKillingSpree(bot, action);
    if (!isReachSpell && !isTeleport && !dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (!GetEncounterBoss() && !AreKiljaedenHandsDefeated(bot))
        return 1.0f;

    // Charges go straight to their target, into Kil'jaeden's Knockback if he is in the way.
    if (isReachSpell)
    {
        Unit* target = action->GetTarget();
        return target && IsLineThroughKiljaedenKnockback(*bot, *target) ? 0.0f : 1.0f;
    }

    // Killing Spree teleports the rogue into Kil'jaeden's Knockback.
    if (isTeleport)
        return 0.0f;

    if (dynamic_cast<ReachTargetAction*>(action))
        return IsReachTargetHeld(action) ? 0.0f : 1.0f;

    return dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        dynamic_cast<FollowAction*>(action) ? 0.0f : 1.0f;
}

// Once the Hands are down, everyone but the tanks has a fixed position, and a reach goes straight
// to its target, possibly through Kil'jaeden's Knockback or into Fire Bloom or Armageddon.
bool KiljaedenControlMovementMultiplier::IsReachTargetHeld(Action* action)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    // Demo Locks in Metamorphosis leave their positions to melee Reflections they can reach
    // without crossing Kil'jaeden's Knockback.
    if (bot->getClass() == CLASS_WARLOCK && bot->HasAura(Id(SwpSpells::SPELL_METAMORPHOSIS)) &&
        dynamic_cast<ReachMeleeAction*>(action))
    {
        Unit* target = action->GetTarget();
        return !target || target->GetEntry() != Id(SwpNpcs::NPC_SINISTER_REFLECTION) ||
            IsMeleeBlockedByKiljaedenKnockback(*bot, *target);
    }

    return true;
}

float KiljaedenPrioritizeDarknessProtectionMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<KiljaedenStackForShieldOfTheBlueAction*>(action))
    {
        return 1.0f;
    }

    if (HasKiljaedenDragonAura(bot))
        return 1.0f;

    Unit* kiljaeden = GetEncounterBoss();
    return kiljaeden && IsKiljaedenCastingDarknessOfAThousandSouls(kiljaeden) ? 0.0f : 1.0f;
}

float KiljaedenControlDragonMultiplier::GetValueInEncounter(Action* action)
{
    if (!HasKiljaedenDragonAura(bot))
        return 1.0f;

    return dynamic_cast<KiljaedenDragonBuffAndProtectRaidAction*>(action) ||
        dynamic_cast<WipeAction*>(action) ? 1.0f : 0.0f;
}
