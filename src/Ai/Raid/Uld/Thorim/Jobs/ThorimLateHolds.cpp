/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimLateHolds.h"
#include "ObjectAccessor.h"
#include "PlayerbotAI.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimHands.h"
#include "ThorimHealing.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <iterator>

namespace UldThorim
{
namespace
{
constexpr uint32 SPELL_LAST_STAND_AURA = 12976;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_IMMUNE_SHIELD_MARKER = 61988;

struct HoldCooldown
{
    uint8 playerClass;
    char const* name;
    uint32 spellId;
    uint32 auraId;
    bool fallback = false;
};

constexpr HoldCooldown HOLD_COOLDOWNS[] = {
    {CLASS_DRUID, "survival instincts", 61336, 61336},
    {CLASS_WARRIOR, "shield wall", 871, 871},
    {CLASS_WARRIOR, "last stand", 12975, SPELL_LAST_STAND_AURA},
    {CLASS_PALADIN, "divine protection", SPELL_DIVINE_PROTECTION, SPELL_DIVINE_PROTECTION},
    {CLASS_DEATH_KNIGHT, "icebound fortitude", 48792, 48792},
    {CLASS_DEATH_KNIGHT, "vampiric blood", 55233, 55233},
    {CLASS_DRUID, "barkskin", 22812, 22812, true},
    {CLASS_DRUID, "frenzied regeneration", 22842, 22842, true},
};

constexpr char const* HOLD_BLOCKED_NODES[] = {"frenzied regeneration", "divine shield"};

struct HoldExternal
{
    uint8 playerClass;
    char const* name;
    bool lowOnly;
    bool hand;
};

constexpr HoldExternal HOLD_EXTERNALS[] = {
    {CLASS_PRIEST, "pain suppression", false, false},
    {CLASS_PRIEST, "guardian spirit", false, false},
    {CLASS_PALADIN, "hand of sacrifice", false, true},
    {CLASS_PALADIN, "lay on hands", true, false},
};

bool CanPay(Player* caster, SpellInfo const* info)
{
    return info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE ||
           info->CalcPowerCost(caster, info->GetSchoolMask()) <=
               static_cast<int32>(caster->GetPower(Powers(info->PowerType)));
}

std::vector<HoldCooldown const*> CastableCooldowns(Player* bot, bool fallback)
{
    std::vector<HoldCooldown const*> ready;
    for (HoldCooldown const& row : HOLD_COOLDOWNS)
    {
        SpellInfo const* info = row.fallback == fallback && row.playerClass == bot->getClass()
                                    ? sSpellMgr->GetSpellInfo(row.spellId)
                                    : nullptr;
        if (info && bot->HasSpell(row.spellId) && info->CheckShapeshift(bot->GetShapeshiftForm()) == SPELL_CAST_OK &&
            CanPay(bot, info) && AiOf(bot)->CanCastSpell(row.spellId, bot))
            ready.push_back(&row);
    }

    return ready;
}

uint32 CooldownLeft(Player* tank, bool fallback)
{
    for (HoldCooldown const& row : HOLD_COOLDOWNS)
        if (row.fallback == fallback && row.playerClass == tank->getClass() && tank->HasSpell(row.spellId) &&
            !tank->GetSpellHistory()->HasCooldown(row.spellId) &&
            (row.spellId != SPELL_DIVINE_PROTECTION || !tank->HasAura(SPELL_IMMUNE_SHIELD_MARKER)))
            return row.spellId;

    return 0;
}

template <class Runs>
bool AnyCooldownAura(Player* holder, Runs const& runs)
{
    return std::ranges::any_of(HOLD_COOLDOWNS,
                               [&](HoldCooldown const& row)
                               {
                                   Aura const* aura = row.fallback ? nullptr : holder->GetAura(row.auraId);
                                   return aura && runs(aura);
                               });
}

bool OpensHold(ThorimEncounterState const& state, Player* tank)
{
    return state.holdStacks >= ThorimLateHoldOpenStacks(tank);
}

std::vector<HoldCooldown const*> ReadyCooldowns(Player* bot)
{
    ThorimEncounterState const* state = bot->IsAlive() && PartOf(bot).tank ? ThorimStateOf(bot) : nullptr;
    if (!state || !ThorimPhase2Active(bot))
        return {};

    ThorimMine const* mine = MineOf(bot);
    if (state->holdTank != bot->GetGUID() || !OpensHold(*state, bot) ||
        GetMSTimeDiffToNow(state->holdSinceMs) > ULDUAR_THORIM_LATE_HOLD_OPEN_MS ||
        (mine && mine->lateHoldOpened == state->holdSerial) || GetThorim(bot)->GetVictim() != bot)
        return {};

    std::vector<HoldCooldown const*> const ready = CastableCooldowns(bot, false);
    return ready.empty() ? CastableCooldowns(bot, true) : ready;
}

bool ExternalReady(Player* member, HoldExternal const& external, Player* holder)
{
    if (!AiOf(member) || member == holder || member->getClass() != external.playerClass ||
        !PlayerbotAI::IsHeal(member))
        return false;

    uint32 const spellId = SpellIdOf(member, external.name);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && member->HasSpell(spellId) && !member->GetSpellHistory()->HasCooldown(spellId) &&
           CanPay(member, info) && member->IsWithinCombatRange(holder, info->GetMaxRange(true, member)) &&
           member->IsWithinLOSInMap(holder);
}

void ElectExternal(ThorimEncounterState& state, Player* bot)
{
    bool const late = state.holdStacks >= ULDUAR_THORIM_LATE_HOLD_STACKS;
    Player* holder = late && state.holdExternalDone != state.holdSerial
                         ? ObjectAccessor::GetPlayer(*bot, state.holdTank)
                         : nullptr;
    for (size_t index = 0; holder && holder->IsAlive() && index < std::size(HOLD_EXTERNALS); ++index)
    {
        if (HOLD_EXTERNALS[index].hand && ThorimHandOnHolder(state, holder))
            continue;

        ObjectGuid const kept = index == state.holdExternal ? state.holdExternalCaster : ObjectGuid::Empty;
        ObjectGuid best;
        for (Player* member : LivingMembers(bot))
        {
            ObjectGuid const guid = member->GetGUID();
            if (ExternalReady(member, HOLD_EXTERNALS[index], holder) &&
                (best.IsEmpty() || guid == kept || (best != kept && guid < best)))
                best = guid;
        }

        if (!best.IsEmpty())
        {
            state.holdExternal = static_cast<uint8>(index);
            state.holdExternalCaster = best;
            return;
        }
    }

    state.holdExternalCaster = ObjectGuid::Empty;
}

bool ExternalDue(ThorimEncounterState const& state, Player* holder, HoldExternal const& external)
{
    float const lowPct =
        external.lowOnly ? ULDUAR_THORIM_LATE_HOLD_LAY_ON_HANDS_PCT : ULDUAR_THORIM_LATE_HOLD_EXTERNAL_LOW_PCT;
    return holder->GetHealthPct() < lowPct ||
           (!external.lowOnly &&
            GetMSTimeDiffToNow(state.holdSinceMs) >= ULDUAR_THORIM_LATE_HOLD_EXTERNAL_GRACE_MS &&
            ThorimHoldBare(state, holder) && !ThorimHandOnHolder(state, holder));
}

int32 ManaCost(Player* caster, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && info->PowerType == POWER_MANA ? info->CalcPowerCost(caster, info->GetSchoolMask()) : 0;
}

int32 HeldManaCost(Player* bot)
{
    int32 cost = 0;
    for (HoldExternal const& external : HOLD_EXTERNALS)
    {
        uint32 const spellId =
            !external.lowOnly && external.playerClass == bot->getClass() ? SpellIdOf(bot, external.name) : 0;
        if (spellId && bot->HasSpell(spellId) && !bot->GetSpellHistory()->HasCooldown(spellId))
            cost = std::max(cost, ManaCost(bot, spellId));
    }

    return cost;
}
}

void ThorimTickLateHolds(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
    {
        state.holdTank = ObjectGuid::Empty;
        state.holdStacks = 0;
        state.holdCovered = false;
        state.holdPair = false;
        state.holdScanMs = 0;
        state.holdExternalCaster = ObjectGuid::Empty;
        return;
    }

    if (!ScanDue(state.holdScanMs, ULDUAR_THORIM_LATE_HOLD_SCAN_INTERVAL_MS) || !bot->GetGroup())
        return;

    uint32 tanks = 0;
    for (Player* member : LivingMembers(bot))
        tanks += PlayerbotAI::IsTank(member);

    state.holdPair = tanks >= 2;

    Unit* boss = GetThorim(bot);
    Player* taker = boss->IsAlive() ? HeldBy(boss) : nullptr;
    bool const tankHolds = taker && PlayerbotAI::IsTank(taker);
    bool const taken = tankHolds && taker->GetGUID() != state.holdTank;
    bool const extended = tankHolds && !taken && !taker->HasAura(SPELL_UNBALANCING_STRIKE) &&
                          ThorimStrikeMissedSince(state, state.holdSinceMs + ULDUAR_THORIM_LATE_HOLD_OPEN_MS);
    if (taken || extended)
    {
        state.holdTank = taker->GetGUID();
        ++state.holdSerial;
        state.holdSinceMs = state.holdScanMs;
        state.holdStacks = boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF);
        state.holdCovered = false;
    }

    int32 const heldMs = static_cast<int32>(GetMSTimeDiffToNow(state.holdSinceMs));
    if (tankHolds && !state.holdCovered)
        state.holdCovered = AnyCooldownAura(
            taker, [heldMs](Aura const* aura) { return aura->GetMaxDuration() - aura->GetDuration() <= heldMs; });

    ElectExternal(state, bot);
}

bool ThorimLateHoldsAhead(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->holdPair && ThorimPhase2Active(bot);
}

bool ThorimLateHoldsNear(Player* bot)
{
    return ThorimLateHoldsAhead(bot) && GetThorim(bot)->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF) >=
                                            ULDUAR_THORIM_LATE_HOLD_FALLBACK_STACKS;
}

bool ThorimLateHoldWrathHeld(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && ThorimLateHoldsNear(bot) && ThorimLateHoldOpenerFor(bot);
}

bool ThorimOverdrawsExternal(Player* bot, uint32 spellId)
{
    int32 const cost = PartOf(bot).heals && ThorimLateHoldsAhead(bot) ? ManaCost(bot, spellId) : 0;
    int32 const held = cost > 0 ? HeldManaCost(bot) : 0;
    return held > 0 && static_cast<int32>(bot->GetPower(POWER_MANA)) < cost + held;
}

std::vector<std::string> ThorimLateHoldCooldownNames()
{
    std::vector<std::string> names;
    for (HoldCooldown const& row : HOLD_COOLDOWNS)
        if (!row.fallback)
            names.push_back(row.name);

    names.insert(names.end(), std::begin(HOLD_BLOCKED_NODES), std::end(HOLD_BLOCKED_NODES));
    return names;
}

std::vector<std::string> ThorimLateHoldExternalNames()
{
    return {"pain suppression", "pain suppression on party", "guardian spirit on party", "lay on hands",
            "lay on hands on party"};
}

uint32 ThorimLateHoldOpenerFor(Player* tank) { return CooldownLeft(tank, false); }

uint32 ThorimLateHoldCallFor(Player* tank)
{
    uint32 const opener = ThorimLateHoldOpenerFor(tank);
    return opener ? opener : CooldownLeft(tank, true);
}

uint32 ThorimLateHoldOpenStacks(Player const* tank)
{
    return tank->getClass() == CLASS_PALADIN ? ULDUAR_THORIM_LATE_HOLD_PALADIN_STACKS
                                             : ULDUAR_THORIM_LATE_HOLD_STACKS;
}

bool ThorimHoldBare(ThorimEncounterState const& state, Player* holder)
{
    return !state.holdCovered && !AnyCooldownAura(holder, [](Aura const*) { return true; }) &&
           (!ThorimLateHoldOpenerFor(holder) ||
            (OpensHold(state, holder) &&
             GetMSTimeDiffToNow(state.holdSinceMs) > ULDUAR_THORIM_LATE_HOLD_OPEN_MS));
}

bool ThorimLateHoldCooldownDue(Player* bot) { return !ReadyCooldowns(bot).empty(); }

bool CastThorimLateHoldCooldown(Player* bot)
{
    for (HoldCooldown const* row : ReadyCooldowns(bot))
    {
        if (!AiOf(bot)->CastSpell(row->spellId, bot))
            continue;

        if (!row->fallback || !CooldownLeft(bot, true))
            Mine(bot).lateHoldOpened = WriteThorimState(bot).holdSerial;

        return true;
    }

    return false;
}

Player* ThorimLateHoldExternalTarget(Player* bot)
{
    ThorimEncounterState const* state = bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    if (!state || state->holdExternalCaster != bot->GetGUID() || state->holdExternalDone == state->holdSerial ||
        !ThorimPhase2Active(bot))
        return nullptr;

    Player* holder = ObjectAccessor::GetPlayer(*bot, state->holdTank);
    HoldExternal const& external = HOLD_EXTERNALS[state->holdExternal];
    uint32 const spellId = SpellIdOf(bot, external.name);
    return holder && holder->IsAlive() && spellId && ExternalDue(*state, holder, external) &&
                   !(external.hand && ThorimHandOnHolder(*state, holder)) && AiOf(bot)->CanCastSpell(spellId, holder)
               ? holder
               : nullptr;
}

bool CastThorimLateHoldExternal(Player* bot)
{
    Player* holder = ThorimLateHoldExternalTarget(bot);
    ThorimEncounterState& state = WriteThorimState(bot);
    if (!holder || !AiOf(bot)->CastSpell(HOLD_EXTERNALS[state.holdExternal].name, holder))
        return false;

    state.holdExternalDone = state.holdSerial;
    return true;
}
}
