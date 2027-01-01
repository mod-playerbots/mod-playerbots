/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronSkulls.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "Playerbots.h"
#include "YoggSaronSkullWalk.h"
#include <algorithm>
#include <cmath>

namespace UldYoggSaron
{
namespace
{
constexpr float PI = static_cast<float>(M_PI);

struct Heading
{
    float at = 0.0f;
    uint32 seen = 0;
};

uint32 SkullsSeen(std::vector<Position> const& skulls, Position const& from, float heading)
{
    return static_cast<uint32>(
        std::ranges::count_if(skulls,
                              [&](Position const& skull)
                              {
                                  float const bearing = std::atan2(skull.GetPositionY() - from.GetPositionY(),
                                                                   skull.GetPositionX() - from.GetPositionX());
                                  return YoggSaronHeadingGap(bearing, heading) < PI / 2.0f;
                              }));
}

Heading AngledHeading(std::vector<Position> const& skulls, Position const& from, float targetBearing)
{
    float const straight = Position::NormalizeOrientation(targetBearing);
    Heading best{straight, SkullsSeen(skulls, from, straight)};

    int32 const steps =
        static_cast<int32>(ULDUAR_YOGG_SARON_SKULL_TARGET_TURN / ULDUAR_YOGG_SARON_SKULL_TARGET_STEP + 0.5f);
    for (int32 step = 1; best.seen && step <= steps; ++step)
        for (float const turn :
             {step * ULDUAR_YOGG_SARON_SKULL_TARGET_STEP, -step * ULDUAR_YOGG_SARON_SKULL_TARGET_STEP})
        {
            float const heading = Position::NormalizeOrientation(targetBearing + turn);
            if (uint32 const seen = SkullsSeen(skulls, from, heading); seen < best.seen)
                best = {heading, seen};
        }

    return best;
}

Heading FreeHeading(std::vector<Position> const& skulls, Player* bot)
{
    float const current = bot->GetOrientation();
    uint32 const now = SkullsSeen(skulls, *bot, current);
    Heading best{current, now};
    for (uint32 i = 0; i < ULDUAR_YOGG_SARON_SKULL_HEADINGS; ++i)
    {
        float const heading = 2.0f * PI * i / ULDUAR_YOGG_SARON_SKULL_HEADINGS;
        uint32 const seen = SkullsSeen(skulls, *bot, heading);
        if (seen < best.seen || (seen == best.seen && seen < now &&
                                 YoggSaronHeadingGap(current, heading) < YoggSaronHeadingGap(current, best.at)))
            best = {heading, seen};
    }

    return best;
}

std::vector<YoggSaronSkullWalk::Point> PathAhead(Player* bot)
{
    std::vector<YoggSaronSkullWalk::Point> path = {{bot->GetPositionX(), bot->GetPositionY()}};
    Movement::MoveSpline const& spline = *bot->movespline;
    if (!spline.Finalized())
        for (int32 i = spline._currentSplineIdx() + 1; i <= spline._Spline().last(); ++i)
            path.push_back({spline._Spline().getPoint(i).x, spline._Spline().getPoint(i).y});

    return path;
}

void WalkSideways(Player* bot)
{
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE ||
        bot->HasUnitState(UNIT_STATE_CHARGING | UNIT_STATE_NOT_MOVE) || bot->IsNonMeleeSpellCast(false, false, true))
        return;

    std::vector<YoggSaronSkullWalk::Point> const ahead = PathAhead(bot);
    if (ahead.size() < 2)
        return;

    std::vector<Position> skulls =
        YoggSaronSkullsWithin(bot, YoggSaronSkullWalk::GAZE_RANGE + YoggSaronSkullWalk::LOOK_AHEAD_YD);
    std::vector<YoggSaronSkullWalk::Point> points;
    for (Position const& skull : skulls)
        points.push_back({skull.GetPositionX(), skull.GetPositionY()});

    Unit* target = CurrentTargetOf(bot);
    bool const aimed = target && target->IsAlive();
    std::optional<YoggSaronSkullWalk::Plan> const plan = YoggSaronSkullWalk::Best(
        points, ahead, bot->GetOrientation(), aimed ? std::optional<float>(bot->GetAngle(target)) : std::nullopt);
    if (!plan)
        return;

    G3D::Vector3 const end = bot->movespline->FinalDestination();
    bot->GetMotionMaster()->Clear();
    bot->GetMotionMaster()->MovePoint(0, end.x, end.y, end.z, FORCED_MOVEMENT_NONE, 0.0f, 0.0f, true, false);
    if (bot->movespline->Finalized())
        return;

    Movement::MoveSpline::MySpline const& spline = bot->movespline->_Spline();
    Movement::PointsArray path;
    for (int32 i = spline.first(); i <= spline.last(); ++i)
        path.push_back(spline.getPoint(i));

    bot->StopMoving();
    bot->SetOrientation(plan->heading);
    bot->SendMovementFlagUpdate();

    Movement::MoveSplineInit walk(bot);
    walk.MovebyPath(path);
    walk.SetOrientationFixed(true);
    if (aimed)
    {
        std::erase_if(skulls, [&end](Position const& skull)
                      { return skull.GetExactDist2d(end.x, end.y) > ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS; });
        Position const goal(end.x, end.y);
        walk.SetFacing(AngledHeading(skulls, goal, goal.GetAngle(target)).at);
    }

    walk.Launch();
}
}

std::vector<Position> YoggSaronSkullsWithin(Player* bot, float range)
{
    std::vector<Position> found;
    for (Creature* skull : LivingAround(bot, {NPC_LAUGHING_SKULL}, range))
        if (bot->GetExactDist2d(skull) <= range)
            found.push_back(skull->GetPosition());

    return found;
}

std::size_t YoggSaronSkullsInArc(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::skullsInArc,
                  [bot]
                  {
                      std::vector<Position> const skulls =
                          YoggSaronSkullsWithin(bot, ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS);
                      return static_cast<std::size_t>(std::ranges::count_if(
                          skulls, [bot](Position const& skull) { return bot->HasInArc(PI, &skull); }));
                  });
}

bool YoggSaronFacingClearOfSkulls(std::vector<Position> const& skulls, Position const& from, Position const& target)
{
    return !AngledHeading(skulls, from, from.GetAngle(&target)).seen;
}

bool SkullsInView(Player* bot) { return YoggSaronOnBrainLevel(bot) && YoggSaronSkullsInArc(bot); }

bool TurnFromSkulls(YoggSaronWalker& /*legs*/, Player* bot)
{
    if (bot->isMoving())
    {
        WalkSideways(bot);
        return false;
    }

    std::vector<Position> const skulls = YoggSaronSkullsWithin(bot, ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS);
    if (skulls.empty())
        return false;

    Unit* target = CurrentTargetOf(bot);
    bool const aimed = target && target->IsAlive();
    Heading const best = aimed ? AngledHeading(skulls, *bot, bot->GetAngle(target)) : FreeHeading(skulls, bot);
    if (best.seen < SkullsSeen(skulls, *bot, bot->GetOrientation()))
        TurnTo(bot, best.at);

    return false;
}
}
