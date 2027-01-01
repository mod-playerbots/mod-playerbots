/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaReach.h"
#include "FreyaBurn.h"
#include "FreyaKite.h"
#include "FreyaSpores.h"
#include "FreyaWays.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr int REACH_STANDS = 16;
constexpr float REACH_SLACK = 0.5f;

Unit* UnitToReach(Player* bot)
{
    if (!ViewOf(bot).heal)
        return CurrentTargetOf(bot);

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(Unit*, "party member to heal");
}

bool Swings(Player* bot, Unit* to) { return ViewOf(bot).melee && !to->IsFriendlyTo(bot); }

float RangeOf(Player* bot, Unit* to)
{
    float const range = Swings(bot, to) ? sPlayerbotAIConfig.MeleeDistance
                                        : AiOf(bot)->GetRange(to->IsFriendlyTo(bot) ? "heal" : "spell");
    return range + bot->GetCombatReach() + to->GetCombatReach();
}

float StandReach(Player* bot, Unit* to)
{
    return Swings(bot, to) ? MeleeStandReach(bot, to) : RangeOf(bot, to) - REACH_SLACK;
}

bool WayFouled(Player* bot, Position const& end, Hazards const& pools)
{
    return !Clear(end, pools) || !WalkKeepsOff(*bot, end, pools);
}

bool PoolBefore(Player* bot, Unit* to)
{
    float const reach = StandReach(bot, to);
    float const gap = bot->GetExactDist2d(to);
    if (gap <= std::max(reach, RangeOf(bot, to)) + REACH_SLACK)
        return false;

    Hazards const pools = WayPools(bot, gap + ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS);
    return !pools.empty() && WayFouled(bot, RingRound(*to, *bot, reach, 1).front(), pools);
}

Position BehindSpot(Player* bot, Unit* target)
{
    Point const at = SetBehindSpot(bot, target);
    return Position(at.x, at.y, target->GetPositionZ());
}
}

bool RoundPoolsDue(Player* bot)
{
    Unit* to = ViewOf(bot).freya && !ViewOf(bot).tank ? UnitToReach(bot) : nullptr;
    return to && to->IsAlive() && !CannotWalk(bot) && PoolBefore(bot, to) && !StandsInBurn(bot);
}

bool GoRoundPools(RaidWalkAction& walk, Player* bot)
{
    if (!RoundPoolsDue(bot))
        return walk.LetGo();

    Unit* to = UnitToReach(bot);
    float const reach = StandReach(bot, to);
    float const range = bot->GetExactDist2d(to) + reach + ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;
    Hazards const blasts = LowLashers(bot, range, ULDUAR_FREYA_DETONATE_RADIUS + 1.0f, ViewOf(bot).melee);
    return WalkRound(
        walk, bot, MemoryOf(bot).reach, Join(Join(WayPools(bot, range), blasts), KiteRing(bot)),
        [&](Position const& end) { return to->GetExactDist2d(end) <= reach + REACH_SLACK; },
        [&] { return std::vector<Stands>{RingRound(*to, *bot, reach, REACH_STANDS)}; });
}

bool VetoReachThroughPool(Player* bot, Action* action, RaidSplashCache& /*cache*/)
{
    Unit* target = ViewOf(bot).freya && !ViewOf(bot).tank ? action->GetTarget() : nullptr;
    return target && target->IsAlive() && PoolBefore(bot, target);
}

bool BehindEndsInBeam(Player* bot)
{
    Unit* target = ViewOf(bot).tank || SunBeams(bot).empty() ? nullptr : CurrentTargetOf(bot);
    return target && WayFouled(bot, BehindSpot(bot, target), WayPools(bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS));
}

bool BehindLeavesCover(Player* bot)
{
    bool const covered = !ViewOf(bot).tank && bot->HasAura(SPELL_POTENT_PHEROMONES) && WaveOf(bot).conservator;
    Unit* target = covered ? CurrentTargetOf(bot) : nullptr;
    return target && !InCover(bot, BehindSpot(bot, target), ULDUAR_FREYA_SPORE_RADIUS - REACH_SLACK);
}
}
