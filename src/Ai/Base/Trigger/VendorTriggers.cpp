/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VendorTriggers.h"

#include <algorithm>

#include "Playerbots.h"

bool CanSellAtVendorTrigger::IsActive()
{
    if (bot->IsInCombat() || bot->IsMounted() || bot->GetTradeData())
        return false;

    if (botAI->HasStrategy("new rpg", BOT_STATE_NON_COMBAT))  // new rpg sells at the vendors it visits
        return false;

    if (!AI_VALUE(bool, "can sell"))
        return false;

    GuidVector const npcs = AI_VALUE(GuidVector, "nearest npcs");
    return std::any_of(npcs.begin(), npcs.end(), [this](ObjectGuid const& guid)
                       { return bot->GetNPCIfCanInteractWith(guid, UNIT_NPC_FLAG_VENDOR) != nullptr; });
}
