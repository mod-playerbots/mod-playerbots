/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleHazards.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Map.h"
#include "Playerbots.h"
#include <algorithm>
#include <limits>
#include <utility>

using namespace EncounterHelpers;

namespace UldRazorscale
{
namespace
{
constexpr int BENDS = 3;
constexpr std::size_t WAYS_TRIED = 4;
constexpr float NO_WAY = std::numeric_limits<float>::max();

using Flames = std::vector<Creature*>;

struct Stop
{
    Point at;
    float left = NO_WAY;
};

Flames const& FlamesOf(Player* bot)
{
    return Once(ViewOf(bot).flames, [bot] { return CreaturesNear(bot, UNIT_DEVOURING_FLAME); });
}

Creature* NearestFlame(Player* bot, float radius)
{
    auto const away = [bot](Creature* flame) { return bot->GetExactDist2d(flame); };
    return Lowest(FlamesOf(bot), [&](Creature* flame) { return away(flame) <= radius; }, away);
}

bool Burns(Flames const& flames, Point at, float radius)
{
    return std::ranges::any_of(
        flames, [&](Creature* flame) { return flame->GetExactDist2d(at.x, at.y) < radius; });
}

bool Crosses(Flames const& flames, Point from, Point to, float radius)
{
    Position const start(from.x, from.y);
    Position const end(to.x, to.y);
    return std::ranges::any_of(
        flames, [&](Creature* flame) { return SegmentCrossesCircle(start, end, {flame->GetPosition(), radius}); });
}

bool HoldsAdds(Player* bot)
{
    Unit* boss = PlayerbotAI::IsMainTank(bot) ? ViewOf(bot).boss : nullptr;
    if (!boss || !IsAirborne(boss))
        return false;

    Unit* target = CurrentTargetOf(bot);
    return !target || target->GetVictim() == bot;
}

float FlameClearRadius(Player* bot)
{
    auto const scale = [bot] { return HoldsAdds(bot) ? DEVOURING_FLAME_AIRBORNE_TANK_SCALE : 1.0f; };
    return DEVOURING_FLAME_CLEAR_RADIUS * Once(ViewOf(bot).flameScale, scale);
}

Unit* PatientOf(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(Unit*, "party member to heal");
}

float WalkReach(Player* bot, Unit* to)
{
    char const* range = to->IsFriendlyTo(bot) ? "heal" : PlayerbotAI::IsRanged(bot) ? "spell" : "melee";
    return AiOf(bot)->GetRange(range) + bot->GetCombatReach() + to->GetCombatReach();
}

bool FlameBefore(Player* bot, Unit* to)
{
    if (!to || FlamesOf(bot).empty())
        return false;

    float const reach = WalkReach(bot, to);
    return Distance(At(bot), At(to)) > reach &&
           FlameOnTheWay(bot, Ahead(At(to), Bearing(At(to), At(bot)), reach));
}

Unit* BreatherFor(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!boss || IsAirborne(boss) || PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        return nullptr;

    bool const mayBreathe =
        RazorscaleBossHelper::IsGroundPhaseFor(boss) || boss->HasUnitState(UNIT_STATE_CASTING);
    return mayBreathe ? boss : nullptr;
}

bool CrossesHerFront(Stance const& her, Point from, Point to)
{
    auto const offFront = [&her](Point at)
    { return std::remainder(Bearing(her.at, at) - her.facing, 2.0f * RAID_PI); };
    float const start = offFront(from);
    float const end = offFront(to);
    return InArc(her, to, FLAME_BREATH_CONE_DEG) ||
           (start * end < 0.0f && std::abs(start) + std::abs(end) < RAID_PI);
}

std::vector<Point> WaysRound(Player* bot, Unit* to)
{
    Flames const& flames = FlamesOf(bot);
    Unit* breather = BreatherFor(bot);
    std::optional<Stance> const her = breather ? std::optional(StanceOf(breather)) : std::nullopt;
    auto const open = [&](Point from, Point end)
    { return !Crosses(flames, from, end, DEVOURING_FLAME_CLEAR_RADIUS) && !(her && CrossesHerFront(*her, from, end)); };

    float const reach = WalkReach(bot, to);
    std::vector<Stop> stops;
    for (float bearing : Fan(Bearing(At(to), At(bot)), RAID_PI / 8.0f, 8))
        if (Point const stand = Ahead(At(to), bearing, reach); !Burns(flames, stand, DEVOURING_FLAME_STEP_CLEAR))
            stops.push_back({stand, 0.0f});

    std::size_t const stands = stops.size();
    for (Creature* flame : flames)
        for (float bearing : Fan(0.0f, RAID_PI / 4.0f, 4))
            if (Point const bend = Ahead(At(flame), bearing, DEVOURING_FLAME_STAND_CLEAR);
                !Burns(flames, bend, DEVOURING_FLAME_CLEAR_RADIUS))
                stops.push_back({bend});

    for (int bend = 0; bend < BENDS; ++bend)
        for (std::size_t i = stands; i < stops.size(); ++i)
            for (Stop const& next : stops)
            {
                float const left = Distance(stops[i].at, next.at) + next.left;
                if (left < stops[i].left && open(stops[i].at, next.at))
                    stops[i].left = left;
            }

    Point const from = At(bot);
    std::erase_if(stops,
                  [&](Stop const& stop)
                  {
                      bool const standsOnBend = stop.left > 0.0f && Distance(from, stop.at) < 1.0f;
                      return stop.left == NO_WAY || standsOnBend || !open(from, stop.at);
                  });
    std::ranges::sort(stops, {},
                      [from](Stop const& stop)
                      { return std::pair(stop.left > 0.0f, Distance(from, stop.at) + stop.left); });

    std::vector<Point> ways;
    for (Stop const& stop : stops)
        ways.push_back(stop.at);
    return ways;
}

std::vector<Creature*> CloseSentinels(Player* bot)
{
    std::vector<Creature*> sentinels = CreaturesNear(bot, UNIT_DARK_RUNE_SENTINEL);
    std::erase_if(sentinels,
                  [bot](Creature* sentinel) { return bot->GetDistance2d(sentinel) >= SENTINEL_AVOID_RADIUS; });
    return sentinels;
}

bool IsWhirling(Creature* sentinel)
{
    return sentinel->HasAura(SPELL_SENTINEL_WHIRLWIND) || sentinel->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
}
}

bool NearFlame(Player* bot, Point spot) { return Burns(FlamesOf(bot), spot, DEVOURING_FLAME_STAND_CLEAR); }

bool FlameOnTheWay(Player* bot, Point to) { return Crosses(FlamesOf(bot), At(bot), to, FlameClearRadius(bot)); }

Creature* FlameToLeave(Player* bot)
{
    return ViewOf(bot).boss ? NearestFlame(bot, FlameClearRadius(bot)) : nullptr;
}

bool LeaveFlame(RazorscaleMove& act, Player* bot)
{
    Creature* flame = FlameToLeave(bot);
    if (!flame)
        return false;

    Flames const& flames = FlamesOf(bot);
    std::optional<Point> const leg = act.Leg();
    if (leg && !Burns(flames, *leg, DEVOURING_FLAME_CLEAR_RADIUS))
        return false;

    constexpr float TURN = RAID_PI / 8.0f;
    constexpr int TURNS_PER_SIDE = 4;
    float const clear = FlameClearRadius(bot);
    float const step =
        clear - bot->GetExactDist2d(flame) + DEVOURING_FLAME_STEP_CLEAR - DEVOURING_FLAME_CLEAR_RADIUS;
    for (float radius : {clear, DEVOURING_FLAME_CLEAR_RADIUS})
        for (float bearing : Fan(flame->GetAngle(bot), TURN, TURNS_PER_SIDE))
        {
            Point to = Ahead(At(bot), bearing, step);
            float z = bot->GetPositionZ();
            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                                bot->GetPositionZ(), to.x, to.y, z) ||
                Burns(flames, to, radius))
                continue;

            MoveOutcome const outcome = act.StartLeg(to, z, true);
            bool const startsAfterCast = outcome == MoveOutcome::Duplicate && bot->IsMovementPreventedByCasting();
            if (outcome == MoveOutcome::Issued || startsAfterCast)
                return true;
        }

    return act.MoveAway(flame, step);
}

bool FlameNearby(Player* bot) { return NearestFlame(bot, DEVOURING_FLAME_GENERIC_REACH) != nullptr; }

bool FlameBeforeTarget(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return FlameBefore(bot, target) || (target && PlayerbotAI::IsMelee(bot) && bot->IsWithinMeleeRange(target) &&
                                        FlameOnTheWay(bot, SetBehindSpot(bot, target)));
}

bool FlameBeforePatient(Player* bot) { return FlameBefore(bot, PatientOf(bot)); }

bool RoundFlamesDue(Player* bot)
{
    if (!ViewOf(bot).boss || FlamesOf(bot).empty())
        return false;

    Unit* to = PlayerbotAI::IsHeal(bot) ? PatientOf(bot) : CurrentTargetOf(bot);
    if (!FlameBefore(bot, to) || !to->IsAlive() || IsAirborne(to))
        return false;

    bool const hits = PlayerbotAI::IsMelee(bot) && bot->IsWithinMeleeRange(to);
    bool const holdsAdds = FlameClearRadius(bot) > DEVOURING_FLAME_CLEAR_RADIUS;
    return !hits && !holdsAdds && !FlameToLeave(bot);
}

bool GoRoundFlames(RazorscaleMove& act, Player* bot)
{
    if (!RoundFlamesDue(bot))
        return act.LetGo();

    std::optional<Point> const leg = act.Leg();
    if (leg && !FlameOnTheWay(bot, *leg))
        return false;

    std::vector<Point> const ways =
        WaysRound(bot, PlayerbotAI::IsHeal(bot) ? PatientOf(bot) : CurrentTargetOf(bot));
    for (std::size_t i = 0; i < std::min(WAYS_TRIED, ways.size()); ++i)
    {
        MoveOutcome const outcome = act.StartLeg(ways[i], bot->GetPositionZ(), false);
        if (outcome == MoveOutcome::Issued)
            return true;
        if (outcome == MoveOutcome::Duplicate && (bot->isMoving() || bot->IsMovementPreventedByCasting()))
            return false;
    }

    return act.LetGo();
}

bool SentinelTooClose(Player* bot)
{
    return PlayerbotAI::IsRanged(bot) && ViewOf(bot).boss && !CloseSentinels(bot).empty();
}

bool LeaveSentinels(RazorscaleMove& act, Player* bot)
{
    if (!SentinelTooClose(bot))
        return false;

    bool movedAway = false;
    for (Unit* sentinel : CloseSentinels(bot))
        movedAway = act.MoveAway(sentinel, SENTINEL_AVOID_RADIUS) || movedAway;

    return movedAway;
}

Unit* WhirlwindToLeave(Player* bot)
{
    bool const dodges = !PlayerbotAI::IsTank(bot) && ViewOf(bot).boss;
    return dodges ? NearestTo(bot, CloseSentinels(bot), &IsWhirling) : nullptr;
}

bool LeaveWhirlwind(RazorscaleMove& act, Player* bot)
{
    Unit* sentinel = WhirlwindToLeave(bot);
    return sentinel && act.MoveAway(sentinel, SENTINEL_AVOID_RADIUS);
}

bool InFlameBreath(Player* bot)
{
    Unit* boss = BreatherFor(bot);
    return boss && IsBotInFrontalCone(bot, boss, Radians(FLAME_BREATH_CONE_DEG), FLAME_BREATH_RANGE);
}

bool LeaveFlameBreath(RazorscaleMove& act, Player* bot)
{
    if (!InFlameBreath(bot))
        return false;

    Position const to = GetPositionOutsideFrontalCone(bot, ViewOf(bot).boss, Radians(FLAME_BREATH_CONE_DEG));
    return act.MoveTo(bot->GetMapId(), to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), false, false, false,
                      true, MovementPriority::MOVEMENT_COMBAT);
}
}
