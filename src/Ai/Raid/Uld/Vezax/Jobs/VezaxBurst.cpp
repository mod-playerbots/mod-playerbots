/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxBurst.h"
#include "EncounterHelpers.h"
#include "GenericBuffUtils.h"
#include "Item.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "VezaxAnimus.h"
#include "VezaxState.h"
#include <algorithm>
#include <limits>
#include <vector>

namespace UldVezax
{
namespace
{
constexpr uint32 WHOLE_FIGHT = std::numeric_limits<uint32>::max();

uint32 CooldownIfCastNow(Player* bot, SpellInfo const* info, ItemTemplate const* proto)
{
    int32 recovery = -1;
    int32 category = -1;
    for (uint8 i = 0; proto && i < MAX_ITEM_PROTO_SPELLS; ++i)
    {
        if (static_cast<uint32>(proto->Spells[i].SpellId) != info->Id)
            continue;

        recovery = proto->Spells[i].SpellCooldown;
        category = proto->Spells[i].SpellCategoryCooldown;
        break;
    }

    if (recovery < 0 && category < 0)
    {
        recovery = static_cast<int32>(info->RecoveryTime);
        category = static_cast<int32>(info->CategoryRecoveryTime);
    }

    if (recovery > 0)
        bot->ApplySpellMod(info->Id, SPELLMOD_COOLDOWN, recovery);

    if (category > 0 && !info->HasAttribute(SPELL_ATTR6_NO_CATEGORY_COOLDOWN_MODS))
        bot->ApplySpellMod(info->Id, SPELLMOD_COOLDOWN, category);

    if (int32 const flat = bot->GetTotalAuraModifier(SPELL_AURA_MOD_COOLDOWN); flat && bot->HasSpell(info->Id))
        recovery += flat * IN_MILLISECONDS;

    return static_cast<uint32>(std::max({recovery, category, 0}));
}

std::optional<uint32> ReadyCooldown(Player* bot, std::string const& action)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    std::optional<uint32> longest;
    auto const isReady = [&](uint32 cooldownMs) { longest = std::max(longest.value_or(0), cooldownMs); };

    auto const take = [&](uint32 spellId, ItemTemplate const* proto)
    {
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (info && !ai::spell::HasSpellOrCategoryCooldown(bot, spellId))
            isReady(proto && (proto->IsPotion() || info->IsCooldownStartedOnEvent())
                        ? WHOLE_FIGHT
                        : CooldownIfCastNow(bot, info, proto));
    };

    auto const takeOnUse = [&](ItemTemplate const* proto)
    {
        for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
            if (proto->Spells[i].SpellId > 0 && proto->Spells[i].SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
                take(static_cast<uint32>(proto->Spells[i].SpellId), proto);
    };

    if (action == "use trinket")
    {
        for (uint8 const slot : {EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2})
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
                item && bot->CanUseItem(item) == EQUIP_ERR_OK)
                takeOnUse(item->GetTemplate());
    }
    else if (action == "offensive potion")
    {
        if (bot->GetLastPotionId())
            return longest;

        std::vector<Item*> const items = context->GetValue<std::vector<Item*>>("inventory items", action)->Get();
        if (!items.empty())
            takeOnUse(items.front()->GetTemplate());
    }
    else
        take(context->GetValue<uint32>("spell id", action)->Get(), nullptr);

    return longest;
}

int64 AnimusDueInMs(VezaxState const& state)
{
    uint32 const sinceMs = getMSTimeDiff(state.vaporSummons ? state.vaporSummonMs : state.engageMs, getMSTime());
    int64 const vaporsLeft = ULDUAR_VEZAX_ANIMUS_VAPORS - std::min(state.vaporSummons, ULDUAR_VEZAX_ANIMUS_VAPORS);
    return vaporsLeft * ULDUAR_VEZAX_VAPOR_INTERVAL_MS + ULDUAR_VEZAX_ANIMUS_AFTER_VAPOR_MS - sinceMs;
}

bool SavesForAnimus(Player* bot, uint32 cooldownMs)
{
    VezaxState const& state = StateOf(bot);
    if (state.animusSummoned)
        return !AnimusTarget(bot);

    return static_cast<int64>(cooldownMs) > AnimusDueInMs(state) + ULDUAR_VEZAX_BURST_ANIMUS_GRACE_MS;
}

bool PlansBurst(Player* bot)
{
    VezaxState const& state = StateOf(bot);
    return ViewOf(bot).engaged && HardMode(bot) && PlayerbotAI::IsDps(bot) && !state.vaporKilled &&
           (state.animusSummoned ? AnimusPhase(bot) : state.vaporSummons || state.engageMs);
}
}

float VezaxBurstForAnimusMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    std::string const& name = _burstNames.Get(
        action,
        [this, action]
        {
            std::string const actionName = action->getName();
            bool const planned = EncounterHelpers::IsDpsCooldownAction(bot, action) && actionName != "bloodlust" &&
                                 actionName != "heroism";
            return planned ? actionName : std::string();
        });
    std::optional<uint32> const cooldownMs =
        !name.empty() && PlansBurst(bot) ? ReadyCooldown(bot, name) : std::nullopt;
    return cooldownMs && SavesForAnimus(bot, *cooldownMs) ? 0.0f : 1.0f;
}
}
