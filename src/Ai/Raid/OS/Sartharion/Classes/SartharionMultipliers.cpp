/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionMultipliers.h"

#include "Action.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "SartharionCommon.h"
#include "SartharionDefensives.h"
#include "SartharionDodges.h"
#include "SartharionDrakes.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionWindows.h"

#include <string>

using namespace OsSartharion;

namespace
{
constexpr float AREA_TAUNT_RADIUS = 10.0f;
constexpr float AREA_TAUNT_MARGIN = 2.0f;

bool AreaTauntReaches(Player* bot, Unit* unit)
{
    if (!OnThePlatform(bot))
        return false;

    float const reach = AREA_TAUNT_RADIUS + bot->GetLeewayBonusRadius() + unit->GetCombatReach() + AREA_TAUNT_MARGIN;
    return bot->GetExactDist(unit) <= reach;
}
}

float SartharionMainTankTargetMultiplier::GetValue(Action* action)
{
    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    if (!state.encounterActive || !PlayerbotAI::IsMainTank(bot))
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && target != state.boss ? 0.0f : 1.0f;
}

float SartharionOffTankBossMultiplier::GetValue(Action* action)
{
    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    if (!state.encounterActive || !PlayerbotAI::IsAssistTank(bot))
        return 1.0f;

    Unit* target = action->GetTarget();
    if (target && target == state.boss)
        return 0.0f;

    bool const leavesDrakes = LeavesDrakesToOffTank(bot);
    if (target && IsDrakeEntry(target->GetEntry()) &&
        (leavesDrakes || (dynamic_cast<CastSpellAction*>(action) && DrakeTauntWasted(bot, target))))
        return 0.0f;

    std::string const name = action->getName();
    bool const areaTaunt = name == "challenging shout" || name == "challenging roar";
    bool const allyTaunt = name == "righteous defense";
    if (!areaTaunt && !allyTaunt)
        return 1.0f;

    auto const taunted = [&](Unit* unit)
    { return areaTaunt ? AreaTauntReaches(bot, unit) : target && unit->GetVictim() == target; };

    if (state.boss && taunted(state.boss))
        return 0.0f;

    if (leavesDrakes)
        for (Unit* drake : LandedDrakes(bot))
            if (taunted(drake))
                return 0.0f;

    return 1.0f;
}

float SartharionRearFlankMultiplier::GetValue(Action* action)
{
    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    if (!state.encounterActive)
        return 1.0f;

    if (dynamic_cast<SetBehindTargetAction*>(action))
    {
        Unit* current = AI_VALUE(Unit*, "current target");
        return current && IsDrakeEntry(current->GetEntry()) ? 0.0f : 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && (target == state.boss || IsDrakeEntry(target->GetEntry())) ? 0.0f : 1.0f;
}

float SartharionBossReachMultiplier::GetValue(Action* action)
{
    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    if (!state.encounterActive || !state.boss)
        return 1.0f;

    if (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot) && !IsOffTank(bot))
        return 1.0f;

    return action->GetTarget() == state.boss ? 0.0f : 1.0f;
}

float SartharionMainTankForbearanceMultiplier::GetValue(Action* action)
{
    if (bot->getClass() != CLASS_PALADIN)
        return 1.0f;

    std::string const name = action->getName();
    if (name != "lay on hands" && name != "lay on hands on party")
        return 1.0f;

    Unit* target = action->GetTarget();
    if (target == bot && PlayerbotAI::IsMainTank(bot) && LastTankDefensiveHeld(bot))
        return 0.0f;

    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    return tank && target == tank && DivineProtectionKeptForTorment(tank) ? 0.0f : 1.0f;
}

float SartharionThreatBrakeMultiplier::GetValue(Action* action)
{
    if (!action || dynamic_cast<CastHealingSpellAction*>(action) || !SartharionThreatBraked(bot))
        return 1.0f;

    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    if (!state.encounterActive || !state.boss)
        return 1.0f;

    Unit* target = action->GetTarget();
    Unit* aimed = target ? target : AI_VALUE(Unit*, "current target");
    if (aimed == state.boss)
        return 0.0f;

    if (!IsRaidAreaDamage(botAI, action, _splash))
        return 1.0f;

    bool const nearBoss = bot->GetExactDist2d(state.boss) <= SARTHARION_AREA_THREAT_REACH ||
                          (aimed && aimed->GetExactDist2d(state.boss) <= SARTHARION_AREA_THREAT_REACH);
    return nearBoss ? 0.0f : 1.0f;
}

float SartharionHealerTormentMultiplier::GetValue(Action* action)
{
    if (!action || !HealerHoldsDamage(bot))
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && bot->IsValidAttackTarget(target) ? 0.0f : 1.0f;
}

float SartharionWhelpSplashMultiplier::GetValue(Action* action)
{
    if (!action || dynamic_cast<CastHealingSpellAction*>(action) || !WhelpSplashHeld(bot) ||
        !IsRaidAreaDamage(botAI, action, _splash))
    {
        return 1.0f;
    }

    Unit* target = action->GetTarget();
    return LooseWhelpNear(bot, target ? target : AI_VALUE(Unit*, "current target")) ? 0.0f : 1.0f;
}
