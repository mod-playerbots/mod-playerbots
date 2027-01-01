/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UseItemAction.h"
#include "AcceptQuestAction.h"
#include "ChatHelper.h"
#include "Creature.h"
#include "Event.h"
#include "ItemPackets.h"
#include "ItemUsageValue.h"
#include "LootObjectStack.h"
#include "OffensivePotionsStrategy.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RandomItemMgr.h"
#include "ServerFacade.h"
#include "SmartScriptMgr.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>
#include <vector>

namespace
{
bool CanUseOnTheMove(ItemTemplate const* proto)
{
    if (proto->Class != ITEM_CLASS_CONSUMABLE)
        return false;

    constexpr uint32 brokenByMovement =
        AURA_INTERRUPT_FLAG_MOVE | AURA_INTERRUPT_FLAG_TURNING | AURA_INTERRUPT_FLAG_NOT_SEATED;

    bool hasSpell = false;
    for (auto const& itemSpell : proto->Spells)
    {
        if (itemSpell.SpellId <= 0)
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(itemSpell.SpellId);
        if (!spellInfo || spellInfo->CalcCastTime() || spellInfo->IsChanneled() ||
            (spellInfo->AuraInterruptFlags & brokenByMovement))
            return false;

        hasSpell = true;
    }

    return hasSpell;
}

constexpr uint32 SPELL_BLOODLUST = 2825;
constexpr uint32 SPELL_HEROISM = 32182;
constexpr uint32 SPELL_EXHAUSTION = 57723;
constexpr uint32 SPELL_SATED = 57724;

bool HasBloodlust(Player* bot) { return bot->HasAura(SPELL_BLOODLUST) || bot->HasAura(SPELL_HEROISM); }

bool CanGetBloodlust(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || bot->HasAura(SPELL_EXHAUSTION) || bot->HasAura(SPELL_SATED))
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        for (uint32 spellId : {SPELL_BLOODLUST, SPELL_HEROISM})
        {
            if (member->HasSpell(spellId) && !member->GetSpellHistory()->HasCooldown(spellId))
                return true;
        }
    }

    return false;
}

Item* FindOffensivePotion(Player* bot, bool hasBloodlust)
{
    for (uint32 itemId : RandomItemMgr::GetOffensivePotions(bot, hasBloodlust))
    {
        Item* potion = bot->GetItemByEntry(itemId);
        if (potion && bot->CanUseItem(potion) == EQUIP_ERR_OK)
            return potion;
    }

    return nullptr;
}

bool IsFightingBoss(Player* bot)
{
    for (auto const& [guid, combatRef] : bot->GetCombatManager().GetPvECombatRefs())
    {
        Creature* creature = combatRef->GetOther(bot)->ToCreature();
        if (creature && (creature->IsDungeonBoss() || creature->isWorldBoss()))
            return true;
    }

    return false;
}

// Some scripts run when a use is reported, even if the lock blocks a direct use. Lady Vashj's Bridge Console
// is one. Locks that take a key are left out, because the bot still needs the key.
bool RunsScriptOnReportUse(GameObject* go)
{
    LockEntry const* lock = sLockStore.LookupEntry(go->GetGOInfo()->GetLockId());
    if (!lock || go->GetAIName() != "SmartGameObjectAI" ||
        std::find(std::begin(lock->Type), std::end(lock->Type), uint32(LOCK_KEY_ITEM)) != std::end(lock->Type))
    {
        return false;
    }

    // Same order as SmartScript::GetScript: the events of the spawn, or else those of the entry.
    SmartAIEventList const* events =
        &sSmartScriptMgr->GetScript(-static_cast<int32>(go->GetSpawnId()), SMART_SCRIPT_TYPE_GAMEOBJECT);
    if (events->empty())
        events = &sSmartScriptMgr->GetScript(go->GetEntry(), SMART_SCRIPT_TYPE_GAMEOBJECT);

    // Filter 1 skips the event when the use is reported.
    for (SmartScriptHolder const& holder : *events)
    {
        if (holder.GetEventType() == SMART_EVENT_GOSSIP_HELLO && holder.event.gossipHello.filter != 1)
            return true;
    }

    return false;
}
}  // namespace

static constexpr uint32 SPELL_LEARNING_1 = 483;
static constexpr uint32 SPELL_LEARNING_2 = 55884;

bool UseItemAction::Execute(Event event)
{
    std::string name = event.getParam();
    if (name.empty())
        name = itemName;

    std::vector<Item*> items = AI_VALUE2(std::vector<Item*>, "inventory items", name);
    GuidVector gos = chat->parseGameobjects(name);

    // Automatic use, such as "rpg use", does not have an owner.
    bool const isOrder = event.HasOwner();
    LootObjectStack* availableLoot = isOrder ? AI_VALUE(LootObjectStack*, "available loot") : nullptr;
    if (isOrder)
    {
        // Refuse a new order here, or it ends the order that the bot is still carrying out.
        if (bot->IsNonMeleeSpellCast(false, false, true) || availableLoot->IsOrdered(bot->GetLootGUID()))
        {
            botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "gameobject_cannot_interact_error",
                "Cannot interact while dead, flying, remotely controlled, casting, or looting", {}));
            return false;
        }

        availableLoot->EndOrder();
    }

    if (gos.empty())
    {
        if (!items.empty())
        {
            return UseItemAuto(*items.begin());
        }
    }
    else
    {
        if (items.empty())
            return UseGameObject(*gos.begin(), isOrder);

        ObjectGuid const guid = *gos.begin();
        GameObject* go = botAI->GetGameObject(guid);
        bool const isLootOrder = isOrder && go && go->GetGOInfo()->GetLootId();
        if (isLootOrder)
            availableLoot->OrderLoot(guid);

        if (UseItemOnGameObject(*items.begin(), guid))
        {
            if (isLootOrder)
                availableLoot->BeginLoot(guid);

            return true;
        }

        if (isLootOrder)
            availableLoot->EndOrder();

        botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "gameobject_open_failed_error", "Could not approach or open the game object", {}));
        return false;
    }

    botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault("use_item_none_available",
                                                                      "No items (or game objects) available", {}));
    return false;
}

bool UseItemAction::UseGameObject(ObjectGuid guid, bool isOrder)
{
    LootObjectStack* availableLoot = AI_VALUE(LootObjectStack*, "available loot");
    auto fail = [this, availableLoot, isOrder](char const* name, char const* defaultText)
    {
        if (isOrder)
            availableLoot->EndOrder();

        botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(name, defaultText, {}));
        return false;
    };

    GameObject* go = botAI->GetGameObject(guid);
    if (!go || !go->isSpawned())
        return fail("gameobject_unavailable_error", "Game object is no longer available");

    if (sPlayerbotAIConfig.DisallowedGameObjects.contains(go->GetEntry()))
        return fail("gameobject_disallowed_error", "Game object is disallowed by configuration");

    if (sPlayerbotAIConfig.LootDistance && bot->GetDistance(go) > sPlayerbotAIConfig.LootDistance)
        return fail("gameobject_outside_loot_distance_error", "Game object is outside the configured loot distance");

    if (go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE) ||
        (go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_INTERACT_COND) && !go->ActivateToQuest(bot)))
        return fail("gameobject_not_eligible_error", "Game object is not currently eligible for interaction");

    if (!bot->IsAlive() || bot->IsInFlight() || bot->m_mover != bot || bot->IsNonMeleeSpellCast(false) ||
        bot->GetLootGUID())
        return fail("gameobject_cannot_interact_error",
                    "Cannot interact while dead, flying, remotely controlled, casting, or looting");

    if (go->GetGoType() == GAMEOBJECT_TYPE_CHEST || go->GetGOInfo()->GetLootId())
    {
        if (isOrder)
            availableLoot->OrderLoot(guid);

        LootObject loot(bot, guid);
        if (!loot.IsLootPossible(bot))
            return fail("gameobject_cannot_loot_error",
                        "Cannot loot this object: check quest, skill, tools, key, and object state");

        bool inRange = go->IsAtInteractDistance(bot);
        if (botAI->HasStrategy("stay", BOT_STATE_NON_COMBAT) && bot->GetDistance(go) > CONTACT_DISTANCE)
            return fail("gameobject_stay_out_of_range_error", "Game object is out of reach while staying");

        bool canContinue =
            botAI->HasStrategy("loot", BOT_STATE_NON_COMBAT) || botAI->HasStrategy("gather", BOT_STATE_NON_COMBAT);
        if (!inRange && !canContinue)
            return fail("gameobject_approach_unavailable_error",
                        "Move closer or enable the loot or gather strategy to approach this object");

        LootObject previous = AI_VALUE(LootObject, "loot target");
        bool added = availableLoot->Add(guid);
        context->GetValue<LootObject>("loot target")->Set(loot);

        std::string objectName = chat->FormatGameobject(go);
        bool requested = botAI->DoSpecificAction(inRange ? "open loot" : "move to loot", Event(), true);
        if (!requested)
        {
            if (added && availableLoot->CanAttemptLoot(guid))
                availableLoot->Remove(guid);
            if (previous.guid != guid || availableLoot->CanAttemptLoot(previous.guid))
                context->GetValue<LootObject>("loot target")->Set(previous);
            else
                context->GetValue<LootObject>("loot target")->Set(LootObject());
            return fail("gameobject_open_failed_error", "Could not approach or open the game object");
        }

        botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            inRange && requested ? "gameobject_open_requested" : "gameobject_loot_queued",
            inRange && requested ? "Opening requested: %gameobject" : "Queued for looting: %gameobject",
            {{"%gameobject", objectName}}));
        return true;
    }

    if (!go->IsWithinDistInMap(bot, go->GetInteractionDistance()))
        return fail("gameobject_interact_out_of_range_error", "Move closer to interact with this game object");

    if (isOrder && go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_IN_USE))
        return fail("gameobject_not_eligible_error", "Game object is not currently eligible for interaction");

    // The core ignores a direct use if the key has its own "open lock" spell.
    bool const canUseDirectly = go->CanBeUsedDirectlyBy(bot);
    if (isOrder && !canUseDirectly)
    {
        if (Item* key = FindLockKey(go))
        {
            return UseItemOnGameObject(key, guid) ||
                   fail("gameobject_open_failed_error", "Could not approach or open the game object");
        }
    }

    uint32 const lockId = go->GetGOInfo()->GetLockId();
    if (lockId && go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_LOCKED))
        return fail("gameobject_nonloot_locked_error", "This non-loot object requires an opening spell or key");

    if (bot->isMoving())
        bot->StopMoving();
    ServerFacade::instance().SetFacingTo(bot, go);

    WorldPacket use(CMSG_GAMEOBJ_USE, 8);
    use << guid;
    bot->GetSession()->HandleGameObjectUseOpcode(use);

    go = botAI->GetGameObject(guid);
    bool runsScript = false;
    if (go && go->isSpawned() && go->IsWithinDistInMap(bot, INTERACTION_DISTANCE))
    {
        runsScript = isOrder && !canUseDirectly && RunsScriptOnReportUse(go);
        WorldPacket report(CMSG_GAMEOBJ_REPORT_USE, 8);
        report << guid;
        bot->GetSession()->HandleGameobjectReportUse(report);
    }

    if (isOrder && !canUseDirectly && !runsScript)
    {
        if (lockId)
            return fail("gameobject_nonloot_locked_error", "This non-loot object requires an opening spell or key");

        return fail("gameobject_not_eligible_error", "Game object is not currently eligible for interaction");
    }

    botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "gameobject_interaction_requested", "Game object interaction requested", {}));
    return true;
}

Item* UseItemAction::FindLockKey(GameObject* go)
{
    LockEntry const* lock = sLockStore.LookupEntry(go->GetGOInfo()->GetLockId());
    if (!lock)
        return nullptr;

    for (uint8 i = 0; i < MAX_LOCK_CASE; ++i)
    {
        if (lock->Type[i] != LOCK_KEY_ITEM || !lock->Index[i])
            continue;

        if (Item* key = bot->GetItemByEntry(lock->Index[i]))
            return key;
    }

    return nullptr;
}

bool UseItemAction::UseItemAuto(Item* item) { return UseItem(item, ObjectGuid::Empty, nullptr); }

bool UseItemAction::UseItemOnGameObject(Item* item, ObjectGuid go) { return UseItem(item, go, nullptr); }

bool UseItemAction::UseItemOnItem(Item* item, Item* itemTarget) { return UseItem(item, ObjectGuid::Empty, itemTarget); }

bool UseItemAction::UseItem(Item* item, ObjectGuid goGuid, Item* itemTarget, Unit* unitTarget)
{
    if (bot->CanUseItem(item) != EQUIP_ERR_OK)
        return false;

    // Skip the autorepeat slot: Auto Shot and wand Shoot stay in it between shots.
    if (bot->IsNonMeleeSpellCast(false, false, true))
        return false;

    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint8 cast_count = 1;
    ObjectGuid item_guid = item->GetGUID();
    uint32 glyphIndex = 0;
    uint8 castFlags = 0;
    uint32 targetFlag = TARGET_FLAG_NONE;
    GameObject* goTarget = goGuid ? botAI->GetGameObject(goGuid) : nullptr;
    if (goGuid && (!goTarget || !goTarget->isSpawned()))
        return false;

    if (goTarget)
    {
        // A follow generator moves the bot again after StopMoving, and a move cancels the cast.
        if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
            bot->GetMotionMaster()->Clear();

        bot->StopMoving();
    }

    uint32 spellId = 0;
    ItemTemplate const* itemProto = item->GetTemplate();
    bool const isGenericLearnItem =
        itemProto->Spells[0].SpellId == SPELL_LEARNING_1 || itemProto->Spells[0].SpellId == SPELL_LEARNING_2;

    if (isGenericLearnItem)
    {
        if (bot->HasSpell(itemProto->Spells[1].SpellId))
            return false;
    }
    else if (itemProto->Spells[0].SpellId)
    {
        // Older/direct layout: Spells[0] itself teaches the spell(s), via one or
        // more SPELL_EFFECT_LEARN_SPELL effects (not necessarily in effect slot 0).
        if (SpellInfo const* learnSpellInfo = sSpellMgr->GetSpellInfo(itemProto->Spells[0].SpellId))
        {
            bool foundLearnEffect = false;
            bool allKnown = true;
            for (auto const& effect : learnSpellInfo->Effects)
            {
                if (effect.Effect != SPELL_EFFECT_LEARN_SPELL || !effect.TriggerSpell)
                    continue;

                foundLearnEffect = true;
                if (!bot->HasSpell(effect.TriggerSpell))
                {
                    allKnown = false;
                    break;
                }
            }

            if (foundLearnEffect && allKnown)
                return false;
        }
    }

    // Only check index 0 for generic-learn items; slot 1 is the taught spell id
    uint8 const spellSlotLimit = isGenericLearnItem ? 1 : MAX_ITEM_PROTO_SPELLS;

    for (uint8 i = 0; i < spellSlotLimit; ++i)
    {
        if (itemProto->Spells[i].SpellId > 0)
        {
            spellId = itemProto->Spells[i].SpellId;
            bool canCast = goTarget ? botAI->CanCastSpell(spellId, goTarget, false, item)
                                    : botAI->CanCastSpell(spellId, bot, false, itemTarget, item);
            if (!canCast)
                return false;
        }
    }

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex << slot << cast_count << spellId << item_guid << glyphIndex << castFlags;

    bool targetSelected = false;

    std::string itemText = chat->FormatItem(item->GetTemplate());
    std::string targetText;

    if (item->GetTemplate()->Stackable > 1)
    {
        uint32 count = item->GetCount();
        if (count > 1)
            itemText += " (" + std::to_string(count) + " available)";
        else
            itemText += " (the last one!)";
    }

    if (goTarget)
    {
        targetFlag = TARGET_FLAG_GAMEOBJECT;

        packet << targetFlag;
        packet << goGuid.WriteAsPacked();
        targetText = chat->FormatGameobject(goTarget);
        targetSelected = true;
    }

    if (itemTarget)
    {
        if (item->GetTemplate()->Class == ITEM_CLASS_GEM)
        {
            bool fit = SocketItem(itemTarget, item) || SocketItem(itemTarget, item, true);
            if (!fit)
                botAI->TellMaster(
                    PlayerbotTextMgr::instance().GetBotTextOrDefault("socket_does_not_fit", "Socket does not fit", {}));

            return fit;
        }
        else
        {
            targetFlag = TARGET_FLAG_ITEM;
            packet << targetFlag;
            packet << itemTarget->GetGUID().WriteAsPacked();
            targetText = chat->FormatItem(itemTarget->GetTemplate());
            targetSelected = true;
        }
    }

    Player* master = GetMaster();
    if (!targetSelected && item->GetTemplate()->Class != ITEM_CLASS_CONSUMABLE && master &&
        IsRealPlayer(botAI->GetMaster()) && !selfOnly)
    {
        if (ObjectGuid masterSelection = master->GetTarget())
        {
            Unit* unit = botAI->GetUnit(masterSelection);
            if (unit)
            {
                targetFlag = TARGET_FLAG_UNIT;
                packet << targetFlag << masterSelection.WriteAsPacked();
                targetText = unit->GetName();
                targetSelected = true;
            }
        }
    }

    if (!targetSelected && item->GetTemplate()->Class != ITEM_CLASS_CONSUMABLE && unitTarget)
    {
        targetFlag = TARGET_FLAG_UNIT;
        packet << targetFlag << unitTarget->GetGUID().WriteAsPacked();
        targetText = unitTarget->GetName();
        targetSelected = true;
    }

    if (uint32 questId = item->GetTemplate()->StartQuest)
    {
        if (Quest const* qInfo = sObjectMgr->GetQuestTemplate(questId))
        {
            // The master-driven "use <item>" path accepts what the player could; the automatic
            // path filters with QuestAction::CanAcceptQuest before calling UseItem.
            AcceptQuestAction acceptQuestAction(botAI);
            return acceptQuestAction.AcceptQuest(qInfo, item_guid);
        }
    }

    bot->ClearUnitState(UNIT_STATE_CHASE);
    bot->ClearUnitState(UNIT_STATE_FOLLOW);

    if (bot->isMoving() && !CanUseOnTheMove(itemProto))
    {
        bot->StopMoving();
        botAI->SetNextCheckDelay(sPlayerbotAIConfig.GlobalCoolDown);
        return false;
    }

    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; i++)
    {
        uint32 spellId = item->GetTemplate()->Spells[i].SpellId;
        if (!spellId)
            continue;

        if (!botAI->CanCastSpell(spellId, bot, false))
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (spellInfo->Targets & TARGET_FLAG_ITEM)
        {
            Item* itemForSpell = AI_VALUE2(Item*, "item for spell", spellId);
            if (!itemForSpell)
                continue;

            if (itemForSpell->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT))
                continue;

            if (bot->GetTrader())
            {
                if (selfOnly)
                    return false;

                targetFlag = TARGET_FLAG_TRADE_ITEM;
                packet << targetFlag << (uint8)1 << ObjectGuid((uint64)TRADE_SLOT_NONTRADED).WriteAsPacked();
                targetSelected = true;
                targetText = "traded item";
            }
            else
            {
                targetFlag = TARGET_FLAG_ITEM;
                packet << targetFlag;
                packet << itemForSpell->GetGUID().WriteAsPacked();
                targetSelected = true;
                targetText = chat->FormatItem(itemForSpell->GetTemplate());
            }
            uint32 castTime = spellInfo->CalcCastTime();
            botAI->SetNextCheckDelay(castTime + sPlayerbotAIConfig.ReactDelay);
        }

        break;
    }

    if (!targetSelected)
    {
        targetFlag = TARGET_FLAG_NONE;
        packet << targetFlag;

        // Use the actual target if provided
        if (unitTarget)
        {
            packet << unitTarget->GetGUID();
            targetSelected = true;

            if (unitTarget == bot || !unitTarget->IsInWorld() || unitTarget->IsDuringRemoveFromWorld())
                targetText = "self";
            else if (unitTarget->IsHostileTo(bot))
                targetText = "self";
            else
                targetText = unitTarget->GetName();
        }
        else
        {
            packet << bot->GetPackGUID();
            targetSelected = true;
            targetText = "self";
        }
    }

    ItemTemplate const* proto = item->GetTemplate();
    bool isDrink = proto->Spells[0].SpellCategory == 59;
    bool isFood = proto->Spells[0].SpellCategory == 11;
    if (proto->Class == ITEM_CLASS_CONSUMABLE &&
        (proto->SubClass == ITEM_SUBCLASS_FOOD || proto->SubClass == ITEM_SUBCLASS_CONSUMABLE) && (isFood || isDrink))
    {
        if (bot->IsInCombat())
            return false;

        // bot->SetStandState(UNIT_STAND_STATE_SIT);
        bot->CastStop();
        float hp = bot->GetHealthPct();
        float mp = bot->GetPower(POWER_MANA) * 100.0f / bot->GetMaxPower(POWER_MANA);
        float p = 0.f;
        if (isDrink && isFood)
        {
            p = std::min(hp, mp);
            TellConsumableUse(item, "Feasting", p);
        }
        else if (isDrink)
        {
            p = mp;
            TellConsumableUse(item, "Drinking", p);
        }
        else if (isFood)
        {
            p = std::min(hp, mp);
            TellConsumableUse(item, "Eating", p);
        }

        if (!bot->IsInCombat() && !bot->InBattleground())
            SetDuration((uint32)std::max(10.0f * IN_MILLISECONDS, 27.0f * IN_MILLISECONDS * (100 - p) / 100.0f));

        if (!bot->IsInCombat() && bot->InBattleground())
            SetDuration((uint32)std::max(10.0f * IN_MILLISECONDS, 20.0f * IN_MILLISECONDS * (100 - p) / 100.0f));

        // botAI->SetNextCheckDelay(27000.0f * (100 - p) / 100.0f);
        //  botAI->SetNextCheckDelay(20000);
        bot->GetSession()->HandleUseItemOpcode(packet);

        return true;
    }

    if (!spellId)
        return false;

    // botAI->SetNextCheckDelay(sPlayerbotAIConfig.GlobalCoolDown);
    std::string useText =
        targetSelected
            ? PlayerbotTextMgr::instance().GetBotTextOrDefault("use_item_on_target", "Using %item on %target",
                                                               {{"%item", itemText}, {"%target", targetText}})
            : PlayerbotTextMgr::instance().GetBotTextOrDefault("use_item", "Using %item", {{"%item", itemText}});
    botAI->TellMasterNoFacing(useText);
    bot->GetSession()->HandleUseItemOpcode(packet);
    return true;
}

void UseItemAction::TellConsumableUse(Item* item, std::string const action, float percent)
{
    if (!sPlayerbotAIConfig.AnnounceConsumableUse)
        return;

    std::ostringstream out;
    out << action << " " << chat->FormatItem(item->GetTemplate());

    if (item->GetTemplate()->Stackable > 1)
        out << "/x" << item->GetCount();

    out << " (" << round(percent) << "%)";
    botAI->TellMasterNoFacing(out.str());
}

bool UseItemAction::SocketItem(Item* item, Item* gem, bool replace)
{
    WorldPacket packet(CMSG_SOCKET_GEMS);
    packet << item->GetGUID();

    // A buckle's gem goes into the first colourless template socket - see WorldSession::HandleSocketOpcode.
    uint8 firstPrismatic = 0;
    while (firstPrismatic < MAX_GEM_SOCKETS && item->GetTemplate()->Socket[firstPrismatic].Color)
        ++firstPrismatic;

    bool const hasPrismaticSocket = item->GetEnchantmentId(PRISMATIC_ENCHANTMENT_SLOT) != 0;

    bool fits = false;
    for (uint32 enchant_slot = SOCK_ENCHANTMENT_SLOT; enchant_slot < SOCK_ENCHANTMENT_SLOT + MAX_GEM_SOCKETS;
         ++enchant_slot)
    {
        uint32 socketIndex = enchant_slot - SOCK_ENCHANTMENT_SLOT;
        uint8 socketColor = item->GetTemplate()->Socket[socketIndex].Color;
        GemPropertiesEntry const* gemProperty = sGemPropertiesStore.LookupEntry(gem->GetTemplate()->GemProperties);

        // A socket added by a buckle carries no colour of its own and takes any gem except a meta one.
        bool const isPrismatic = !socketColor && hasPrismaticSocket && socketIndex == firstPrismatic;
        bool const gemFitsSocket = gemProperty && (isPrismatic ? gemProperty->color != SOCKET_COLOR_META
                                                               : (gemProperty->color & socketColor) != 0);
        if (gemFitsSocket)
        {
            if (fits)
            {
                packet << ObjectGuid::Empty;
                continue;
            }

            uint32 enchant_id = item->GetEnchantmentId(EnchantmentSlot(enchant_slot));
            if (!enchant_id)
            {
                packet << gem->GetGUID();
                fits = true;
                continue;
            }

            SpellItemEnchantmentEntry const* enchantEntry = sSpellItemEnchantmentStore.LookupEntry(enchant_id);
            if (!enchantEntry || !enchantEntry->GemID)
            {
                packet << gem->GetGUID();
                fits = true;
                continue;
            }

            if (replace && enchantEntry->GemID != gem->GetTemplate()->ItemId)
            {
                packet << gem->GetGUID();
                fits = true;
                continue;
            }
        }

        packet << ObjectGuid::Empty;
    }

    if (fits)
    {
        botAI->TellMaster(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "socketing_item_with_gem", "Socketing %item with %gem",
            {{"%item", chat->FormatItem(item->GetTemplate())}, {"%gem", chat->FormatItem(gem->GetTemplate())}}));

        WorldPackets::Item::SocketGems nicePacket(std::move(packet));
        nicePacket.Read();
        bot->GetSession()->HandleSocketOpcode(nicePacket);
    }

    return fits;
}

bool UseItemAction::isPossible() { return getName() == "use" || AI_VALUE2(uint32, "item count", itemName) > 0; }

bool UseSpellItemAction::isUseful() { return AI_VALUE2(bool, "spell cast useful", getName()); }

bool UseHealingPotion::isUseful() { return AI_VALUE2(bool, "combat", "self target") && !bot->GetLastPotionId(); }

bool UseManaPotion::isUseful() { return AI_VALUE2(bool, "combat", "self target") && !bot->GetLastPotionId(); }

bool UseOffensivePotion::Execute(Event /*event*/)
{
    Item* potion = FindOffensivePotion(bot, HasBloodlust(bot));
    return potion && !IsWaitingForBloodlust(potion) && UseItemAuto(potion);
}

bool UseOffensivePotion::isUseful()
{
    return OffensivePotionsStrategy::IsEnabledFor(bot) && !bot->GetLastPotionId() && IsFightingBoss(bot);
}

bool UseOffensivePotion::isPossible()
{
    Item* potion = FindOffensivePotion(bot, HasBloodlust(bot));
    return potion &&
           !bot->GetSpellHistory()->HasCooldown(potion->GetTemplate()->Spells[0].SpellId, potion->GetEntry());
}

// A potion is instant, but the shaman first completes its current cast. Thus Bloodlust often comes a moment later.
bool UseOffensivePotion::IsWaitingForBloodlust(Item* potion)
{
    static constexpr uint32 WAIT_MS = 3 * IN_MILLISECONDS;
    static constexpr uint32 WAIT_RESET_MS = 10 * IN_MILLISECONDS;

    if (potion == FindOffensivePotion(bot, true) || !CanGetBloodlust(bot))
        return false;

    uint32 const now = getMSTime();
    if (!_bloodlustWaitStart || getMSTimeDiff(_bloodlustWaitStart, now) > WAIT_RESET_MS)
        _bloodlustWaitStart = now;

    return getMSTimeDiff(_bloodlustWaitStart, now) < WAIT_MS;
}

bool UseHearthStone::Execute(Event event)
{
    if (bot->isMoving())
    {
        MotionMaster& mm = *bot->GetMotionMaster();
        bot->StopMoving();
        mm.Clear();
    }

    bool used = UseItemAction::Execute(event);
    if (used)
    {
        RESET_AI_VALUE(bool, "combat::self target");
        RESET_AI_VALUE(WorldPosition, "current position");
        botAI->SetNextCheckDelay(10 * IN_MILLISECONDS);
    }

    return used;
}

bool UseHearthStone::isUseful() { return !bot->InBattleground(); }

bool UseRandomRecipe::Execute(Event /*event*/)
{
    std::vector<Item*> recipes = AI_VALUE2(std::vector<Item*>, "inventory items", "recipe");

    std::string recipeName = "";

    for (auto& recipe : recipes)
    {
        recipeName = recipe->GetTemplate()->Name1;
    }

    if (recipeName.empty())
        return false;

    bool used = UseItemAction::Execute(Event(name, recipeName));

    if (used)
        botAI->SetNextCheckDelay(3.0 * IN_MILLISECONDS);

    return used;
}

bool UseRandomRecipe::isUseful()
{
    return !bot->IsInCombat() && !IsRealPlayer(botAI->GetMaster()) && !bot->InBattleground();
}

bool UseRandomRecipe::isPossible() { return AI_VALUE2(uint32, "item count", "recipe") > 0; }

bool UseStartQuestItem::Execute(Event /*event*/)
{
    for (Item* questItem : AI_VALUE2(std::vector<Item*>, "inventory items", "start quest"))
    {
        Quest const* qInfo = sObjectMgr->GetQuestTemplate(questItem->GetTemplate()->StartQuest);
        if (!QuestAction::CanAcceptQuest(bot, qInfo))
            continue;

        // UseItem can fail before the start-quest accept (e.g. a transient cast state), so keep
        // looking at the other eligible items instead of stopping at the first one.
        if (UseItem(questItem, ObjectGuid::Empty, nullptr, nullptr))
        {
            botAI->SetNextCheckDelay(sPlayerbotAIConfig.GlobalCoolDown);
            return true;
        }
    }

    return false;
}

bool UseStartQuestItem::isUseful()
{
    return !bot->IsInCombat() && !IsRealPlayer(botAI->GetMaster()) && !bot->InBattleground() &&
           !bot->HasUnitState(UNIT_STATE_IN_FLIGHT);
}

bool UseStartQuestItem::isPossible()
{
    for (Item* questItem : AI_VALUE2(std::vector<Item*>, "inventory items", "start quest"))
        if (QuestAction::CanAcceptQuest(bot, sObjectMgr->GetQuestTemplate(questItem->GetTemplate()->StartQuest)))
            return true;

    return false;
}
