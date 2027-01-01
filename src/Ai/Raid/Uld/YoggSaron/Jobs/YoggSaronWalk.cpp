/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronWalk.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "YoggSaronPortals.h"
#include "YoggSaronSara.h"
#include "YoggSaronState.h"
#include <algorithm>

namespace UldYoggSaron
{
namespace
{
void StandUp(Player* bot) { bot->RemoveAurasByType(SPELL_AURA_FEIGN_DEATH); }

bool ForgetsWalk(YoggSaronWalkLatch const& latch, uint32 now)
{
    return latch.gaveUpMs ? getMSTimeDiff(latch.gaveUpMs, now) >= ULDUAR_YOGG_SARON_WALK_RETRY_MS
                          : getMSTimeDiff(latch.lastAskedMs, now) >= ULDUAR_YOGG_SARON_WALK_GIVE_UP_MS;
}
}

bool YoggSaronWalker::GoTo(Position const& spot)
{
    return _standing.Give(bot,
                          [&]
                          {
                              StandUp(bot);
                              return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(),
                                            spot.GetPositionZ(), false, false, false, true,
                                            MovementPriority::MOVEMENT_FORCED, true, false);
                          });
}

bool YoggSaronWalker::GoNear(Position const& spot)
{
    return _standing.Give(bot,
                          [&]
                          {
                              StandUp(bot);
                              return MoveNear(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(),
                                              spot.GetPositionZ(), sPlayerbotAIConfig.ContactDistance,
                                              MovementPriority::MOVEMENT_FORCED);
                          });
}

bool YoggSaronWalker::GoAnew(Position const& spot)
{
    TakeOverWalk(bot, spot);
    YoggSaronReleaseStalledWalk(bot);
    return GoTo(spot);
}

bool YoggSaronFighter::GoTo(Position const& spot, bool dodgeDue)
{
    auto const order = [&]
    {
        StandUp(bot);
        return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                      false, true, MovementPriority::MOVEMENT_FORCED, true, false);
    };
    return dodgeDue ? order() : _standing.Give(bot, order);
}

bool YoggSaronWalkMakingProgress(Player* bot, char const* node, Position const& destination)
{
    uint32 const now = getMSTime();
    float const distance = bot->GetExactDist(destination);
    std::vector<YoggSaronWalkLatch>& latches = Mine(bot).walks[node];
    std::erase_if(latches, [now](YoggSaronWalkLatch const& known) { return ForgetsWalk(known, now); });

    auto latch = std::ranges::find_if(latches, [&](YoggSaronWalkLatch const& known)
                                      { return known.destination.GetExactDist(destination) < 1.0f; });
    if (latch == latches.end())
        latch = latches.insert(latch, YoggSaronWalkLatch{destination, distance, now, now});

    bool const arrived = distance <= ULDUAR_YOGG_SARON_WALK_ARRIVED_RADIUS;
    bool const pushedOff = !arrived && latch->bestDistance <= ULDUAR_YOGG_SARON_WALK_ARRIVED_RADIUS;
    latch->lastAskedMs = now;

    if (!latch->gaveUpMs && (arrived || pushedOff || distance < latch->bestDistance))
    {
        latch->bestDistance = distance;
        latch->lastProgressMs = now;
    }
    else if (!latch->gaveUpMs && getMSTimeDiff(latch->lastProgressMs, now) >= ULDUAR_YOGG_SARON_WALK_GIVE_UP_MS)
        latch->gaveUpMs = now;

    return !latch->gaveUpMs;
}

bool YoggSaronWalkGaveUp(Player* bot, char const* node, Position const& destination)
{
    YoggSaronMine const* mine = MineOf(bot);
    if (!mine)
        return false;

    auto const walks = mine->walks.find(node);
    return walks != mine->walks.end() &&
           std::ranges::any_of(walks->second, [&](YoggSaronWalkLatch const& latch)
                               { return latch.gaveUpMs && latch.destination.GetExactDist(destination) < 1.0f; });
}

// 2D on purpose: the booked walk stores the ground height it pathed to, not the z we asked for.
void TakeOverWalk(Player* bot, Position const& destination)
{
    LastMovement& last = BookedWalk(bot);
    if (last.lastMoveShort.GetExactDist2d(destination) > 1.0f)
        last.clear();
}

void YoggSaronReleaseStalledWalk(Player* bot)
{
    LastMovement& last = BookedWalk(bot);
    if (bot->isMoving() || !last.msTime || getMSTimeDiff(last.msTime, getMSTime()) <= ULDUAR_YOGG_SARON_WALK_STALL_MS)
        return;

    last.clear();
}

bool BodyInTheWay(Player* bot)
{
    if (!AiOf(bot)->CanMove() || !YoggSaronEncounterActive(bot) || !OnPlatformLevel(bot))
        return false;

    Unit* target = CurrentTargetOf(bot);
    if (!target || !target->IsAlive() ||
        EdgeFromMiddle(target) < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS)
        return false;

    bool const inReach = PlayerbotAI::IsMelee(bot)
                             ? bot->IsWithinMeleeRange(target)
                             : bot->IsWithinCombatRange(target, sPlayerbotAIConfig.SpellDistance);
    return !inReach && !YoggSaronRouteClearOfBody(bot, target->GetPositionX(), target->GetPositionY()) &&
           YoggSaronPastPhase1(bot) && !YoggSaronOwnsPortalWalk(bot) && !YoggSaronHandoverState(bot).clearing;
}

bool WalkRoundBody(YoggSaronWalker& legs, Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    Position waypoint;
    if (!target || !target->IsAlive() || !YoggSaronBodyDetour(bot, target->GetPosition(), waypoint))
        return false;

    if (YoggSaronWalkMeetsDeathRay(bot, waypoint.GetPositionX(), waypoint.GetPositionY()))
        return YoggSaronHoldWalkForDeathRay(bot);

    if (!YoggSaronWalkMakingProgress(bot, "detour", waypoint))
        return false;

    return legs.GoNear(waypoint);
}
}
