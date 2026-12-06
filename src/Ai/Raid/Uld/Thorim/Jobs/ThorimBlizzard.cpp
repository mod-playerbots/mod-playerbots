/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimBlizzard.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <list>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "ThorimState.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldThorim
{
namespace
{
std::vector<Position> const NO_BLIZZARD;

std::vector<Position> const& ThorimBlizzardBunnies(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? state->blizzardBunnies : NO_BLIZZARD;
}
}

std::vector<Position> const& ThorimBlizzardSpots(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? state->blizzardSpots : NO_BLIZZARD;
}

std::vector<Position> const& ScanThorimBlizzard(ThorimEncounterState& state, Player* bot)
{
    if (state.blizzardScanMs && GetMSTimeDiffToNow(state.blizzardScanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return state.blizzardSpots;

    state.blizzardScanMs = getMSTime();
    state.blizzardBunnies.clear();

    std::list<Creature*> bunnies;
    bot->GetCreatureListWithEntryInGrid(bunnies, NPC_SIF_BLIZZARD, ULDUAR_THORIM_BLIZZARD_SCAN_RANGE);
    for (Creature* bunny : bunnies)
        if (bunny && bunny->IsAlive())
            state.blizzardBunnies.emplace_back(bunny->GetPositionX(), bunny->GetPositionY(), bunny->GetPositionZ());

    state.blizzardSpots = state.blizzardBunnies;

    for (uint32 const zoneSpell : {SPELL_SIF_BLIZZARD_ZONE_10, SPELL_SIF_BLIZZARD_ZONE_25})
        for (Position const& zone : GetDynamicObjectPositions(bot, ULDUAR_THORIM_BLIZZARD_SCAN_RANGE, zoneSpell))
            state.blizzardSpots.push_back(zone);

    return state.blizzardSpots;
}

bool ThorimSpotUnderBlizzard(Player* bot, Position const& spot)
{
    if (!bot)
        return false;

    for (Position const& zone : ThorimBlizzardSpots(bot))
        if (zone.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            return true;

    return false;
}

float ThorimSegmentDistance2d(Position const& point, Position const& from, Position const& to)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;

    float t = 0.0f;
    if (lengthSq > 0.0f)
    {
        t = ((point.GetPositionX() - from.GetPositionX()) * dx + (point.GetPositionY() - from.GetPositionY()) * dy) /
            lengthSq;
        t = std::clamp(t, 0.0f, 1.0f);
    }

    float const nearestX = from.GetPositionX() + dx * t;
    float const nearestY = from.GetPositionY() + dy * t;
    return std::sqrt((point.GetPositionX() - nearestX) * (point.GetPositionX() - nearestX) +
                     (point.GetPositionY() - nearestY) * (point.GetPositionY() - nearestY));
}

static std::array<Position, 9> const ULDUAR_THORIM_SIF_BLIZZARD_PATH = {
    Position(2108.7f, -280.04f, 419.42f), Position(2104.6f, -268.5f, 419.4f), Position(2104.3f, -256.3f, 419.4f),
    Position(2109.3f, -246.4f, 419.4f),   Position(2117.9f, -238.6f, 419.4f), Position(2128.8f, -232.1f, 419.4f),
    Position(2151.9f, -237.5f, 419.4f),   Position(2164.9f, -256.3f, 419.4f), Position(2161.5f, -280.0f, 419.4f)};

static size_t ThorimBlizzardLegOf(Position const& bunny)
{
    size_t from = 0;
    float nearest = std::numeric_limits<float>::max();
    for (size_t leg = 0; leg + 1 < ULDUAR_THORIM_SIF_BLIZZARD_PATH.size(); ++leg)
    {
        float const distance = ThorimSegmentDistance2d(bunny, ULDUAR_THORIM_SIF_BLIZZARD_PATH[leg],
                                                       ULDUAR_THORIM_SIF_BLIZZARD_PATH[leg + 1]);
        if (distance < nearest)
        {
            nearest = distance;
            from = leg;
        }
    }

    return from;
}

std::vector<std::pair<Position, Position>> ThorimBlizzardPathAhead(Player* bot)
{
    std::vector<std::pair<Position, Position>> legs;
    for (Position const& bunny : ThorimBlizzardBunnies(bot))
    {
        size_t const from = ThorimBlizzardLegOf(bunny);
        legs.emplace_back(bunny, ULDUAR_THORIM_SIF_BLIZZARD_PATH[from + 1]);
        for (size_t leg = from + 1; leg + 1 < ULDUAR_THORIM_SIF_BLIZZARD_PATH.size(); ++leg)
            legs.emplace_back(ULDUAR_THORIM_SIF_BLIZZARD_PATH[leg], ULDUAR_THORIM_SIF_BLIZZARD_PATH[leg + 1]);
    }

    return legs;
}

bool ThorimRingBlizzardAhead(Player* bot, Position const& spot)
{
    if (!bot)
        return false;

    for (Position const& bunny : ThorimBlizzardBunnies(bot))
    {
        Position from = bunny;
        float left = ULDUAR_THORIM_RING_BLIZZARD_LEAD;
        for (size_t leg = ThorimBlizzardLegOf(bunny) + 1; leg < ULDUAR_THORIM_SIF_BLIZZARD_PATH.size() && left > 0.0f;
             ++leg)
        {
            Position const& next = ULDUAR_THORIM_SIF_BLIZZARD_PATH[leg];
            float const length = from.GetExactDist2d(next.GetPositionX(), next.GetPositionY());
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

bool ThorimWalkUnderBlizzard(Player* bot, Position const& from, Position const& to)
{
    if (!bot)
        return false;

    for (Position const& zone : ThorimBlizzardSpots(bot))
        if (ThorimSegmentDistance2d(zone, from, to) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            return true;

    return false;
}
}
