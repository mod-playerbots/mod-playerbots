/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCNORTHRENDBEASTSSTATE_H
#define PLAYERBOTS_TOCNORTHRENDBEASTSSTATE_H

#include <array>

#include "NorthrendBeastsCommon.h"

namespace ToCNorthrendBeasts
{
constexpr size_t BEAST_COUNT = 4;
constexpr size_t DUTY_COUNT = 6;

struct BeastsState
{
    uint32 stage{};

    uint32 memoMs = 0;
    bool memoValid = false;
    uint32 icehowlSearchMs = 0;
    bool icehowlSearched = false;

    std::array<ObjectGuid, BEAST_COUNT> beasts;
    std::array<ObjectGuid, DUTY_COUNT> dutyBeast;
    std::array<ObjectGuid, DUTY_COUNT> holder;
    bool meleeOnAcidmaw = false;
};

BeastsState const* BeastsStateOf(PlayerbotAI* botAI, Map*& map);
void TickNorthrendBeasts(PlayerbotAI* botAI);

Unit* GetEngagedBeast(PlayerbotAI* botAI, NorthrendBeast beast);

uint32 GetBeastsStageMask(PlayerbotAI* botAI);
}

#endif
