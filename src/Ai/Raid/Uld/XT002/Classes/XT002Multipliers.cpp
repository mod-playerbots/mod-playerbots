/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Multipliers.h"

#include "AttackAction.h"
#include "BurstCooldowns.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "PaladinActions.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "RaidCombatHelpers.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldActions.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "UldTriggers.h"
#include "VehicleActions.h"
#include "WarlockActions.h"
#include "XT002Common.h"
#include "XT002Threat.h"

#include <set>
#include <string>

using namespace EncounterHelpers;
using namespace UldXT002;

float XT002BurstWindowMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    Facts const& facts = _facts.Get(action,
                                    [this, action]
                                    {
                                        std::string const name = action->getName();
                                        Facts result;
                                        result.burst = IsBurstCooldownAction(name) && !IsManaReturnCooldown(bot, name);
                                        result.lust = name == "bloodlust" || name == "heroism";
                                        return result;
                                    });
    if (!facts.burst)
        return 1.0f;

    uint32 now = getMSTime();
    if (now != cachedAtMs || !cachedAtMs)
    {
        cachedAtMs = now;
        cachedValue = EvaluateWindow();
    }

    return (facts.lust ? cachedValue.allowLust : cachedValue.allowAll) ? 1.0f : 0.0f;
}

XT002BurstWindowMultiplier::Window XT002BurstWindowMultiplier::EvaluateWindow()
{
    Unit* xt002 = GetXT002(botAI);
    if (!xt002)
        return {true, true};

    if (IsXT002HeartbreakActive(bot, xt002))
        return {true, true};

    bool const hardMode = IsXT002HardModeActive(botAI);

    if (GetXT002ExposedHeart(botAI))
    {
        return {hardMode, hardMode};
    }

    if (xt002->GetHealthPct() < ULDUAR_XT002_FINAL_PUSH_HP_PCT)
        return {true, true};

    return {false, false};
}

float XT002TargetGuardMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    Facts const& facts = _facts.Get(
        action,
        [action]
        {
            static std::set<std::string> const encounterMovers = {"xt002 raid position action",
                                                                  "xt002 debuff carrier action",
                                                                  "xt002 avoid hazard action", "xt002 bomb heal action"};
            static std::set<std::string> const retargets = {"xt002 set dps priority action",
                                                            "xt002 pummeller taunt action",
                                                            "xt002 redirect threat action"};

            std::string const name = action->getName();
            Facts result;
            result.movement = dynamic_cast<MovementAction*>(action) != nullptr;
            result.attack = dynamic_cast<AttackAction*>(action) != nullptr;
            result.genericRedirect = dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
                                     dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action);
            result.genericAvoidAoe = dynamic_cast<AvoidAoeAction*>(action) != nullptr;
            result.reachSpell = dynamic_cast<CastReachTargetSpellAction*>(action) != nullptr;
            result.immunitySpell =
                dynamic_cast<CastDivineShieldAction*>(action) || dynamic_cast<CastIceBlockAction*>(action);
            result.dpsAssist = dynamic_cast<DpsAssistAction*>(action) != nullptr;
            result.tankAssist = dynamic_cast<TankAssistAction*>(action) != nullptr;
            result.heal = dynamic_cast<CastHealingSpellAction*>(action) ||
                          dynamic_cast<XT002BombCarrierHealAction*>(action);
            result.encounterMover = encounterMovers.count(name) != 0;
            result.retarget = retargets.count(name) != 0;
            return result;
        });

    bool carryingKnown = false;
    bool carrying = false;
    auto const carryingDebuff = [&]() -> bool
    {
        if (!carryingKnown)
        {
            carrying =
                bot->HasAura(GetXT002SearingLightSpellId(bot)) || bot->HasAura(GetXT002GravityBombSpellId(bot));
            carryingKnown = true;
        }

        return carrying;
    };

    bool const gapCloser = facts.reachSpell && carryingDebuff();

    bool const purgingImmunity = facts.immunitySpell && carryingDebuff();

    bool const genericPicker = (facts.dpsAssist && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot)) ||
                               (facts.tankAssist && PlayerbotAI::IsTank(bot));

    bool pinnedMover = false;
    if (facts.movement && !facts.attack &&
        (PlayerbotAI::IsRangedDps(bot) || PlayerbotAI::IsHeal(bot) || carryingDebuff()))
        pinnedMover = !facts.encounterMover;

    Unit* currentTarget = nullptr;
    bool heartHit = false;
    if (!IsXT002HardModeActive(botAI) && !facts.movement && !facts.heal)
    {
        currentTarget = AI_VALUE(Unit*, "current target");
        if (currentTarget && currentTarget->GetEntry() == NPC_HEART_OF_DECONSTRUCTOR)
            heartHit = !facts.retarget;
    }

    bool const standDown = facts.genericRedirect || facts.genericAvoidAoe || purgingImmunity || genericPicker ||
                           pinnedMover || gapCloser;
    if (!standDown && !heartHit)
        return 1.0f;

    Unit* xt002 = GetXT002(botAI);
    if (!xt002)
        return 1.0f;

    if (standDown && xt002->IsInCombat())
        return 0.0f;

    if (!heartHit)
        return 1.0f;

    Unit* heart = GetXT002ExposedHeart(botAI);
    if (!heart || heart->GetHealthPct() > ULDUAR_XT002_HEART_SAFE_HP_PCT)
        return 1.0f;

    return currentTarget == heart ? 0.0f : 1.0f;
}

float XT002ThreatBrakeMultiplier::GetValue(Action* action)
{
    if (!action || !IsRaidDpsBot(bot) || GetDpsHoldValue(bot, action) > 0.0f ||
        dynamic_cast<CastHealingSpellAction*>(action) || dynamic_cast<CastSoulshatterAction*>(action))
        return 1.0f;

    Unit* target = action->GetTarget();
    Unit* aimed = target ? target : AI_VALUE(Unit*, "current target");
    if (aimed && aimed->GetEntry() == NPC_XT002)
        return IsXT002ThreatBraked(bot, aimed) ? 0.0f : 1.0f;

    if (!IsRaidAreaDamage(botAI, action, _splash))
        return 1.0f;

    Unit* xt002 = GetXT002(botAI);
    if (!xt002 || IsXT002Submerged(xt002) || !IsXT002ThreatBraked(bot, xt002))
        return 1.0f;

    bool const reaches = xt002->GetExactDist2d(bot) <= ULDUAR_XT002_AREA_THREAT_REACH ||
                         (aimed && xt002->GetExactDist2d(aimed) <= ULDUAR_XT002_AREA_THREAT_REACH);
    return reaches ? 0.0f : 1.0f;
}
