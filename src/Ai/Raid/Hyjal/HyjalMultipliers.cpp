/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HyjalMultipliers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "HyjalActions.h"
#include "HyjalHelpers.h"
#include "ReachTargetActions.h"
#include "ShamanActions.h"

using namespace HyjalHelpers;
using namespace EncounterHelpers;

float HyjalDelayDpsCooldownsMultiplier::GetValue(Action* action)
{
    // The map and engine are checked because this multiplier is not a HyjalEncounterMultiplier, and
    // it cannot be because it includes trash suppression.
    if (botAI->GetState() == BOT_STATE_NON_COMBAT || bot->GetMapId() != HYJAL_MAP_ID)
        return 1.0f;

    if (!IsDpsCooldownAction(bot, action))
        return 1.0f;

    // Suppress Bloodlust/Heroism during all trash waves. It's blown on cooldown otherwise.
    std::optional<uint32> const bossId = GetBossInProgress(bot, HYJAL_MAP_ID);
    if (!bossId)
    {
        return dynamic_cast<CastBloodlustAction*>(action) ||
            dynamic_cast<CastHeroismAction*>(action) ? 0.0f : 1.0f;
    }

    // For all bosses, hold cooldowns until 95%. Also hold if the boss is not on the bot's threat
    // list, which likely means the bot was just resurrected.
    Unit* boss = GetHyjalBoss(bot, static_cast<HyjalBosses>(*bossId));
    return !boss || boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

float HyjalDisableDisperseAndTankFaceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    if (dynamic_cast<SetBehindTargetAction*>(action))
        return 1.0f;

    if (HasProtectionOfElune(bot))
        return 1.0f;

    std::optional<uint32> const bossId = GetBossInProgress(bot, HYJAL_MAP_ID);
    if (!bossId)
        return 1.0f;

    switch (static_cast<HyjalBosses>(*bossId))
    {
        case HyjalBosses::DATA_RAGE_WINTERCHILL:
        case HyjalBosses::DATA_ANETHERON:
        case HyjalBosses::DATA_KAZROGAL:
        case HyjalBosses::DATA_ARCHIMONDE:
            return 0.0f;
        default:
            return 1.0f;
    }
}

float HyjalSuppressAssistTankPullThreatMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    return IsAssistTankPullHoldActive(bot) ? 0.0f : 1.0f;
}

// Rage Winterchill

float RageWinterchillMeleeControlAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsMelee(bot))
        return 1.0f;

    bool const isAvoidAoe = dynamic_cast<AvoidAoeAction*>(action);

    if (!isAvoidAoe &&
        !dynamic_cast<ReachTargetAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action) &&
        !dynamic_cast<SetBehindTargetAction*>(action))
    {
        return 1.0f;
    }

    if (!IsNearDeathAndDecay(botAI, DEATH_AND_DECAY_CONTROL_RADIUS))
        return 1.0f;

    if (isAvoidAoe)
        return 0.0f;

    Unit* winterchill = GetEncounterBoss();
    if (!winterchill || winterchill->GetVictim() == bot)
        return 1.0f;

    return PlayerbotAI::IsMainTank(bot) ? 1.0f : 0.0f;
}

float RageWinterchillRangedControlAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsRanged(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (dynamic_cast<RageWinterchillRangedGetOutOfDeathAndDecayAction*>(action) ||
        dynamic_cast<AttackAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AvoidAoeAction*>(action))
        return 0.0f;

    return IsNearDeathAndDecay(botAI, DEATH_AND_DECAY_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

// Anetheron

float AnetheronDisableAssistTargetingMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (dynamic_cast<DpsAssistAction*>(action))
        return 0.0f;

    return !dynamic_cast<TankAssistAction*>(action) || IsInfernalTank(bot) ? 1.0f : 0.0f;
}

// Keep non-Infernal tanks from inadvertently grabbing aggro with Consecration, Thunder Clap, etc.
float AnetheronAvoidAccidentalInfernalAggroMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsAoeThreatAction(bot, action))
        return 1.0f;

    Unit* infernal = GetNearestInfernal(botAI);
    if (!infernal || infernal->GetExactDist2d(bot) > INFERNAL_AOE_THREAT_HOLD_RADIUS)
        return 1.0f;

    return IsInfernalTank(bot) ? 1.0f : 0.0f;
}

float AnetheronInfernalTargetRunToPositionMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AnetheronBringInfernalToInfernalTankAction*>(action))
        return 1.0f;

    Unit* anetheron = GetEncounterBoss();
    if (!anetheron || anetheron->GetVictim() == bot)
        return 1.0f;

    if (IsInfernalTank(bot))
        return 1.0f;

    return GetInfernoTarget(anetheron) == bot || GetInfernalTargetingBot(botAI) ? 0.0f : 1.0f;
}

float AnetheronControlMisdirectionMultiplier::GetValueInEncounter(Action* action)
{
    return bot->getClass() == CLASS_HUNTER &&
        dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ? 0.0f : 1.0f;
}

// Kaz'rogal

float KazrogalControlLowManaMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsKazrogalManaUser(botAI) || bot->getClass() == CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AttackAction*>(action))
        return 1.0f;

    if (dynamic_cast<KazrogalMoveAwayFromGroupAction*>(action))
        return 1.0f;

    Unit* kazrogal = GetEncounterBoss();
    if (!kazrogal || kazrogal->GetVictim() == bot)
        return 1.0f;

    return KazrogalMoveAwayFromGroupAction::IsBelowManaThreshold(context) ? 0.0f : 1.0f;
}

// Healers on the arc reach for a heal target only within the leash.
float KazrogalLeashHealerReachMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<ReachPartyMemberToHealAction*>(action))
        return 1.0f;

    if (!PlayerbotAI::IsRanged(bot) ||
        KazrogalMoveAwayFromGroupAction::IsBelowManaThreshold(context))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && AI_VALUE(ObjectGuid, "kaz'rogal healer reach target") == target->GetGUID() ?
        1.0f : 0.0f;
}

float KazrogalKeepAspectOfTheViperActiveMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_HUNTER)
        return 1.0f;

    if (!dynamic_cast<CastAspectOfTheHawkAction*>(action) &&
        !dynamic_cast<CastAspectOfTheWildAction*>(action) &&
        !dynamic_cast<CastAspectOfTheDragonhawkAction*>(action) &&
        !dynamic_cast<CastAspectOfTheCheetahAction*>(action) &&
        !dynamic_cast<CastAspectOfThePackAction*>(action) &&
        !dynamic_cast<CastAspectOfTheMonkeyAction*>(action))
    {
        return 1.0f;
    }

    return bot->GetPower(POWER_MANA) <= MARK_REJOIN_MANA ? 0.0f : 1.0f;
}

// Azgalor

float AzgalorDisableAssistTargetingAndPositioningMultiplier::GetValueInEncounter(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (!dynamic_cast<DpsAssistAction*>(action) &&
        !dynamic_cast<TankAssistAction*>(action) &&
        !dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<AvoidAoeAction*>(action))
    {
        return 1.0f;
    }

    // Set behind is still disabled in Rain of Fire (in AzgalorMeleeDpsControlAvoidanceMultiplier).
    return dynamic_cast<SetBehindTargetAction*>(action) ? 1.0f : 0.0f;
}

float AzgalorDoomedBotPrioritizePositioningMultiplier::GetValueInEncounter(Action* action)
{
    if (!IsDoomed(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    return dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<AzgalorMoveToDoomguardTankAction*>(action) ? 1.0f : 0.0f;
}

float AzgalorMeleeDpsControlAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (IsDoomed(bot))
        return 1.0f;

    if (dynamic_cast<AzgalorMeleeManeuverThroughFireAction*>(action) ||
        dynamic_cast<AzgalorAssignDpsPriorityAction*>(action))
    {
        return 1.0f;
    }

    return IsNearRainOfFire(botAI, RAIN_OF_FIRE_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

float AzgalorRangedControlAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!PlayerbotAI::IsRanged(bot))
        return 1.0f;

    if (!dynamic_cast<MovementAction*>(action))
        return 1.0f;

    if (IsDoomed(bot))
        return 1.0f;

    if (dynamic_cast<AzgalorRangedGetOutOfRainOfFireAction*>(action) ||
        dynamic_cast<AzgalorAssignDpsPriorityAction*>(action))
    {
        return 1.0f;
    }

    return IsNearRainOfFire(botAI, RAIN_OF_FIRE_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

// Archimonde

float ArchimondeControlDoomfireAvoidanceMultiplier::GetValueInEncounter(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<ArchimondeAvoidDoomfireAction*>(action) ||
        dynamic_cast<ArchimondeKeepAirBurstAwayFromTankAction*>(action))
    {
        return 1.0f;
    }

    // A healer may cross Doomfire to reach a heal target out of range.
    if (PlayerbotAI::IsHeal(bot) && dynamic_cast<ReachPartyMemberToHealAction*>(action))
        return 1.0f;

    // An attack only faces the target, except the tank's positioning, which moves Archimonde.
    if (dynamic_cast<AttackAction*>(action) &&
        !dynamic_cast<HyjalMainTankPositionBossAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<AvoidAoeAction*>(action))
        return 0.0f;

    if (HasProtectionOfElune(bot))
        return 1.0f;

    return IsNearDoomfire(botAI, DOOMFIRE_CONTROL_RADIUS) ? 0.0f : 1.0f;
}

float ArchimondeKeepTremorTotemMultiplier::GetValueInEncounter(Action* action)
{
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

    Unit* archimonde = GetEncounterBoss();
    if (!archimonde || archimonde->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
        return 1.0f;

    return !HasProtectionOfElune(bot) ? 0.0f : 1.0f;
}
