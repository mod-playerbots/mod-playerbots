/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimBlizzard.h"
#include "Creature.h"
#include "ThorimState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <list>

namespace UldThorim
{
namespace
{
std::vector<Position> const NO_BLIZZARD;

std::array<Position, 9> const SIF_BLIZZARD_PATH = {
    Position(2108.7f, -280.04f, 419.42f), Position(2104.6f, -268.5f, 419.4f), Position(2104.3f, -256.3f, 419.4f),
    Position(2109.3f, -246.4f, 419.4f),   Position(2117.9f, -238.6f, 419.4f), Position(2128.8f, -232.1f, 419.4f),
    Position(2151.9f, -237.5f, 419.4f),   Position(2164.9f, -256.3f, 419.4f), Position(2161.5f, -280.0f, 419.4f)};

std::vector<Position> const& BlizzardBunnies(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? state->blizzardBunnies : NO_BLIZZARD;
}

std::vector<Position> const& BlizzardSpots(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? state->blizzardSpots : NO_BLIZZARD;
}

size_t BlizzardLegOf(Position const& bunny)
{
    size_t from = 0;
    float nearest = std::numeric_limits<float>::max();
    for (size_t leg = 0; leg + 1 < SIF_BLIZZARD_PATH.size(); ++leg)
    {
        float const distance = ThorimSegmentDistance2d(bunny, SIF_BLIZZARD_PATH[leg], SIF_BLIZZARD_PATH[leg + 1]);
        if (distance < nearest)
        {
            nearest = distance;
            from = leg;
        }
    }

    return from;
}
}

void ScanThorimBlizzard(ThorimEncounterState& state, Player* bot)
{
    if (!ScanDue(state.blizzardScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    std::list<Creature*> bunnies;
    bot->GetCreatureListWithEntryInGrid(bunnies, NPC_SIF_BLIZZARD, ULDUAR_THORIM_BLIZZARD_SCAN_RANGE);
    state.blizzardBunnies.clear();
    for (Creature* bunny : bunnies)
        if (bunny->IsAlive())
            state.blizzardBunnies.emplace_back(bunny->GetPositionX(), bunny->GetPositionY(), bunny->GetPositionZ());

    state.blizzardSpots = state.blizzardBunnies;
    for (uint32 const zoneSpell : {SPELL_SIF_BLIZZARD_ZONE_10, SPELL_SIF_BLIZZARD_ZONE_25})
        for (Position const& zone : GetDynamicObjectPositions(bot, ULDUAR_THORIM_BLIZZARD_SCAN_RANGE, zoneSpell))
            state.blizzardSpots.push_back(zone);
}

std::vector<HazardCircle> ThorimBlizzardCircles(Player* bot)
{
    std::vector<HazardCircle> circles;
    for (Position const& zone : BlizzardSpots(bot))
        circles.emplace_back(zone, ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE);

    return circles;
}

bool ThorimSlowedByBlizzard(Player const* bot)
{
    return bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_10) || bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_25);
}

bool ThorimSpotUnderBlizzard(Player* bot, Position const& spot)
{
    for (Position const& zone : BlizzardSpots(bot))
        if (zone.GetExactDist2d(spot) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            return true;

    return false;
}

bool ThorimWalkUnderBlizzard(Player* bot, Position const& from, Position const& to)
{
    for (Position const& zone : BlizzardSpots(bot))
        if (ThorimSegmentDistance2d(zone, from, to) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            return true;

    return false;
}

float ThorimSegmentDistance2d(Position const& point, Position const& from, Position const& to)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;
    float const along =
        (point.GetPositionX() - from.GetPositionX()) * dx + (point.GetPositionY() - from.GetPositionY()) * dy;
    float const t = lengthSq > 0.0f ? std::clamp(along / lengthSq, 0.0f, 1.0f) : 0.0f;
    return point.GetExactDist2d(from.GetPositionX() + dx * t, from.GetPositionY() + dy * t);
}

std::vector<std::pair<Position, Position>> ThorimBlizzardPathAhead(Player* bot)
{
    std::vector<std::pair<Position, Position>> legs;
    for (Position const& bunny : BlizzardBunnies(bot))
    {
        size_t const from = BlizzardLegOf(bunny);
        legs.emplace_back(bunny, SIF_BLIZZARD_PATH[from + 1]);
        for (size_t leg = from + 1; leg + 1 < SIF_BLIZZARD_PATH.size(); ++leg)
            legs.emplace_back(SIF_BLIZZARD_PATH[leg], SIF_BLIZZARD_PATH[leg + 1]);
    }

    return legs;
}

bool ThorimRingBlizzardAhead(Player* bot, Position const& spot)
{
    for (Position const& bunny : BlizzardBunnies(bot))
    {
        Position from = bunny;
        float left = ULDUAR_THORIM_RING_BLIZZARD_LEAD;
        for (size_t leg = BlizzardLegOf(bunny) + 1; leg < SIF_BLIZZARD_PATH.size() && left > 0.0f; ++leg)
        {
            Position const& next = SIF_BLIZZARD_PATH[leg];
            float const length = from.GetExactDist2d(next);
            Position to = next;
            if (length > left)
                to = Position(from.GetPositionX() + (next.GetPositionX() - from.GetPositionX()) * left / length,
                              from.GetPositionY() + (next.GetPositionY() - from.GetPositionY()) * left / length,
                              next.GetPositionZ());

            if (ThorimSegmentDistance2d(spot, from, to) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
                return true;

            left -= length;
            from = next;
        }
    }

    return false;
}
}
