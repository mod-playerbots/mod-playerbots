/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TRADEACTION_H
#define PLAYERBOTS_TRADEACTION_H

#include "InventoryAction.h"

class Item;
class PlayerbotAI;

class TradeAction : public InventoryAction
{
public:
    TradeAction(PlayerbotAI* botAI) : InventoryAction(botAI, "trade") {}

    bool Execute(Event event) override;

    // Items and gold cannot be placed until the core opens the trade window
    // after the handshake, so the first trade call only initiates; the offer
    // is remembered and replayed once the window is open.
    bool PlacePendingItems();
    void ClearPendingItems() { _pendingText.clear(); }

private:
    bool TradeItem(Item const* item, int8 slot);

    static std::map<std::string, uint32> slots;
    std::string _pendingText;
};

#endif
