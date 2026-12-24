/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ItemCountValue.h"
#include "Playerbots.h"

std::vector<Item*> InventoryItemValueBase::Find(std::string const qualifier)
{
    std::vector<Item*> result;

    std::vector<Item*> items = InventoryAction::parseItems(qualifier);
    for (Item* item : items)
        result.push_back(item);

    return result;
}

uint32 ItemCountValue::Calculate()
{
    uint32 count = 0;
    std::vector<Item*> items = Find(qualifier);
    for (Item* item : items)
        count += item->GetCount();

    return count;
}

std::vector<Item*> InventoryItemValue::Calculate() { return Find(qualifier); }

uint32 AmmoToLoadValue::Calculate()
{
    Item const* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (!weapon)
        return 0;

    uint32 const weaponType = weapon->GetTemplate()->SubClass;
    if (weaponType != ITEM_SUBCLASS_WEAPON_BOW && weaponType != ITEM_SUBCLASS_WEAPON_GUN &&
        weaponType != ITEM_SUBCLASS_WEAPON_CROSSBOW)
        return 0;

    // Thori'dal, the Stars' Fury has this aura. The core does not let a player with the aura load ammo.
    constexpr uint32 SPELL_REQUIRES_NO_AMMO = 46699;
    if (bot->HasAura(SPELL_REQUIRES_NO_AMMO))
        return 0;

    auto const getDamage = [](ItemTemplate const* proto)
    { return proto->Damage[0].DamageMin + proto->Damage[0].DamageMax; };

    uint32 const loadedId = bot->GetUInt32Value(PLAYER_AMMO_ID);
    ItemTemplate const* loaded = loadedId ? sObjectMgr->GetItemTemplate(loadedId) : nullptr;
    bool const canShootLoaded = loaded && bot->CheckAmmoCompatibility(loaded) && bot->HasItemCount(loadedId);

    uint32 bestId = 0;
    float bestDamage = canShootLoaded ? getDamage(loaded) : -1.0f;
    for (Item* item : AI_VALUE2(std::vector<Item*>, "inventory items", "ammo"))
    {
        ItemTemplate const* proto = item->GetTemplate();
        if (proto->InventoryType != INVTYPE_AMMO || !bot->CheckAmmoCompatibility(proto))
            continue;

        // Better ammo replaces ammo that still works only if it expires, such as Nether Spikes. Other ammo is
        // saved until the bot needs it.
        if (canShootLoaded && !proto->Duration)
            continue;

        float const damage = getDamage(proto);
        if (damage > bestDamage)
        {
            bestId = proto->ItemId;
            bestDamage = damage;
        }
    }

    return bestId;
}
