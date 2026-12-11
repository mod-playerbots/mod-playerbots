/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironCore.h"

#include <list>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Item.h"
#include "LootMgr.h"
#include "MimironState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
enum : int32
{
    MIMIRON_CORE_NOT_IN_LOOT = -1,
    MIMIRON_CORE_ALREADY_TAKEN = -2
};

int32 MimironCoreLootSlot(Creature* corpse)
{
    int32 result = MIMIRON_CORE_NOT_IN_LOOT;
    for (size_t i = 0; i < corpse->loot.items.size(); ++i)
    {
        LootItem const& item = corpse->loot.items[i];
        if (item.itemid != ITEM_MIMIRON_MAGNETIC_CORE)
            continue;

        if (!item.is_looted)
            return static_cast<int32>(i);

        result = MIMIRON_CORE_ALREADY_TAKEN;
    }

    return result;
}
}

Player* GetMimironCoreCarrier(PlayerbotAI* botAI)
{
    if (!botAI)
        return nullptr;

    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    MimironState const* state = MimironStateOf(bot);
    ObjectGuid const latched = state ? state->fight.playerCoreCarrier : ObjectGuid::Empty;

    Player* melee = nullptr;
    Player* fallback = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        if (IsRealPlayer(member))
        {
            if (member->GetGUID() == latched || member->HasItemCount(ITEM_MIMIRON_MAGNETIC_CORE, 1, false))
                return member;

            continue;
        }

        if (!fallback)
            fallback = member;

        if (!melee && !PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsTank(member))
            melee = member;
    }

    return melee ? melee : fallback;
}

void LatchMimironCoreCarrier(MimironFightState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot) || !IsRealPlayer(member))
            continue;

        if (member->GetGUID() == state.playerCoreCarrier ||
            member->HasItemCount(ITEM_MIMIRON_MAGNETIC_CORE, 1, false))
        {
            state.playerCoreCarrier = member->GetGUID();
            return;
        }
    }
}

Creature* GetMimironCoreCorpse(Player* bot)
{
    if (!bot)
        return nullptr;

    MimironState const* state = MimironStateOf(bot);

    std::list<Creature*> assaultBots;
    bot->GetCreatureListWithEntryInGrid(assaultBots, NPC_ASSAULT_BOT, ULDUAR_MIMIRON_CORE_SEARCH_RANGE);

    Creature* nearest = nullptr;
    float nearestDist = 0.0f;
    for (Creature* corpse : assaultBots)
    {
        if (!corpse || corpse->IsAlive() || (state && state->fight.coreCorpses.count(corpse->GetGUID())) ||
            MimironCoreLootSlot(corpse) == MIMIRON_CORE_ALREADY_TAKEN)
            continue;

        float const dist = bot->GetExactDist2d(corpse);
        if (!nearest || dist < nearestDist)
        {
            nearest = corpse;
            nearestDist = dist;
        }
    }

    return nearest;
}

bool IsMimironCoreFetchDue(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || GetMimironCoreCarrier(botAI) != bot)
        return false;

    return bot->GetItemCount(ITEM_MIMIRON_MAGNETIC_CORE, false) < ULDUAR_MIMIRON_CORE_BANK &&
           GetMimironCoreCorpse(bot);
}

bool TakeMimironCore(Player* bot, Creature* corpse)
{
    if (!bot || !corpse)
        return false;

    ItemPosCountVec dest;
    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_MIMIRON_MAGNETIC_CORE, 1) != EQUIP_ERR_OK)
        return false;

    NoteMimironCoreCorpse(bot, corpse->GetGUID());

    int32 const slot = MimironCoreLootSlot(corpse);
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

bool IsMimironCoreUseReady(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return false;

    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
    if (!aerialCommandUnit || IsMimironAcuGrounded(botAI) ||
        !aerialCommandUnit->HasUnitMovementFlag(MOVEMENTFLAG_HOVER))
        return false;

    MimironState const* state = MimironStateOf(bot);
    if (state && state->fight.coreSpentMs &&
        GetMSTimeDiffToNow(state->fight.coreSpentMs) < ULDUAR_MIMIRON_CORE_ARM_MS)
        return false;

    return !bot->FindNearestCreature(NPC_MAGNETIC_CORE, ULDUAR_MIMIRON_CORE_PENDING_RANGE);
}

bool IsMimironCoreRunDue(PlayerbotAI* botAI, Player* bot)
{
    if (GetMimironCoreCarrier(botAI) != bot)
        return false;

    if (!GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return false;

    if (bot->HasItemCount(ITEM_MIMIRON_MAGNETIC_CORE, 1, false))
        return true;

    return GetMimironCoreCorpse(bot) != nullptr;
}
}
