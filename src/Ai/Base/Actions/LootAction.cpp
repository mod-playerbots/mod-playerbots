/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LootAction.h"
#include "BroadcastHelper.h"
#include "ChatHelper.h"
#include "Event.h"
#include "Group.h"
#include "GuildMgr.h"
#include "GuildTaskMgr.h"
#include "ItemUsageValue.h"
#include "LockpickTargetValue.h"
#include "LootObjectStack.h"
#include "LootStrategyValue.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotSpellRepository.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "UseItemAction.h"
#include <algorithm>
#include <set>
#include <unordered_set>
#include <vector>

namespace
{
// Blood of Innocents is a quest item, so the item class is ignored. Troll Sweat (gray) is listed for a lock.
std::unordered_set<uint32> const& GetLockKeyItems()
{
    static std::unordered_set<uint32> const items = []
    {
        std::unordered_set<uint32> keys;
        for (LockEntry const* lock : sLockStore)
            for (uint8 i = 0; i < MAX_LOCK_CASE; ++i)
            {
                if (lock->Type[i] != LOCK_KEY_ITEM || !lock->Index[i])
                    continue;

                ItemTemplate const* proto = sObjectMgr->GetItemTemplate(lock->Index[i]);
                if (proto && proto->Quality > ITEM_QUALITY_POOR)
                    keys.insert(lock->Index[i]);
            }

        return keys;
    }();

    return items;
}

// A SelfBot is its own master and loots keys for itself.
bool HasOtherGameClientMaster(PlayerbotAI* botAI)
{
    return botAI->HasGameClientMaster() && botAI->GetMaster() != botAI->GetBot();
}

// Unique keys cannot be taken by someone who already holds one.
bool CanTakeKey(Player* player, uint32 itemId)
{
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
    return proto && (!proto->MaxCount || !player->HasItemCount(itemId, proto->MaxCount, true));
}

// A dungeon key that a player with a game client in the bot's group can still take.
bool IsKeyForHuman(uint32 itemId, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !bot->GetMap()->IsNonRaidDungeon() || !HasOtherGameClientMaster(botAI) ||
        !GetLockKeyItems().contains(itemId))
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && (IsRealPlayer(member) || IsSelfBot(member)) && CanTakeKey(member, itemId))
            return true;
    }

    return false;
}
}  // namespace

bool LootAction::Execute(Event /*event*/)
{
    if (AI_VALUE(LootObjectStack*, "available loot")->IsLootPending() || bot->GetLootGUID() ||
        bot->IsNonMeleeSpellCast(false))
        return false;

    LootObject lootObject = AI_VALUE(LootObject, "nearest loot");
    if (lootObject.IsEmpty() || !AI_VALUE(LootObjectStack*, "available loot")->CanAttemptLoot(lootObject.guid))
        return false;

    if (!lootObject.IsLootPossible(bot))
    {
        AI_VALUE(LootObjectStack*, "available loot")->DeferLoot(lootObject.guid);
        return false;
    }

    LootObject prevLoot = AI_VALUE(LootObject, "loot target");
    if (!prevLoot.IsEmpty() && prevLoot.guid != lootObject.guid)
    {
        WorldPacket* packet = new WorldPacket(CMSG_LOOT_RELEASE, 8);
        *packet << prevLoot.guid;
        bot->GetSession()->QueuePacket(packet);
    }

    context->GetValue<LootObject>("loot target")->Set(lootObject);
    return true;
}

bool LootAction::isUseful()
{
    if (!sPlayerbotAIConfig.FreeMethodLoot && bot->GetGroup() && bot->GetGroup()->GetLootMethod() == FREE_FOR_ALL &&
        !IsSelfBot(bot))
        return false;

    LootObject lootTarget = AI_VALUE(LootObject, "loot target");
    LootObject nearest = AI_VALUE(LootObject, "nearest loot");
    if (lootTarget.IsEmpty() || nearest.IsEmpty() || nearest.guid == lootTarget.guid ||
        !AI_VALUE(LootObjectStack*, "available loot")->CanAttemptLoot(lootTarget.guid))
        return true;

    // Plain lookups: LootObject::GetWorldObject re-runs Refresh, which IsLootPossible below already pays.
    WorldObject* nearestObject = botAI->GetWorldObject(nearest.guid);
    WorldObject* currentObject = botAI->GetWorldObject(lootTarget.guid);
    if (!nearestObject || !currentObject)
        return true;

    // Leave a valid target only for a clearly closer one, so two equidistant corpses on either side
    // of an obstacle do not swap places on every tick.
    constexpr float lootSwitchMargin = 3.0f;
    if (bot->GetDistance(nearestObject) + lootSwitchMargin < bot->GetDistance(currentObject))
        return true;

    return !lootTarget.IsLootPossible(bot);
}

enum ProfessionSpells
{
    ALCHEMY = 2259,
    BLACKSMITHING = 2018,
    COOKING = 2550,
    ENCHANTING = 7411,
    ENGINEERING = 49383,
    FIRST_AID = 3273,
    FISHING = 7620,
    HERB_GATHERING = 2366,
    INSCRIPTION = 45357,
    JEWELCRAFTING = 25229,
    MINING = 2575,
    SKINNING = 8613,
    TAILORING = 3908
};

bool OpenLootAction::Execute(Event /*event*/)
{
    LootObjectStack* availableLoot = AI_VALUE(LootObjectStack*, "available loot");
    if (availableLoot->IsLootPending() || bot->GetLootGUID() || bot->IsNonMeleeSpellCast(false))
        return false;

    LootObject lootObject = AI_VALUE(LootObject, "loot target");
    if (lootObject.IsEmpty() || !availableLoot->CanAttemptLoot(lootObject.guid))
        return false;

    // true without looting: false lets lower actions undo the stop this tick.
    if ((bot->isMoving() || bot->IsMounted()) && lootObject.IsAtInteractDistance(bot))
    {
        bool const wasMoving = bot->isMoving();
        if (wasMoving)
            bot->StopMoving();
        if (bot->IsMounted())
            bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
        botAI->SetNextCheckDelay(wasMoving ? sPlayerbotAIConfig.LootDelay : sPlayerbotAIConfig.ReactDelay);
        return true;
    }

    bool const result = DoLoot(lootObject);
    if (result)
        availableLoot->BeginLoot(lootObject.guid);
    else
    {
        availableLoot->DeferLoot(lootObject.guid);
        if (AI_VALUE(LootObject, "loot target").guid == lootObject.guid)
            context->GetValue<LootObject>("loot target")->Set(LootObject());
    }

    return result;
}

bool OpenLootAction::DoLoot(LootObject& lootObject)
{
    if (lootObject.IsEmpty() || !lootObject.IsLootPossible(bot))
        return false;

    Creature* creature = botAI->GetCreature(lootObject.guid);
    if (creature && !bot->IsWithinDistInMap(creature, INTERACTION_DISTANCE))
        return false;

    if (creature && creature->HasFlag(UNIT_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE))
    {
        WorldPacket* packet = new WorldPacket(CMSG_LOOT, 8);
        *packet << lootObject.guid;
        bot->GetSession()->QueuePacket(packet);
        // bot->GetSession()->HandleLootOpcode(packet);
        botAI->SetNextCheckDelay(sPlayerbotAIConfig.LootDelay);
        return true;
    }

    if (creature)
    {
        SkillType skill = creature->GetCreatureTemplate()->GetRequiredLootSkill();
        if (!CanOpenLock(skill, lootObject.reqSkillValue))
            return false;

        switch (skill)
        {
            case SKILL_ENGINEERING:
                return botAI->HasSkill(SKILL_ENGINEERING) ? botAI->CastSpell(ENGINEERING, creature) : false;
            case SKILL_HERBALISM:
                return botAI->HasSkill(SKILL_HERBALISM) ? botAI->CastSpell(32605, creature) : false;
            case SKILL_MINING:
                return botAI->HasSkill(SKILL_MINING) ? botAI->CastSpell(32606, creature) : false;
            default:
                return botAI->HasSkill(SKILL_SKINNING) ? botAI->CastSpell(SKINNING, creature) : false;
        }
    }

    GameObject* go = botAI->GetGameObject(lootObject.guid);
    if (go && !go->IsAtInteractDistance(bot))
        return false;

    if (go && (go->GetGoState() != GO_STATE_READY))
        return false;

    // This prevents dungeon chests like Tribunal Chest (Halls of Stone) from being ninja'd by the bots.
    // Quest objects carry the same flag but are gated on quest state, which ActivateToQuest answers.
    if (go && go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_INTERACT_COND) && !go->ActivateToQuest(bot))
        return false;

    // This prevents raid chests like Gunship Armory (ICC) from being ninja'd by the bots
    if (go && go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE))
        return false;

    if (lootObject.reqItem)
    {
        Item* key = bot->GetItemByEntry(lootObject.reqItem);
        if (!key)
            return false;

        UseItemAction useItem(botAI);
        return useItem.UseItemOnGameObject(key, lootObject.guid);
    }

    if (lootObject.skillId == SKILL_MINING)
        return botAI->HasSkill(SKILL_MINING) ? botAI->CastSpell(MINING, bot) : false;

    if (lootObject.skillId == SKILL_HERBALISM)
        return botAI->HasSkill(SKILL_HERBALISM) ? botAI->CastSpell(HERB_GATHERING, bot) : false;

    uint32 spellId = GetOpeningSpell(lootObject);
    if (!spellId)
        return false;

    return botAI->CastSpell(spellId, bot);
}

uint32 OpenLootAction::GetOpeningSpell(LootObject& lootObject)
{
    if (GameObject* go = botAI->GetGameObject(lootObject.guid))
        if (go->isSpawned())
            return GetOpeningSpell(lootObject, go);

    return 0;
}

uint32 OpenLootAction::GetOpeningSpell(LootObject& lootObject, GameObject* go)
{
    for (PlayerSpellMap::iterator itr = bot->GetSpellMap().begin(); itr != bot->GetSpellMap().end(); ++itr)
    {
        uint32 spellId = itr->first;

        if (itr->second->State == PLAYERSPELL_REMOVED || !itr->second->Active)
            continue;

        if (spellId == MINING || spellId == HERB_GATHERING)
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (!spellInfo)
            continue;

        if (CanOpenLock(lootObject, spellInfo, go))
            return spellId;
    }

    for (uint32 spellId : PlayerbotSpellRepository::Instance().GetOpeningSpells(lootObject.GetLockType()))
    {
        if (spellId == MINING || spellId == HERB_GATHERING)
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (spellInfo && CanOpenLock(lootObject, spellInfo, go))
            return spellId;
    }

    return sPlayerbotAIConfig.OpenGoSpell;
}

bool OpenLootAction::CanOpenLock(LootObject& lootObject, SpellInfo const* spellInfo, GameObject* /*go*/)
{
    if (!lootObject.GetLockType())
        return false;

    for (uint8 effIndex = 0; effIndex <= EFFECT_2; effIndex++)
    {
        // The MiscValue of a Skinning effect is a gathering kind, not a lock type. The creature Herb Gathering
        // (32605) has 1, the lock type of Pick Lock.
        if (spellInfo->Effects[effIndex].Effect != SPELL_EFFECT_OPEN_LOCK)
            continue;

        if (uint32(spellInfo->Effects[effIndex].MiscValue) == lootObject.GetLockType())
            return CanOpenLock(lootObject.skillId, lootObject.reqSkillValue);
    }

    return false;
}

bool OpenLootAction::CanOpenLock(uint32 skillId, uint32 reqSkillValue)
{
    if (skillId == SKILL_NONE)
        return true;

    uint32 skillValue = bot->GetSkillValue(skillId);
    return skillValue >= reqSkillValue || !reqSkillValue;
}

/*
uint32 StoreLootAction::RoundPrice(double price)
{
    if (price < 100)
    {
        return (uint32)price;
    }

    if (price < 10000)
    {
        return (uint32)(price / 100.0) * 100;
    }

    if (price < 100000)
    {
        return (uint32)(price / 1000.0) * 1000;
    }

    return (uint32)(price / 10000.0) * 10000;
}

bool StoreLootAction::AuctionItem(uint32 itemId)
{
    ItemTemplate const* proto = sItemStorage.LookupEntry<ItemTemplate>(itemId);
    if (!proto)
        return false;

    if (!proto || proto->Bonding == BIND_WHEN_PICKED_UP || proto->Bonding == BIND_QUEST_ITEM)
        return false;

    Item* oldItem = bot->GetItemByEntry(itemId);
    if (!oldItem)
        return false;

    AuctionHouseEntry const* ahEntry = AuctionHouseMgr::GetAuctionHouseEntry(unit->getFaction());
    if (!ahEntry)
        return false;

    AuctionHouseObject* auctionHouse = sAuctionMgr->GetAuctionsMap(ahEntry);

    uint32 price = oldItem->GetCount() * proto->BuyPrice * sRandomPlayerbotMgr.GetBuyMultiplier(bot);

uint32 stackCount = urand(1, proto->GetMaxStackSize());
    if (!price || !stackCount)
        return false;

    if (!stackCount)
        stackCount = 1;

    if (urand(0, 100) <= sAhBotConfig.underPriceProbability * 100)
        price = price * 100 / urand(100, 200);

    uint32 bidPrice = RoundPrice(stackCount * price);
    uint32 buyoutPrice = RoundPrice(stackCount * urand(price, 4 * price / 3));

    Item* item = Item::CreateItem(proto->ItemId, stackCount);
    if (!item)
        return false;

    uint32 auction_time = uint32(urand(8, 24) * HOUR * sWorld->getConfig(CONFIG_FLOAT_RATE_AUCTION_TIME));

    AuctionEntry* auctionEntry = new AuctionEntry;
    auctionEntry->Id = sObjectMgr->GenerateAuctionID();
    auctionEntry->itemGuidLow = item->GetGUID().GetCounter();
    auctionEntry->itemTemplate = item->GetEntry();
    auctionEntry->itemCount = item->GetCount();
    auctionEntry->itemRandomPropertyId = item->GetItemRandomPropertyId();
    auctionEntry->owner = bot->GetGUID().GetCounter();
    auctionEntry->startbid = bidPrice;
    auctionEntry->bidder = 0;
    auctionEntry->bid = 0;
    auctionEntry->buyout = buyoutPrice;
    auctionEntry->expireTime = time(nullptr) + auction_time;
    //auctionEntry->moneyDeliveryTime = 0;
    auctionEntry->deposit = 0;
    auctionEntry->auctionHouseEntry = ahEntry;

    auctionHouse->AddAuction(auctionEntry);

    sAuctionMgr.AddAItem(item);

    item->SaveToDB();
    auctionEntry->SaveToDB();

    LOG_ERROR("playerbots", "AhBot {} added {} of {} to auction {} for {}..{}", bot->GetName().c_str(), stackCount,
proto->Name1.c_str(), 1, bidPrice, buyoutPrice);

    if (oldItem->GetCount() > stackCount)
        oldItem->SetCount(oldItem->GetCount() - stackCount);
    else
        bot->RemoveItem(item->GetBagSlot(), item->GetSlot(), true);

    return true;
}
*/

// Only what the receiver can still take: an item left for nobody keeps the corpse lootable.
static bool ShouldLeaveForReceiver(ItemTemplate const* proto, Player* receiver)
{
    // Every group member gets its own copy of a multi-drop item.
    if (proto->HasFlag(ITEM_FLAG_MULTI_DROP))
        return false;

    if (receiver->HasQuestForItem(proto->ItemId))
        return true;

    if (!proto->StartQuest)
        return false;

    // Same conditions as LootItem::AllowedForPlayer.
    uint32 prevQuestId = 0;
    if (Quest const* startQuest = sObjectMgr->GetQuestTemplate(proto->StartQuest))
        prevQuestId = startQuest->GetPrevQuestId();

    return receiver->GetQuestStatus(proto->StartQuest) == QUEST_STATUS_NONE &&
           !receiver->GetQuestRewardStatus(proto->StartQuest) &&
           !(proto->MaxCount && receiver->HasItemCount(proto->ItemId, proto->MaxCount, true)) &&
           (!prevQuestId || receiver->GetQuestRewardStatus(prevQuestId));
}

static bool ShouldLeaveForReceivers(ItemTemplate const* proto, std::vector<Player*> const& receivers)
{
    return std::any_of(receivers.begin(), receivers.end(),
                       [proto](Player* receiver) { return ShouldLeaveForReceiver(proto, receiver); });
}

bool StoreLootAction::Execute(Event event)
{
    WorldPacket p(event.getPacket());  // (8+1+4+1+1+4+4+4+4+4+1)
    ObjectGuid guid;
    uint8 loot_type;
    uint32 gold = 0;
    uint8 items = 0;
    uint8 autostored = 0;

    p.rpos(0);
    if (p.size() < 9)
        return false;

    p >> guid;       // 8 corpse/gameobject guid
    p >> loot_type;  // 1 loot type

    LootObjectStack* availableLoot = AI_VALUE(LootObjectStack*, "available loot");
    ObjectGuid currentLoot = bot->GetLootGUID();
    if (loot_type == LOOT_NONE)
    {
        availableLoot->RetryLoot(guid);
        if (AI_VALUE(LootObject, "loot target").guid == guid)
            context->GetValue<LootObject>("loot target")->Set(LootObject());
        return false;
    }

    if (currentLoot && currentLoot != guid)
    {
        availableLoot->CancelLoot(guid);
        return false;
    }

    if (p.size() < 14)
        return false;

    p >> gold;
    p >> items;
    if (p.size() - p.rpos() < size_t(items) * 22)
        return false;

    availableLoot->LootOpened(guid);

    // A chest that is not consumed is closed again right after the loot, so its state does not end "pick lock target".
    LockpickTarget& lockpickTarget = AI_VALUE(LockpickTarget&, "lockpick target");
    if (lockpickTarget.Guid == guid)
        lockpickTarget.Clear();

    if (!currentLoot)
        bot->SetLootGUID(guid);

    std::vector<Player*> const questLootReceivers = LootObject::GetQuestLootReceivers(bot, guid.IsCreatureOrVehicle());
    bool const isOrdered = availableLoot->IsOrdered(guid);
    bool hasGroupItem = false;

    if (gold > 0)
    {
        WorldPacket* packet = new WorldPacket(CMSG_LOOT_MONEY, 0);
        bot->GetSession()->QueuePacket(packet);
        // bot->GetSession()->HandleLootMoneyOpcode(packet);
    }

    for (uint8 i = 0; i < items; ++i)
    {
        uint32 itemid;
        uint32 itemcount;
        uint8 lootslot_type;
        uint8 itemindex;

        p >> itemindex;
        p >> itemid;
        p >> itemcount;
        p.read_skip<uint32>();  // display id
        p.read_skip<uint32>();  // randomSuffix
        p.read_skip<uint32>();  // randomPropertyId
        p >> lootslot_type;     // 0 = can get, 1 = look only, 2 = master get

        if (lootslot_type != LOOT_SLOT_TYPE_ALLOW_LOOT && lootslot_type != LOOT_SLOT_TYPE_OWNER)
        {
            hasGroupItem = true;
            continue;
        }

        if (loot_type != LOOT_SKINNING && !IsLootAllowed(itemid, botAI))
            continue;

        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemid);
        if (!proto)
            continue;

        // Opening spells deliver gameobject loot as LOOT_SKINNING, which skips IsLootAllowed above.
        if (loot_type == LOOT_SKINNING && !isOrdered && ShouldLeaveForReceivers(proto, questLootReceivers))
            continue;

        // Skip loot that isn't useful when bags are nearly full.
        if (!IsRealPlayer(botAI->GetMaster()) && AI_VALUE(uint8, "bag space") > 80)
        {
            ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", itemid);
            bool const isUsefulItem = proto->StartQuest ||
                                      (usage != ITEM_USAGE_NONE && usage != ITEM_USAGE_VENDOR && usage != ITEM_USAGE_AH);

            if (isUsefulItem)
            {
                ItemPosCountVec dest;
                if (bot->CanStoreNewItem(INVENTORY_SLOT_BAG_0, NULL_SLOT, dest, itemid, itemcount) != EQUIP_ERR_OK)
                    continue;
            }
            else
            {
                uint32 maxStack = proto->GetMaxStackSize();
                if (maxStack == 1)
                    continue;

                std::vector<Item*> found = parseItems(chat->FormatItem(proto));
                bool hasFreeStack = false;
                for (auto stack : found)
                {
                    if (stack->GetCount() + itemcount < maxStack)
                    {
                        hasFreeStack = true;
                        break;
                    }
                }

                if (!hasFreeStack)
                    continue;
            }
        }

        Player* master = botAI->GetMaster();
        if (sRandomPlayerbotMgr.IsRandomBot(bot) && master)
        {
            uint32 price = itemcount * proto->BuyPrice * sRandomPlayerbotMgr.GetBuyMultiplier(bot) + gold;
            if (price)
                sRandomPlayerbotMgr.AddTradeDiscount(bot, master, price);

            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (ref->GetSource() != bot)
                        GuildTaskMgr::instance().CheckItemTask(itemid, itemcount, ref->GetSource(), bot);
        }

        WorldPacket* packet = new WorldPacket(CMSG_AUTOSTORE_LOOT_ITEM, 1);
        *packet << itemindex;
        bot->GetSession()->QueuePacket(packet);
        // bot->GetSession()->HandleAutostoreLootItemOpcode(packet);
        botAI->SetNextCheckDelay(sPlayerbotAIConfig.LootDelay);
        ++autostored;

        if (proto->Quality > ITEM_QUALITY_NORMAL && !urand(0, 50) &&
            botAI->HasStrategy("emote", BOT_STATE_NON_COMBAT) && sPlayerbotAIConfig.RandomBotEmote)
            botAI->PlayEmote(TEXT_EMOTE_CHEER);

        if (proto->Quality >= ITEM_QUALITY_RARE && !urand(0, 1) && botAI->HasStrategy("emote", BOT_STATE_NON_COMBAT) &&
            sPlayerbotAIConfig.RandomBotEmote)
            botAI->PlayEmote(TEXT_EMOTE_CHEER);

        BroadcastHelper::BroadcastLootingItem(botAI, bot, proto);
    }

    // Nothing storable: defer instead of reopening the window in a loop. Corpses too: a key
    // left for a human stays on the corpse, and a removed corpse is re-added at once.
    if (autostored == 0)
    {
        if (isOrdered && (gold > 0 || hasGroupItem))
            availableLoot->EndOrder();

        availableLoot->DeferLoot(guid);
    }
    else
        availableLoot->Remove(guid);

    if (AI_VALUE(LootObject, "loot target").guid == guid)
        context->GetValue<LootObject>("loot target")->Set(LootObject());

    // release loot
    WorldPacket* packet = new WorldPacket(CMSG_LOOT_RELEASE, 8);
    *packet << guid;
    bot->GetSession()->QueuePacket(packet);
    // bot->GetSession()->HandleLootReleaseOpcode(packet);
    return true;
}

bool StoreLootAction::IsLootAllowed(uint32 itemid, PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    LootStrategy* lootStrategy = AI_VALUE(LootStrategy*, "loot strategy");

    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemid);
    if (!proto)
        return false;

    std::set<uint32>& lootItems = AI_VALUE(std::set<uint32>&, "always loot list");
    if (lootItems.find(itemid) != lootItems.end())
        return true;

    // Loot from an item in the bot's own bags can't go to anyone else.
    ObjectGuid const lootTargetGuid = AI_VALUE(LootObject, "loot target").guid;
    if (!lootTargetGuid.IsItem() &&
        ShouldLeaveForReceivers(
            proto, LootObject::GetQuestLootReceivers(botAI->GetBot(), lootTargetGuid.IsCreatureOrVehicle())))
        return false;

    uint32 max = proto->MaxCount;
    if (max > 0 && botAI->GetBot()->HasItemCount(itemid, max, true))
        return false;

    if (proto->StartQuest)
    {
        return true;
    }

    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 entry = botAI->GetBot()->GetQuestSlotQuestId(slot);
        Quest const* quest = sObjectMgr->GetQuestTemplate(entry);
        if (!quest)
            continue;

        for (uint8 i = 0; i < 4; i++)
        {
            if (quest->RequiredItemId[i] == itemid)
            {
                return true;
            }
        }
    }

    // if (proto->Bonding == BIND_QUEST_ITEM ||  //Still testing if it works ok without these lines.
    //     proto->Bonding == BIND_QUEST_ITEM1 || //Eventually this has to be removed.
    //     proto->Class == ITEM_CLASS_QUEST)
    //{

    if (IsKeyForHuman(itemid, botAI))
        return false;

    bool canLoot = lootStrategy->CanLoot(proto, context);
    // if (canLoot && proto->Bonding == BIND_WHEN_PICKED_UP && IsRealPlayer(botAI->GetMaster()))
    // canLoot = sPlayerbotAIConfig.IsInRandomAccountList(botAI->GetBot()->GetSession()->GetAccountId());

    return canLoot;
}

// A white key is visible only to the round-robin looter until they release the corpse, which a busy bot may do late.
void StoreLootAction::HandOffKeyClaim(Creature* creature)
{
    if (!creature || !creature->GetMap()->IsNonRaidDungeon() || !creature->loot.roundRobinPlayer)
        return;

    Player* holder = ObjectAccessor::FindPlayer(creature->loot.roundRobinPlayer);
    PlayerbotAI* botAI = holder ? GET_PLAYERBOT_AI(holder) : nullptr;
    if (!botAI || !HasOtherGameClientMaster(botAI))
        return;

    // Under master loot a white key stays behind the round-robin claim too.
    Group* group = holder->GetGroup();
    if (!group || group->GetLootMethod() == FREE_FOR_ALL)
        return;

    bool const roundRobin = group->GetLootMethod() == ROUND_ROBIN;
    uint32 keyId = 0;
    for (LootItem const& item : creature->loot.items)
    {
        // Free-for-all keys (Crescent Key) give every player their own copy.
        if (!item.is_looted && !item.freeforall && (item.is_underthreshold || roundRobin) &&
            GetLockKeyItems().contains(item.itemid) && !IsLootAllowed(item.itemid, botAI))
        {
            keyId = item.itemid;
            break;
        }
    }

    if (!keyId)
        return;

    Player* newLooter = nullptr;
    Player* master = botAI->GetMaster();
    if (master->GetGroup() == group && master->IsAtLootRewardDistance(creature) && CanTakeKey(master, keyId))
        newLooter = master;

    for (GroupReference* ref = group->GetFirstMember(); ref && !newLooter; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && (IsRealPlayer(member) || IsSelfBot(member)) && member->IsAtLootRewardDistance(creature) &&
            CanTakeKey(member, keyId))
            newLooter = member;
    }

    if (!newLooter)
        return;

    creature->loot.roundRobinPlayer = newLooter->GetGUID();
    group->SendLooter(creature, newLooter);
    creature->ForceValuesUpdateAtIndex(UNIT_DYNAMIC_FLAGS);
}

bool ReleaseLootAction::Execute(Event /*event*/)
{
    ObjectGuid guid = bot->GetLootGUID();
    if (!guid)
        return false;

    WorldPacket* packet = new WorldPacket(CMSG_LOOT_RELEASE, 8);
    *packet << guid;
    bot->GetSession()->QueuePacket(packet);
    return true;
}
