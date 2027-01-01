/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidRows.h"
#include "GameObject.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidFight.h"
#include "Timer.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>

namespace RaidRows
{
namespace
{
struct WalkingPass
{
    Player const* bot = nullptr;
    uint32 tick = 0;
};

thread_local WalkingPass walkingPass;
}

void RaidRowBuilder::KeepStandingWalk(char const* name) const
{
    namespace Rules = RaidEncounterRules;
    _builder.Exclusive(name, Rules::Role::Any, Rule<&WalkGoesOn>, Rules::Family::Attack);
    _builder.Block(name, Rules::Role::Any, Rule<&WalkGoesOn>, 0, _movers);
}

bool ResolveStand(Player* bot, Stand const& stand, float& x, float& y, float& z)
{
    x = stand.at.x;
    y = stand.at.y;
    z = stand.z.value_or(bot->GetPositionZ());
    if (stand.z)
        return true;

    float const ground = bot->GetMapWaterOrGroundLevel(x, y, z);
    if (ground > INVALID_HEIGHT)
        z = ground;

    return bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                          bot->GetPositionZ(), x, y, z, stand.forced);
}

PlayerbotAI* AiOf(Player* bot) { return GET_PLAYERBOT_AI(bot); }

Unit* CurrentTargetOf(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(Unit*, "current target");
}

bool WalkGoesOn(Player* bot) { return walkingPass.bot == bot && walkingPass.tick == WorldTick(); }

uint32 StandingWalk::Booked(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(LastMovement&, "last movement").msTime;
}

bool StandingWalk::Note(Player* bot, uint32 before, bool given)
{
    uint32 const booked = Booked(bot);
    if (booked != before)
        _order = booked;

    if (!given && booked && booked == _order && bot->isMoving() && AiOf(bot)->CanMove())
        walkingPass = {bot, WorldTick()};

    return given;
}

bool RaidPickTrigger::IsActive()
{
    Unit* pick = _pick(bot);
    return pick && (AI_VALUE(Unit*, "current target") != pick || RaidPetOffPick(botAI, pick));
}

bool RaidMoveAction::Execute(Event /*event*/)
{
    std::optional<Stand> const stand = _where(bot);
    return stand && _standing.Give(bot, [&] { return Go(*stand); });
}

bool RaidWalkAction::Execute(Event /*event*/)
{
    return bot->GetInstanceId() && _standing.Give(bot, [this] { return _walk(*this, bot); });
}

bool RaidWalkAction::WalkTo(Position const& dest, MovementPriority priority, bool lessDelay)
{
    return MoveTo(bot->GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false, false, false,
                  false, priority, lessDelay);
}

MoveOutcome RaidWalkAction::TakeFirst(std::vector<Position> const& stands, std::size_t attempts)
{
    for (std::size_t i = 0; i < std::min(attempts, stands.size()); ++i)
    {
        MoveOutcome const outcome =
            TryMoveTo(bot->GetMapId(), stands[i].GetPositionX(), stands[i].GetPositionY(), stands[i].GetPositionZ(),
                      false, false, true, false, MovementPriority::MOVEMENT_COMBAT, true);
        if (outcome != MoveOutcome::NoPath)
            return outcome;
    }

    return MoveOutcome::NoPath;
}

bool RaidWalkAction::Take(std::vector<Position> const& stands, std::size_t attempts)
{
    MoveOutcome const outcome = TakeFirst(stands, attempts);
    return outcome != MoveOutcome::NoPath && outcome != MoveOutcome::NotAllowed;
}

void RaidWalkAction::BreakPinningCast()
{
    if (bot->IsMovementPreventedByCasting())
        botAI->RequestSpellInterrupt();
}

LastMovement& RaidWalkAction::Booked() { return AI_VALUE(LastMovement&, "last movement"); }

void RaidWalkAction::ReleaseStalledWalk(uint32 stallMs)
{
    LastMovement& last = Booked();
    if (!bot->isMoving() && last.msTime && getMSTimeDiff(last.msTime, getMSTime()) > stallMs)
        last.clear();
}

bool RaidWalkAction::LetGo()
{
    _standing.Forget();
    return false;
}

bool RaidPortalAction::Execute(Event /*event*/)
{
    GameObject* portal = _portal(bot);
    if (!portal)
        return false;

    if (!portal->IsWithinDistInMap(bot, portal->GetInteractionDistance()))
        return MoveTo(portal, 0.0f, MovementPriority::MOVEMENT_COMBAT);

    WorldPacket data(CMSG_GAMEOBJ_USE);
    data << portal->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(data);
    return true;
}

bool RaidTankAction::Execute(Event /*event*/)
{
    return _standing.Give(bot, [this] { return _hold(*this, bot); });
}

void RaidTankAction::Face(Unit* target)
{
    if (bot->GetVictim() != target)
        Attack(target);
    else if (bot->GetTarget() != target->GetGUID())
        bot->SetSelection(target->GetGUID());
}

void RaidTankAction::Leave(Unit* target)
{
    if (!target || (bot->GetVictim() != target && AI_VALUE(Unit*, "current target") != target))
        return;

    bot->AttackStop();
    context->GetValue<Unit*>("current target")->Set(nullptr);
}

bool RaidTankAction::StandStill()
{
    if (bot->isMoving())
    {
        bot->StopMoving();
        AI_VALUE(LastMovement&, "last movement").clear();
    }
    return false;
}

bool RaidPickAction::Execute(Event /*event*/)
{
    Unit* target = _pick(bot);
    if (!target)
        return false;

    bool const attacked = AttackDirect(target);
    if (_after)
        _after(bot, target);

    return attacked;
}
}
