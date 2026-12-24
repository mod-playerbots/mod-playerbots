/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionFlank.h"

#include "Player.h"
#include "SartharionState.h"
#include "SartharionTsunami.h"
#include "Timer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace OsSartharion
{
namespace
{
constexpr uint32 RIGHT_WAVE_TURN_MS = 14000;

bool TurnedByRightWave(Player* bot)
{
    SartharionEncounterState const* state = DrakesGone(bot) ? SartharionStateOf(bot) : nullptr;
    return state && state->waveSummonedMs && state->waveSide == TsunamiWave::Right &&
           getMSTimeDiff(state->waveSummonedMs, getMSTime()) < RIGHT_WAVE_TURN_MS;
}

bool InFlankCone(Player* bot, Unit* boss, Position const& point)
{
    return TurnedByRightWave(bot) ? InFlameBreath(boss, point) || InTailLashAtRest(boss, point)
                                  : InSartharionCone(boss, point);
}
}

bool OffSartharionFlank(Player* bot)
{
    Unit* boss = GetSartharion(bot);
    if (!boss || bot->GetVictim() != boss)
        return false;

    return InFlankCone(bot, boss, *bot) || bot->GetPositionY() < boss->GetPositionY();
}

bool SartharionFlankStand(Player* bot, Position& stand, float back)
{
    Unit* boss = GetSartharion(bot);
    if (!boss)
        return false;

    float const reach = std::max(bot->GetMeleeRange(boss) - FLANK_STAND_BACK, 1.0f) + back;

    float const facing = TurnedByRightWave(bot) ? FacingAtRest(boss) : boss->GetOrientation();
    float const bearing = facing + static_cast<float>(M_PI) / 2.0f;
    std::pair<float, float> north = {boss->GetPositionX() + reach * std::cos(bearing),
                                     boss->GetPositionY() + reach * std::sin(bearing)};
    std::pair<float, float> south = {2.0f * boss->GetPositionX() - north.first,
                                     2.0f * boss->GetPositionY() - north.second};

    if (south.second > north.second)
        std::swap(north, south);

    TsunamiWave const wave = ClassifyTsunamiWave(bot);

    for (auto const& flank : {north, south})
    {
        float x = flank.first;
        float y = flank.second;

        if (!WaveClearsY(y, wave))
            y = SafeCorridorY(bot);

        ClampDestination(x, y);

        Position const candidate(x, y, bot->GetPositionZ(), 0.0f);
        if (InFlankCone(bot, boss, candidate))
            continue;

        stand = candidate;
        return true;
    }
    return false;
}

bool OffTankPileStand(Player* bot, Position& stand)
{
    Unit* boss = GetSartharion(bot);
    if (!boss || !SartharionFlankStand(bot, stand, OFFTANK_PILE_BACK))
        return false;

    float const reach = std::max(bot->GetMeleeRange(boss) - FLANK_STAND_BACK, 1.0f) + OFFTANK_PILE_BACK;
    float const dy = stand.GetPositionY() - boss->GetPositionY();
    if (boss->GetExactDist2d(&stand) >= reach || std::abs(dy) >= reach)
        return true;

    float const side = stand.GetPositionX() >= boss->GetPositionX() ? 1.0f : -1.0f;
    float x = boss->GetPositionX() + side * std::sqrt(reach * reach - dy * dy);
    float y = stand.GetPositionY();
    ClampDestination(x, y);

    Position const pushed(x, y, stand.GetPositionZ(), 0.0f);
    if (!InFlankCone(bot, boss, pushed))
        stand = pushed;

    return true;
}
}
