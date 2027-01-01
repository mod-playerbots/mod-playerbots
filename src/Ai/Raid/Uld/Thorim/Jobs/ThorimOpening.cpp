/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimOpening.h"
#include "PlayerbotAI.h"
#include "ThorimBalcony.h"
#include "ThorimCamp.h"
#include "ThorimSlots.h"
#include "ThorimSquads.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <array>

namespace UldThorim
{
namespace
{
std::array<Position, ULDUAR_THORIM_OPENING_SLOTS> const OPENING_SPOTS = {{
    {2114.0f, -232.0f, 420.146f},
    {2128.0f, -226.0f, 420.146f},
    {2140.0f, -232.0f, 419.337f},
    {2146.0f, -244.0f, 419.531f},
}};

std::array<Position, ULDUAR_THORIM_BALCONY_HOLD_SLOTS> const BALCONY_HOLD_SPOTS = {{
    {2126.0f, -294.0f, 438.247f},
    {2138.0f, -296.0f, 438.247f},
    {2150.0f, -297.0f, 438.247f},
    {2132.0f, -307.0f, 438.243f},
    {2144.0f, -307.0f, 438.243f},
    {2138.0f, -318.0f, 438.222f},
}};

template <size_t N>
void TakeNearestSlot(ThorimEncounterState const& state, std::unordered_map<ObjectGuid, uint8>& slots,
                     uint32& prunedTick, Player* bot, std::array<Position, N> const& spots, bool gauntlet)
{
    TakeSlot<N>(
        slots, prunedTick, bot,
        [&](Player* member)
        { return TakesRangedSpot(member) && (SquadOf(state, member) == ThorimSquad::Gauntlet) == gauntlet; },
        [&](uint8 slot, uint8 chosen)
        { return bot->GetExactDist2d(spots[slot]) < bot->GetExactDist2d(spots[chosen]); });
}

template <size_t N>
Spot HoldSpot(Player* bot, std::unordered_map<ObjectGuid, uint8> ThorimEncounterState::*slots,
              std::array<Position, N> const& spots)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    uint8 const* slot = state ? Known(state->*slots, bot->GetGUID()) : nullptr;
    std::optional<uint32> const elapsed = slot ? ThorimPhase2ElapsedMs(bot) : std::nullopt;
    if (!elapsed || *elapsed >= ULDUAR_THORIM_OPENING_HOLD_MAX_MS || state->openingReleased.count(bot->GetGUID()))
        return std::nullopt;

    Position const& spot = spots[std::min<size_t>(*slot, N - 1)];
    if (*elapsed < ULDUAR_THORIM_OPENING_HOLD_MIN_MS ||
        (GetThorim(bot)->GetExactDist2d(ULDUAR_THORIM_PHASE2_TANK_SPOT) > ULDUAR_THORIM_OPENING_SETTLED_RADIUS &&
         !ThorimCampSpotInLitCone(bot, spot)))
        return spot;

    WriteThorimState(bot).openingReleased.insert(bot->GetGUID());
    return std::nullopt;
}
}

std::optional<uint32> ThorimPhase2ElapsedMs(Player* bot)
{
    if (!ThorimPhase2Active(bot) || !GetThorim(bot)->IsInCombat())
        return std::nullopt;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->phase2StartMs ? GetMSTimeDiffToNow(state->phase2StartMs) : 0;
}

void UpdateThorimOpening(ThorimEncounterState& state, Player* bot)
{
    if (!PartOf(bot).OnRangedSpot() || !ThorimPhase2Active(bot) || !GetThorim(bot)->IsInCombat())
        return;

    bool const gauntlet = GetThorimSquad(bot) == ThorimSquad::Gauntlet;
    if (!gauntlet && (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD ||
                      state.openingReleased.count(bot->GetGUID())))
        return;

    if (!state.phase2StartMs)
        state.phase2StartMs = std::max<uint32>(getMSTime(), 1);

    if (GetMSTimeDiffToNow(state.phase2StartMs) >= ULDUAR_THORIM_OPENING_HOLD_MAX_MS)
        return;

    if (gauntlet)
        TakeNearestSlot(state, state.balconyHoldSlots, state.balconyHoldSlotsTick, bot, BALCONY_HOLD_SPOTS, true);
    else
        TakeNearestSlot(state, state.openingSlots, state.openingSlotsTick, bot, OPENING_SPOTS, false);
}

Spot ThorimBalconyHoldSpot(Player* bot)
{
    if (!PartOf(bot).OnRangedSpot() || GetThorimSquad(bot) != ThorimSquad::Gauntlet)
        return std::nullopt;

    Spot const spot = HoldSpot(bot, &ThorimEncounterState::balconyHoldSlots, BALCONY_HOLD_SPOTS);
    if (!spot || GetThorim(bot)->GetVictim() != bot)
        return spot;

    WriteThorimState(bot).openingReleased.insert(bot->GetGUID());
    return std::nullopt;
}

Spot ThorimOpeningSpot(Player* bot)
{
    return GetThorimSquad(bot) != ThorimSquad::Gauntlet
               ? HoldSpot(bot, &ThorimEncounterState::openingSlots, OPENING_SPOTS)
               : std::nullopt;
}

bool ThorimLustHeld(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    std::optional<uint32> const elapsed =
        state && state->phase2StartMs ? ThorimPhase2ElapsedMs(bot) : std::nullopt;
    if (!elapsed || *elapsed >= ULDUAR_THORIM_OPENING_HOLD_MAX_MS)
        return false;

    for (Player* member : LivingMembers(bot))
        if (PlayerbotAI::IsRangedDps(member) && SquadOf(*state, member) == ThorimSquad::Gauntlet &&
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            return true;

    return false;
}
}
