/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Targets.h"
#include "EncounterHelpers.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "XT002Tanks.h"
#include "XT002Threat.h"

namespace UldXT002
{
namespace
{
constexpr float SWITCH_MARGIN = 10.0f;

std::vector<uint32> KillOrder(Player* bot)
{
    bool const hardMode = IsXT002HardModeActive(AiOf(bot));
    if (ViewOf(bot).tank)
    {
        XT002TankRoles const& roles = TankRolesOf(bot);
        std::vector<uint32> order;
        if (roles.pummeller == bot && roles.holder != bot)
            order.push_back(PB_NPC_XT002_PUMMELLER);

        if (hardMode)
            order.push_back(NPC_HEART_OF_DECONSTRUCTOR);

        order.push_back(NPC_XT002);
        return order;
    }

    if (hardMode)
        return {NPC_HEART_OF_DECONSTRUCTOR, PB_NPC_XT002_LIFE_SPARK, NPC_XS013_SCRAPBOT,
                PB_NPC_XT002_BOOMBOT,       PB_NPC_XT002_PUMMELLER,  NPC_XT002};

    return {PB_NPC_XT002_LIFE_SPARK, NPC_XS013_SCRAPBOT,         PB_NPC_XT002_BOOMBOT,
            PB_NPC_XT002_PUMMELLER,  NPC_HEART_OF_DECONSTRUCTOR, NPC_XT002};
}

bool SparkUp(Player* bot)
{
    return Once(ViewOf(bot).sparkUp,
                [bot] { return GetUldUnitByEntry(AiOf(bot), PB_NPC_XT002_LIFE_SPARK) != nullptr; });
}

bool MayAttack(Player* bot, Unit* unit)
{
    if (!unit || !unit->IsAlive() || !Selectable(unit))
        return false;

    XT002View const& view = ViewOf(bot);
    float const yards = unit->GetExactDist2d(bot);
    float const reach = view.melee ? ULDUAR_XT002_MELEE_ENGAGE_RANGE : ULDUAR_XT002_RANGED_ENGAGE_RANGE;
    bool const hittable = (view.tank || yards <= reach) && !Evading(unit);
    switch (unit->GetEntry())
    {
        case PB_NPC_XT002_LIFE_SPARK:
            return hittable;
        case NPC_XS013_SCRAPBOT:
        case PB_NPC_XT002_PUMMELLER:
            return hittable && LeftItsPile(view.xt002, unit);
        case PB_NPC_XT002_BOOMBOT:
            return hittable && LeftItsPile(view.xt002, unit) && !view.melee &&
                   yards >= ULDUAR_XT002_BOOMBOT_AVOID_RADIUS;
        case NPC_HEART_OF_DECONSTRUCTOR:
            return unit->HasAura(SPELL_XT002_EXPOSED_HEART) && !SparkUp(bot) &&
                   (IsXT002HardModeActive(AiOf(bot)) || unit->GetHealthPct() > ULDUAR_XT002_HEART_SAFE_HP_PCT);
        default:
            return !Submerged(view.xt002);
    }
}

Unit* PickOf(Player* bot, uint32 entry)
{
    XT002View const& view = ViewOf(bot);
    if (entry == NPC_XT002)
        return view.xt002;

    if (entry == NPC_HEART_OF_DECONSTRUCTOR)
        return view.heart;

    Unit* pick = nullptr;
    for (Unit* add : view.npcs)
        if (add->GetEntry() == entry && MayAttack(bot, add) &&
            (!pick || add->GetExactDist2d(bot) + SWITCH_MARGIN < pick->GetExactDist2d(bot)))
            pick = add;

    return pick;
}

Unit* TargetOf(Player* bot)
{
    Unit* current = CurrentTargetOf(bot);
    for (uint32 entry : KillOrder(bot))
    {
        if (current && current->GetEntry() == entry && MayAttack(bot, current))
            return current;

        Unit* pick = PickOf(bot, entry);
        if (MayAttack(bot, pick))
            return pick;
    }

    return nullptr;
}

bool BrakedOn(Player* bot, Unit* target) { return target->GetEntry() == NPC_XT002 && ThreatBraked(bot, target); }
}

bool TargetsXT002(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->GetEntry() == NPC_XT002;
}

bool HasTargetToKeep(Player* bot)
{
    return AiOf(bot)->GetState() == BOT_STATE_COMBAT && MayAttack(bot, CurrentTargetOf(bot));
}

bool KillOrderDue(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    if (!view.engaged)
        return false;

    Unit* target = TargetOf(bot);
    return target && (BrakedOn(bot, target) || CurrentTargetOf(bot) != target ||
                      (view.melee && !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)));
}

bool AttackKillOrder(RaidTankAction& fighter, Player* bot)
{
    if (!KillOrderDue(bot))
        return false;

    Unit* target = TargetOf(bot);
    if (!BrakedOn(bot, target))
        return fighter.Attack(target);

    bool const selected = EncounterHelpers::SelectTarget(AiOf(bot), target);
    EncounterHelpers::StopAttackingTarget(bot, target);
    return selected;
}
}
