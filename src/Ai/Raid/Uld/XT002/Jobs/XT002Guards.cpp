/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Guards.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "PaladinActions.h"
#include "RogueActions.h"
#include "UldHardMode.h"
#include "XT002Targets.h"
#include <set>
#include <string>

namespace Family = RaidEncounterRules::Family;

namespace UldXT002
{
namespace
{
bool HoldsBurst(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    if (!view.xt002 || view.heartbreak)
        return false;

    return view.heart ? !IsXT002HardModeActive(AiOf(bot))
                      : view.xt002->GetHealthPct() >= ULDUAR_XT002_FINAL_PUSH_HP_PCT;
}

bool AtHeartFloor(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    return view.xt002 && view.heart && view.heart->GetHealthPct() <= ULDUAR_XT002_HEART_SAFE_HP_PCT &&
           CurrentTargetOf(bot) == view.heart;
}
}

float XT002BurstWindow::GetValue(Action* action)
{
    bool const bursts =
        action &&
        _bursts.Get(action, [this, action] { return EncounterHelpers::IsDpsCooldownAction(bot, action); });
    return bursts && HoldsBurst(bot) ? 0.0f : 1.0f;
}

XT002TargetGuard::Facts XT002TargetGuard::Sort(Player* bot, Action* action)
{
    static std::set<std::string> const encounterMovers = {"xt002 raid position action", "xt002 debuff carrier action",
                                                          "xt002 avoid hazard action", "xt002 bomb heal action"};
    static std::set<std::string> const spareHeart = {"xt002 set dps priority action", "xt002 pummeller taunt action",
                                                     "xt002 redirect threat action", "xt002 bomb carrier heal action"};

    std::string const name = action->getName();
    RaidEncounterRules::FamilyMask const family = ClassifyAction(bot, action);
    bool const moves = family & Family::AnyMovement;

    Facts facts;
    facts.always = (family & Family::AvoidAoe) || dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
                   dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action);
    facts.carrying = (family & Family::Charge) || dynamic_cast<CastDivineShieldAction*>(action) ||
                     dynamic_cast<CastIceBlockAction*>(action);
    facts.dpsPicker = family & Family::DpsAssist;
    facts.tankPicker = family & Family::TankAssist;
    facts.mover = moves && !(family & Family::Attack) && !encounterMovers.count(name);
    facts.guarded = facts.always || facts.carrying || facts.dpsPicker || facts.tankPicker || facts.mover;
    facts.hits = !moves && !dynamic_cast<CastHealingSpellAction*>(action) && !spareHeart.count(name);
    return facts;
}

float XT002TargetGuard::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    Facts const& facts = _facts.Get(action, [this, action] { return Sort(bot, action); });
    bool const hits = facts.hits && !IsXT002HardModeActive(AiOf(bot));
    if (!facts.guarded && !hits)
        return 1.0f;

    XT002View const& view = ViewOf(bot);
    bool const standDown = facts.always || (facts.carrying && view.Carrying()) ||
                           (facts.dpsPicker && !view.tank && (!view.heal || HasTargetToKeep(bot))) ||
                           (facts.tankPicker && view.tank) ||
                           (facts.mover && (view.rangedDps || view.heal || view.Carrying()));
    return (standDown && view.engaged) || (hits && AtHeartFloor(bot)) ? 0.0f : 1.0f;
}
}
