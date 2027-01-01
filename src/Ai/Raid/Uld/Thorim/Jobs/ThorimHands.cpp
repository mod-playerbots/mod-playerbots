/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimHands.h"
#include "ObjectAccessor.h"
#include "PlayerbotAI.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimState.h"
#include "Timer.h"
#include <tuple>

namespace UldThorim
{
namespace
{
constexpr uint32 SPELL_HAND_OF_SACRIFICE = 6940;
constexpr uint32 SPELL_DIVINE_SHIELD = 642;
constexpr uint32 SPELL_DIVINE_SACRIFICE = 64205;
constexpr uint32 SPELL_FORBEARANCE = 25771;
constexpr uint32 SPELL_AVENGING_WRATH_MARKER = 61987;
constexpr uint32 SPELL_THORIM_BERSERK = 26662;

enum class HandRank : uint8
{
    Shielded,
    Damage,
    Tank,
    None
};

int32 CostOf(Player* paladin, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info ? info->CalcPowerCost(paladin, info->GetSchoolMask()) : 0;
}

bool OffCooldown(Player* paladin, uint32 spellId)
{
    return paladin->HasSpell(spellId) && !paladin->GetSpellHistory()->HasCooldown(spellId);
}

bool ShieldLeft(Player* paladin)
{
    return OffCooldown(paladin, SPELL_DIVINE_SHIELD) && !paladin->HasAura(SPELL_FORBEARANCE);
}

bool ShieldRunning(Player* paladin)
{
    Aura const* shield = paladin->GetAura(SPELL_DIVINE_SHIELD);
    return shield && shield->GetDuration() >= ULDUAR_THORIM_HAND_SHIELD_MIN_MS;
}

bool StrikeWithin(ThorimEncounterState const& state, int32 leadMs)
{
    std::optional<int32> const aheadMs = ThorimNextStrikeAheadMs(state);
    return aheadMs && *aheadMs < leadMs;
}

bool FreshlyStruck(Player* holder)
{
    Aura const* strike = holder->GetAura(SPELL_UNBALANCING_STRIKE);
    return strike && strike->GetMaxDuration() - strike->GetDuration() < ULDUAR_THORIM_HAND_STRUCK_MS;
}

bool HandDue(ThorimEncounterState const& state, Unit* boss, Player* holder)
{
    return holder && holder->IsAlive() && holder->getClass() != CLASS_PALADIN && boss->IsAlive() &&
           boss->GetVictim() == holder && !boss->HasAura(SPELL_THORIM_BERSERK) &&
           state.holdStacks >= ULDUAR_THORIM_LATE_HOLD_STACKS && state.handAgainDone != state.holdSerial &&
           ThorimHoldBare(state, holder) && !holder->HasAura(SPELL_HAND_OF_SACRIFICE) &&
           !holder->HasAura(SPELL_DIVINE_SACRIFICE) && !FreshlyStruck(holder);
}

HandRank RankFor(ThorimEncounterState const& state, Player* member, Player* holder)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_HAND_OF_SACRIFICE);
    if (member == holder || member->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !OffCooldown(member, SPELL_HAND_OF_SACRIFICE) || !info ||
        !member->IsWithinCombatRange(holder, info->GetMaxRange(true, member)) || !member->IsWithinLOSInMap(holder))
        return HandRank::None;

    int32 const mana = static_cast<int32>(member->GetPower(POWER_MANA));
    int32 const cost = CostOf(member, SPELL_HAND_OF_SACRIFICE);
    if (mana < cost)
        return HandRank::None;

    if (PlayerbotAI::IsTank(member))
        return state.handDone != state.holdSerial && member->GetHealthPct() >= ULDUAR_THORIM_HAND_TANK_MIN_PCT &&
                       !StrikeWithin(state, ULDUAR_THORIM_HAND_TANK_STRIKE_LEAD_MS)
                   ? HandRank::Tank
                   : HandRank::None;

    if (ShieldRunning(member))
        return HandRank::Shielded;

    return ShieldLeft(member) && !member->HasAura(SPELL_AVENGING_WRATH_MARKER) &&
                   mana >= cost + CostOf(member, SPELL_DIVINE_SHIELD) &&
                   !StrikeWithin(state, ULDUAR_THORIM_HAND_SHIELD_STRIKE_LEAD_MS)
               ? HandRank::Damage
               : HandRank::None;
}

template <class KeyOf>
ObjectGuid ElectPaladin(Player* bot, KeyOf const& keyOf)
{
    ObjectGuid best;
    decltype(keyOf(bot)) bestKey;
    for (Player* member : LivingMembers(bot))
    {
        if (member->getClass() != CLASS_PALADIN || !IsBotPlayer(member) || !AiOf(member) ||
            PlayerbotAI::IsHeal(member))
            continue;

        auto const key = keyOf(member);
        if (key && (!bestKey || *key < *bestKey))
        {
            best = member->GetGUID();
            bestKey = key;
        }
    }

    return best;
}

ObjectGuid ElectCaster(ThorimEncounterState const& state, Player* bot, Player* holder)
{
    using Key = std::optional<std::tuple<HandRank, bool, ObjectGuid>>;
    return ElectPaladin(bot,
                        [&](Player* member) -> Key
                        {
                            HandRank const rank = RankFor(state, member, holder);
                            ObjectGuid const guid = member->GetGUID();
                            bool const other = guid != state.handCaster && guid != state.handReserve &&
                                               guid != state.handReserveNext;
                            return rank != HandRank::None ? Key({rank, other, guid}) : std::nullopt;
                        });
}

ObjectGuid ElectReserve(Player* bot, ObjectGuid kept, ObjectGuid taken)
{
    using Key = std::optional<std::tuple<bool, bool, ObjectGuid>>;
    return ElectPaladin(bot,
                        [&](Player* member) -> Key
                        {
                            ObjectGuid const guid = member->GetGUID();
                            if (guid == taken || PlayerbotAI::IsTank(member) ||
                                !OffCooldown(member, SPELL_HAND_OF_SACRIFICE) || !ShieldLeft(member))
                                return std::nullopt;

                            return Key({member->HasAura(SPELL_AVENGING_WRATH_MARKER), guid != kept, guid});
                        });
}

bool BareTankAhead(Player* bot)
{
    for (Player* member : LivingMembers(bot))
        if (PlayerbotAI::IsTank(member) && member->getClass() != CLASS_PALADIN && !ThorimLateHoldOpenerFor(member))
            return true;

    return false;
}
}

void ThorimTickHands(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
    {
        state.handCaster = ObjectGuid::Empty;
        state.handElectedMs = 0;
        state.handReserve = ObjectGuid::Empty;
        state.handReserveNext = ObjectGuid::Empty;
        state.handScanMs = 0;
        return;
    }

    if (!ScanDue(state.handScanMs, ULDUAR_THORIM_HAND_SCAN_INTERVAL_MS))
        return;

    Unit* boss = GetThorim(bot);
    Player* holder = ObjectAccessor::GetPlayer(*bot, state.holdTank);
    ObjectGuid const caster = HandDue(state, boss, holder) ? ElectCaster(state, bot, holder) : ObjectGuid::Empty;
    if (state.handCaster.IsEmpty() && !caster.IsEmpty())
        state.handElectedMs = state.handScanMs;

    state.handCaster = caster;

    bool const reserve =
        state.holdPair &&
        boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF) >= ULDUAR_THORIM_LATE_HOLD_FALLBACK_STACKS &&
        BareTankAhead(bot);
    state.handReserve = reserve ? ElectReserve(bot, state.handReserve, ObjectGuid::Empty) : ObjectGuid::Empty;
    state.handReserveNext = state.handReserve.IsEmpty()
                                ? ObjectGuid::Empty
                                : ElectReserve(bot, state.handReserveNext, state.handReserve);
}

bool ThorimHandOnHolder(ThorimEncounterState const& state, Player* holder)
{
    return holder->HasAura(SPELL_HAND_OF_SACRIFICE) ||
           (!state.handCaster.IsEmpty() &&
            GetMSTimeDiffToNow(state.handElectedMs) < ULDUAR_THORIM_HAND_ON_WAY_MS);
}

bool ThorimHandReserved(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && (state->handReserve == bot->GetGUID() || state->handReserveNext == bot->GetGUID()) &&
           ThorimPhase2Active(bot);
}

Player* ThorimHandTarget(Player* bot)
{
    ThorimEncounterState const* state = bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    if (!state || state->handCaster != bot->GetGUID() || !ThorimPhase2Active(bot))
        return nullptr;

    Player* holder = ObjectAccessor::GetPlayer(*bot, state->holdTank);
    if (!HandDue(*state, GetThorim(bot), holder))
        return nullptr;

    bool const shield = !PlayerbotAI::IsTank(bot) && !ShieldRunning(bot);
    Player* target = shield ? bot : holder;
    return AiOf(bot)->CanCastSpell(shield ? SPELL_DIVINE_SHIELD : SPELL_HAND_OF_SACRIFICE, target) ? target : nullptr;
}

bool CastThorimHand(Player* bot)
{
    Player* target = ThorimHandTarget(bot);
    bool const shield = target == bot;
    if (!target || !AiOf(bot)->CastSpell(shield ? SPELL_DIVINE_SHIELD : SPELL_HAND_OF_SACRIFICE, target))
        return false;

    ThorimEncounterState& state = WriteThorimState(bot);
    if (!shield)
        (state.handDone == state.holdSerial ? state.handAgainDone : state.handDone) = state.holdSerial;

    return true;
}
}
