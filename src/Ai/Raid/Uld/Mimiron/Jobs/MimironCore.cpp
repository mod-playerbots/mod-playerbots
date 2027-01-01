/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironCore.h"
#include "Creature.h"
#include "Item.h"
#include "LootMgr.h"
#include "Opcodes.h"
#include "Playerbots.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <list>

namespace UldMimiron
{
namespace
{
enum : int32
{
    CORE_NOT_IN_LOOT = -1,
    CORE_ALREADY_TAKEN = -2
};

int32 CoreLootSlot(Creature* corpse)
{
    int32 result = CORE_NOT_IN_LOOT;
    for (size_t i = 0; i < corpse->loot.items.size(); ++i)
    {
        LootItem const& item = corpse->loot.items[i];
        if (item.itemid != ITEM_MIMIRON_MAGNETIC_CORE)
            continue;

        if (!item.is_looted)
            return static_cast<int32>(i);

        result = CORE_ALREADY_TAKEN;
    }

    return result;
}

Player* PlayerCarrier(std::vector<Player*> const& raiders, ObjectGuid latched)
{
    auto const carrier = std::ranges::find_if(
        raiders,
        [latched](Player* member)
        {
            return IsRealPlayer(member) && (member->GetGUID() == latched ||
                                            member->HasItemCount(ITEM_MIMIRON_MAGNETIC_CORE, 1, false));
        });
    return carrier != raiders.end() ? *carrier : nullptr;
}

Creature* CoreCorpse(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    std::list<Creature*> assaultBots;
    bot->GetCreatureListWithEntryInGrid(assaultBots, NPC_ASSAULT_BOT, ULDUAR_MIMIRON_CORE_SEARCH_RANGE);
    return NearestTo(bot, assaultBots,
                     [&](Creature* corpse)
                     {
                         return !corpse->IsAlive() && !(state && state->fight.coreCorpses.count(corpse->GetGUID())) &&
                                CoreLootSlot(corpse) != CORE_ALREADY_TAKEN;
                     });
}

bool TakeCore(Player* bot, Creature* corpse)
{
    ItemPosCountVec dest;
    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_MIMIRON_MAGNETIC_CORE, 1) != EQUIP_ERR_OK)
        return false;

    NoteMimironCoreCorpse(bot, corpse->GetGUID());

    int32 const slot = CoreLootSlot(corpse);
    if (slot >= 0)
    {
        Loot& loot = corpse->loot;
        loot.items[slot].is_looted = true;
        --loot.unlootedCount;
        loot.NotifyItemRemoved(static_cast<uint8>(slot));

        if (loot.isLooted())
        {
            corpse->AllLootRemovedFromCorpse();
            corpse->RemoveDynamicFlag(UNIT_DYNFLAG_LOOTABLE);
            loot.clear();
        }
    }

    bot->StoreNewItem(dest, ITEM_MIMIRON_MAGNETIC_CORE, true,
                      Item::GenerateItemRandomPropertyId(ITEM_MIMIRON_MAGNETIC_CORE));
    return true;
}

bool CoreUseReady(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    MimironState const* state = MimironStateOf(bot);
    return view.acu && !view.AcuGrounded() && view.acu->HasUnitMovementFlag(MOVEMENTFLAG_HOVER) &&
           (!state || ScanDue(state->fight.coreSpentMs, ULDUAR_MIMIRON_CORE_ARM_MS)) &&
           !NearestUnit(bot, NPC_MAGNETIC_CORE, ULDUAR_MIMIRON_CORE_PENDING_RANGE);
}

bool WaitUnderAcu(MimironMover& mover, Player* bot)
{
    Unit* const acu = ViewOf(bot).acu;
    return bot->GetExactDist2d(acu) > ULDUAR_MIMIRON_CORE_USE_RANGE && mover.Leg(Level(bot, At(acu)));
}

void SendUseItem(Player* bot, Item* core, uint32 spellId)
{
    constexpr uint8 castCount = 0;
    constexpr uint32 glyphIndex = 0;
    constexpr uint8 castFlags = 0;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << core->GetBagSlot();
    packet << core->GetSlot();
    packet << castCount;
    packet << spellId;
    packet << core->GetGUID();
    packet << glyphIndex;
    packet << castFlags;
    packet << static_cast<uint32>(TARGET_FLAG_NONE);
    bot->GetSession()->HandleUseItemOpcode(packet);
}

bool UseCore(Player* bot, Item* core)
{
    auto const spell =
        std::ranges::find_if(core->GetTemplate()->Spells, [](auto const& carried) { return carried.SpellId > 0; });
    if (spell == std::end(core->GetTemplate()->Spells) || bot->CanUseItem(core) != EQUIP_ERR_OK ||
        MidCast(bot))
        return false;

    SendUseItem(bot, core, spell->SpellId);
    NoteMimironCoreSpent(bot);
    return true;
}
}

Player* CoreCarrier(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    std::vector<Player*> raiders = LivingRaiders(bot);
    if (Player* player = PlayerCarrier(raiders, state ? state->fight.playerCoreCarrier : ObjectGuid::Empty))
        return player;

    std::erase_if(raiders, [](Player* member) { return IsRealPlayer(member); });
    auto const melee = std::ranges::find_if(
        raiders, [](Player* member) { return !PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsTank(member); });
    return melee != raiders.end() ? *melee : raiders.empty() ? nullptr : raiders.front();
}

void LatchCoreCarrier(MimironFightState& state, Player* bot)
{
    if (Player* player = PlayerCarrier(LivingRaiders(bot), state.playerCoreCarrier))
        state.playerCoreCarrier = player->GetGUID();
}

bool CoreFetchDue(Player* bot)
{
    return CoreCarrier(bot) == bot &&
           bot->GetItemCount(ITEM_MIMIRON_MAGNETIC_CORE, false) < ULDUAR_MIMIRON_CORE_BANK && CoreCorpse(bot);
}

bool CoreRunDue(Player* bot)
{
    return ViewOf(bot).acu && CoreCarrier(bot) == bot &&
           (bot->HasItemCount(ITEM_MIMIRON_MAGNETIC_CORE, 1, false) || CoreCorpse(bot));
}

bool CoreLanding(Player* bot)
{
    if (!ViewOf(bot).AcuAirborne())
        return false;

    MimironState const* state = MimironStateOf(bot);
    Creature* const core = NearestUnit(bot, NPC_MAGNETIC_CORE, ULDUAR_MIMIRON_CORE_PENDING_RANGE);
    return (state && !ScanDue(state->fight.coreSpentMs, ULDUAR_MIMIRON_CORE_ARM_MS)) ||
           (core && !core->HasAura(SPELL_MIMIRON_MAGNETIC_CORE_AURA));
}

bool RunCore(MimironMover& mover, Player* bot)
{
    if (!CoreRunDue(bot))
        return false;

    Unit* const acu = ViewOf(bot).acu;
    uint32 const held = bot->GetItemCount(ITEM_MIMIRON_MAGNETIC_CORE, false);
    Item* const core = bot->GetItemByEntry(ITEM_MIMIRON_MAGNETIC_CORE);
    uint32 const remaining = core ? core->GetUInt32Value(ITEM_FIELD_DURATION) : 0;
    bool const expiring = remaining && remaining * IN_MILLISECONDS <= ULDUAR_MIMIRON_CORE_HOLD_EXPIRY_MS;
    bool const acuLow = acu->GetHealthPct() <= ULDUAR_MIMIRON_CORE_HOLD_RELEASE_PCT;
    bool const ready = CoreUseReady(bot);
    if (!core && ready)
        EndMimironCoreChain(bot);

    MimironMine const* mine = MineOf(bot);
    bool const chaining = mine && mine->coreChain;
    bool const spendNow = core && (expiring || acuLow || (chaining && ready));
    Creature* const corpse = held < ULDUAR_MIMIRON_CORE_BANK && !spendNow ? CoreCorpse(bot) : nullptr;
    if (corpse && bot->GetExactDist2d(corpse) > ULDUAR_MIMIRON_CORE_LOOT_RANGE)
        return mover.Leg(corpse->GetPosition());

    if (corpse && TakeCore(bot, corpse))
        return true;

    if (!core)
        return false;

    bool const holds = !chaining && held < ULDUAR_MIMIRON_CORE_BANK && !acuLow && !expiring &&
                       !NearestUnit(bot, NPC_ASSAULT_BOT, ULDUAR_MIMIRON_CORE_SEARCH_RANGE) && !AssaultBeam(bot);
    if (!ready || holds || bot->GetExactDist2d(acu) > ULDUAR_MIMIRON_CORE_USE_RANGE)
        return WaitUnderAcu(mover, bot);

    return UseCore(bot, core);
}
}
