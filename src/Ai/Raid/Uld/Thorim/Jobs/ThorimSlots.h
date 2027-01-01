/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSLOTS_H
#define PLAYERBOTS_ULDTHORIMSLOTS_H

#include "ThorimCommon.h"
#include <array>
#include <iterator>
#include <unordered_set>

namespace UldThorim
{
template <size_t N, class Takes, class Closer>
void TakeSlot(std::unordered_map<ObjectGuid, uint8>& slots, uint32& prunedTick, Player* bot, Takes const& takes,
              Closer const& closer)
{
    if (!bot->GetGroup())
    {
        slots[bot->GetGUID()] = 0;
        return;
    }

    if (prunedTick != WorldTick())
    {
        prunedTick = WorldTick();
        std::unordered_set<ObjectGuid> present;
        for (Player* member : SlotHolders(bot))
            if (takes(member))
                present.insert(member->GetGUID());

        for (auto itr = slots.begin(); itr != slots.end();)
            itr = present.count(itr->first) ? std::next(itr) : slots.erase(itr);
    }

    if (slots.count(bot->GetGUID()))
        return;

    std::array<uint8, N> load = {};
    for (auto const& assignment : slots)
        if (assignment.second < N)
            ++load[assignment.second];

    uint8 chosen = 0;
    for (uint8 slot = 1; slot < N; ++slot)
        if (load[slot] < load[chosen] || (load[slot] == load[chosen] && closer(slot, chosen)))
            chosen = slot;

    slots[bot->GetGUID()] = chosen;
}

inline bool FirstSlot(uint8 /*slot*/, uint8 /*chosen*/) { return false; }
}

#endif
