/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyBattleRez.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "LastMovementValue.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>

namespace UldIronAssembly
{
namespace
{
constexpr uint32 REBIRTH_RANKS[] = {48477, 26994, 20748, 20747, 20742, 20739, 20484};

struct RezStep
{
    bool due = false;
    std::optional<Position> walkTo;
};

uint32 RebirthReady(Player* druid)
{
    if (druid->getClass() != CLASS_DRUID)
        return 0;

    auto const rank = std::ranges::find_if(REBIRTH_RANKS, [druid](uint32 spellId) { return druid->HasSpell(spellId); });
    SpellInfo const* info = rank != std::end(REBIRTH_RANKS) ? sSpellMgr->GetSpellInfo(*rank) : nullptr;
    return info && !druid->GetSpellHistory()->HasCooldown(*rank) &&
                   static_cast<int32>(druid->GetPower(POWER_MANA)) >=
                       info->CalcPowerCost(druid, info->GetSchoolMask())
               ? *rank
               : 0;
}

bool BeingRaised(Player* bot, Player* body)
{
    return std::ranges::any_of(
        Raid(bot),
        [body](Player* member)
        {
            Spell const* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            return spell && spell->m_targets.GetUnitTargetGUID() == body->GetGUID() &&
                   (spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT) ||
                    spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_RESURRECT_NEW));
        });
}

bool CanRaise(Player* member)
{
    return member && member->IsAlive() && AiOf(member) && !PlayerbotAI::IsTank(member) && InHall(member) &&
           !PowerLeftMs(member) && RebirthReady(member);
}

RezPlan FindRez(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!bot->GetGroup() || !view.empowered)
        return {};

    std::vector<Player*> bodies;
    uint32 ready = 0;
    for (Player* tank : Here(bot))
    {
        if (!AiOf(tank) || !PlayerbotAI::IsTank(tank))
            continue;

        if (tank->IsAlive())
            ready += SwappedOut(tank, view.members.steelbreaker) ? 0 : 1;
        else if (tank->getDeathState() != DeathState::Corpse || tank->HasPlayerFlag(PLAYER_FLAGS_GHOST))
            continue;
        else if (tank->isResurrectRequested() || tank->GetUInt32Value(PLAYER_SELF_RES_SPELL) || BeingRaised(bot, tank))
            ++ready;
        else if (InHall(tank))
            bodies.push_back(tank);
    }

    if (ready >= 2 || bodies.empty())
        return {nullptr, nullptr, false};

    if (IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot))
    {
        Player* druid = ObjectAccessor::GetPlayer(*bot, state->rezDruid);
        Player* tank = ObjectAccessor::GetPlayer(*bot, state->rezTank);
        if (CanRaise(druid) && std::ranges::count(bodies, tank))
            return {druid, tank};
    }

    RezPlan plan;
    for (Player* druid : Raid(bot))
        if (CanRaise(druid))
            for (Player* body : bodies)
                if (!plan.druid || druid->GetExactDist2d(body) < plan.druid->GetExactDist2d(plan.tank))
                    plan = {druid, body};

    return plan;
}

RezPlan const& RezPlanOf(Player* bot)
{
    return Once(ViewOf(bot).rez, [bot] { return FindRez(bot); });
}

bool MeltdownNear(Player* bot, Position const& spot, uint32 withinMs, float radius)
{
    return std::ranges::any_of(Raid(bot),
                               [&](Player* member)
                               {
                                   uint32 const leftMs = member != bot ? PowerLeftMs(member) : 0;
                                   return leftMs && leftMs <= withinMs && member->GetExactDist2d(spot) < radius;
                               });
}

RezStep NextRezStep(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (bot->getClass() != CLASS_DRUID || view.tank || !view.active)
        return {};

    RezPlan const& plan = RezPlanOf(bot);
    if (plan.druid != bot)
        return {};

    float const distance = bot->GetExactDist2d(plan.tank);
    bool const inReach = distance <= ULDUAR_IRON_ASSEMBLY_REBIRTH_CAST_REACH;
    RezStep step;
    bool held = false;
    if (inReach && bot->IsWithinLOSInMap(plan.tank))
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(RebirthReady(bot));
        held = MeltdownNear(bot, *bot, ULDUAR_IRON_ASSEMBLY_MELTDOWN_STEP_OUT_MS + (info ? info->CalcCastTime(bot) : 0),
                            ULDUAR_IRON_ASSEMBLY_MELTDOWN_DANGER_RADIUS);
    }
    else
    {
        step.walkTo = inReach ? plan.tank->GetPosition()
                              : Toward(*plan.tank, *bot, ULDUAR_IRON_ASSEMBLY_REBIRTH_WALK_REACH);
        held = MeltdownNear(bot, *step.walkTo, ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS,
                            ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE);
    }

    step.due = !held;
    return step;
}
}

void UpdateRez(IronAssemblyEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !ViewOf(bot).empowered)
        return;

    RezPlan const& plan = RezPlanOf(bot);
    if (!plan.needed && state.rezDruid.IsEmpty())
        return;

    state.rezDruid = plan.druid ? plan.druid->GetGUID() : ObjectGuid::Empty;
    state.rezTank = plan.tank ? plan.tank->GetGUID() : ObjectGuid::Empty;
}

bool RezDue(Player* bot) { return NextRezStep(bot).due; }

bool RaiseTank(RaidWalkAction& walker, Player* bot)
{
    RezStep const next = NextRezStep(bot);
    if (!next.due)
        return walker.LetGo();

    LastMovement& booked = walker.Booked();
    if (next.walkTo)
    {
        std::optional<Position> const step = RouteStep(bot, *next.walkTo);
        if (!step)
            return walker.LetGo();

        auto const walk = [&]()
        {
            return walker.TryMoveTo(bot->GetMapId(), step->GetPositionX(), step->GetPositionY(), step->GetPositionZ(),
                                    false, false, false, true, MovementPriority::MOVEMENT_COMBAT, true);
        };
        MoveOutcome outcome = walk();
        if (outcome == MoveOutcome::Duplicate && !bot->isMoving())
        {
            booked.clear();
            outcome = walk();
        }

        return outcome == MoveOutcome::Issued;
    }

    if (bot->isMoving())
    {
        if (booked.priority == MovementPriority::MOVEMENT_FORCED)
            return false;

        bot->StopMoving();
        booked.clear();
    }

    PlayerbotAI* botAI = AiOf(bot);
    uint32 const rebirth = RebirthReady(bot);
    botAI->RemoveShapeshift();
    return rebirth && botAI->CastSpell(rebirth, RezPlanOf(bot).tank);
}
}
