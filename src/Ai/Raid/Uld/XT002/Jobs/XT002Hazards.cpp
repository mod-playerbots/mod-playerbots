/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Hazards.h"
#include "XT002State.h"

namespace UldXT002
{
namespace
{
constexpr int CLEAR_DIRECTIONS = 8;
constexpr float CLEAR_STEP = 3.0f;
constexpr float CLEAR_SEARCH_MARGIN = 5.0f;
constexpr float CLEAR_KEEP_SLACK = 1.0f;

std::vector<Berth> HazardBerths(Player* bot, float puddleYards)
{
    XT002View const& view = ViewOf(bot);
    std::vector<Berth> berths;
    for (Creature* hazard : InYard(bot, {PB_NPC_XT002_BOOMBOT, PB_NPC_XT002_VOID_ZONE}))
        if (hazard->GetEntry() == PB_NPC_XT002_BOOMBOT && view.melee)
            berths.emplace_back(At(hazard), ULDUAR_XT002_BOOMBOT_AVOID_RADIUS);
        else if (hazard->GetEntry() == PB_NPC_XT002_VOID_ZONE && !view.Carrying())
            berths.emplace_back(At(hazard), puddleYards);

    return berths;
}

bool InBerth(std::vector<Berth> const& berths, Point at)
{
    return std::ranges::any_of(berths,
                               [at](Berth const& berth) { return Distance(berth.first, at) < berth.second; });
}
}

bool HazardDodgeDue(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    return view.xt002 &&
           ((view.melee && CreatureWithin(bot, PB_NPC_XT002_BOOMBOT, ULDUAR_XT002_BOOMBOT_AVOID_RADIUS)) ||
            (!view.Carrying() && CreatureWithin(bot, PB_NPC_XT002_VOID_ZONE, ULDUAR_XT002_VOID_ZONE_RADIUS)));
}

bool InsideHazard(Player* bot)
{
    return InBerth(HazardBerths(bot, ULDUAR_XT002_VOID_ZONE_RADIUS), At(bot));
}

bool BehindMeetsHazard(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && InBerth(HazardBerths(bot, ULDUAR_XT002_VOID_ZONE_RADIUS + ULDUAR_XT002_BOMB_CELL_ARRIVED),
                             SetBehindSpot(bot, target));
}

bool DodgeHazards(RaidWalkAction& walker, Player* bot)
{
    return WalkClearOf(walker, bot, HazardBerths(bot, ULDUAR_XT002_VOID_ZONE_RADIUS + ULDUAR_XT002_BOMB_CELL_ARRIVED));
}

bool WalkClearOf(RaidWalkAction& walker, Player* bot, std::vector<Berth> const& berths)
{
    if (berths.empty())
        return false;

    auto const shortfall = [&berths](Point at)
    {
        float worst = 0.0f;
        for (auto const& [from, yards] : berths)
            worst = std::max(worst, yards - Distance(from, at));

        return worst;
    };
    float const reach = std::ranges::max(berths, {}, &Berth::second).second + CLEAR_SEARCH_MARGIN;
    float const standing = shortfall(At(bot));

    std::vector<std::pair<std::pair<float, float>, Position>> options;
    for (int direction = 0; direction < CLEAR_DIRECTIONS; ++direction)
        for (float yards = CLEAR_STEP; yards <= reach; yards += CLEAR_STEP)
        {
            Point const spot = Ahead(At(bot), 2.0f * RAID_PI * direction / CLEAR_DIRECTIONS, yards);
            float const left = shortfall(spot);
            if (left < standing)
                options.push_back({{left, yards}, Position(spot.x, spot.y, bot->GetPositionZ())});
        }

    std::vector<Position> const stands = BestFirst(std::move(options));
    uint32& bookedMs = MineOf(bot).clearBookedMs;
    if (bot->isMoving() && bookedMs && bookedMs == walker.Booked().msTime)
    {
        float const left = shortfall(HeadingOf(walker));
        if (left < standing && (stands.empty() || left <= shortfall(PointOf(stands.front())) + CLEAR_KEEP_SLACK))
            return true;
    }

    MoveOutcome const outcome = walker.TakeFirst(stands, ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
    if (outcome == MoveOutcome::Issued)
        bookedMs = walker.Booked().msTime;

    return outcome != MoveOutcome::NoPath && outcome != MoveOutcome::NotAllowed;
}
}
