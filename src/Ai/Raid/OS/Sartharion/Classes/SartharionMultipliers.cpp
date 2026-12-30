/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionMultipliers.h"
#include "Action.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "RaidRows.h"
#include "SartharionDefensives.h"
#include "SartharionFight.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include <algorithm>
#include <string>

namespace OsSartharion
{
namespace
{
constexpr float AREA_TAUNT_RADIUS = 10.0f;
constexpr float AREA_TAUNT_MARGIN = 2.0f;
constexpr float BOSS_SPLASH_REACH = 30.0f;
constexpr float DRAKE_SPLASH_REACH = 15.0f;

bool AreaTauntReaches(Player* bot, Unit* unit)
{
    float const reach = AREA_TAUNT_RADIUS + bot->GetLeewayBonusRadius() + unit->GetCombatReach() + AREA_TAUNT_MARGIN;
    return OnThePlatform(bot) && bot->GetExactDist(unit) <= reach;
}

bool TauntWasted(Player* bot, Unit* drake)
{
    return drake->GetVictim() == bot || drake->GetDiminishing(DIMINISHING_TAUNT) >= DIMINISHING_LEVEL_TAUNT_IMMUNE;
}

Unit* AimedAt(Player* bot, Action* action)
{
    Unit* target = action->GetTarget();
    return target ? target : CurrentTargetOf(bot);
}
}

bool VetoMainTankTarget(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    FightView const& view = ViewOf(bot);
    Unit* target = view.active && PlayerbotAI::IsMainTank(bot) ? action->GetTarget() : nullptr;
    if (!target || target != view.boss)
        return target;

    return target->GetVictim() == bot && EncounterElapsedMs(bot) < PULL_FALLBACK_MS &&
           dynamic_cast<CastSpellAction*>(action);
}

bool VetoOffTankTaunts(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    FightView const& view = ViewOf(bot);
    if (!view.active || !PlayerbotAI::IsAssistTank(bot))
        return false;

    Unit* target = action->GetTarget();
    bool const leavesDrakes = LeavesDrakesToOffTank(bot);
    if (target == view.boss)
        return true;

    if (IsDrake(target) && (leavesDrakes || (dynamic_cast<CastSpellAction*>(action) && TauntWasted(bot, target))))
        return true;

    std::string const name = action->getName();
    bool const areaTaunt = name == "challenging shout" || name == "challenging roar";
    if (!areaTaunt && name != "righteous defense")
        return false;

    auto const taunted = [&](Unit* unit)
    { return areaTaunt ? AreaTauntReaches(bot, unit) : target && unit->GetVictim() == target; };
    return taunted(view.boss) ||
           (leavesDrakes && std::any_of(view.landed.begin(), view.landed.end(), taunted));
}

bool VetoRearFlank(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    FightView const& view = ViewOf(bot);
    if (!view.active)
        return false;

    if (dynamic_cast<SetBehindTargetAction*>(action))
        return IsDrake(CurrentTargetOf(bot));

    Unit* target = action->GetTarget();
    return target == view.boss || IsDrake(target);
}

bool VetoBossReach(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    FightView const& view = ViewOf(bot);
    return view.active && (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || IsOffTank(bot)) &&
           action->GetTarget() == view.boss;
}

bool VetoForbearance(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    std::string const name = action->getName();
    if (name != "lay on hands" && name != "lay on hands on party")
        return false;

    Unit* target = action->GetTarget();
    if (target == bot && PlayerbotAI::IsMainTank(bot) && LastTankDefensiveHeld(bot))
        return true;

    Player* tank = MainTankOf(bot);
    return tank && target == tank && DivineProtectionKeptForTorment(tank);
}

bool VetoThreat(Player* bot, Action* action, RaidSplashCache& splash)
{
    FightView const& view = ViewOf(bot);
    bool const bossHeld = BossThreatBraked(bot);
    Unit* drake = BrakedDrake(bot);
    if ((!bossHeld && !drake) || !view.active || dynamic_cast<CastHealingSpellAction*>(action))
        return false;

    Unit* aimed = AimedAt(bot, action);
    if ((bossHeld && aimed == view.boss) || (drake && aimed == drake))
        return true;

    auto const inReach = [&](Unit* held, float reach)
    { return bot->GetExactDist2d(held) <= reach || (aimed && aimed->GetExactDist2d(held) <= reach); };
    bool const splashes =
        (bossHeld && inReach(view.boss, BOSS_SPLASH_REACH)) || (drake && inReach(drake, DRAKE_SPLASH_REACH));
    return splashes && IsRaidAreaDamage(AiOf(bot), action, splash);
}

bool VetoTormentedHealer(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    if (!PlayerbotAI::IsHeal(bot) || !UnderTorment(bot) || !SartharionStateOf(bot).loneOffTank)
        return false;

    Unit* target = action->GetTarget();
    return target && bot->IsValidAttackTarget(target);
}

bool VetoWhelpSplash(Player* bot, Action* action, RaidSplashCache& splash)
{
    return !dynamic_cast<CastHealingSpellAction*>(action) && SplashSparesWhelps(bot) &&
           IsRaidAreaDamage(AiOf(bot), action, splash) && WhelpInSplash(bot, AimedAt(bot, action));
}
}
