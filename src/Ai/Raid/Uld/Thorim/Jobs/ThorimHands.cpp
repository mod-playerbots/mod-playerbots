/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimHands.h"

#include <tuple>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimState.h"
#include "Timer.h"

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

int32 HandCost(Player* paladin, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info ? info->CalcPowerCost(paladin, info->GetSchoolMask()) : 0;
}

bool HandCandidate(Player* member, uint32 instanceId)
{
    return MemberCounts(member, instanceId) && member->getClass() == CLASS_PALADIN && IsBotPlayer(member) &&
           GET_PLAYERBOT_AI(member) && !PlayerbotAI::IsHeal(member);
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
    int32 aheadMs = 0;
    return ThorimNextStrikeAheadMs(state, aheadMs) && aheadMs < leadMs;
}

bool FreshlyStruck(Player* holder)
{
    Aura const* strike = holder->GetAura(SPELL_UNBALANCING_STRIKE);
    return strike && strike->GetMaxDuration() - strike->GetDuration() < ULDUAR_THORIM_HAND_STRUCK_MS;
}

bool HandDue(ThorimEncounterState const& state, Unit* boss, Player* holder)
{
    return holder && holder->IsAlive() && holder->getClass() != CLASS_PALADIN && boss && boss->IsAlive() &&
           boss->GetVictim() == holder && !boss->HasAura(SPELL_THORIM_BERSERK) &&
           state.holdStacks >= ULDUAR_THORIM_LATE_HOLD_STACKS && state.handAgainDone != state.holdSerial &&
           ThorimHoldBare(state, holder) && !holder->HasAura(SPELL_HAND_OF_SACRIFICE) &&
           !holder->HasAura(SPELL_DIVINE_SACRIFICE) && !FreshlyStruck(holder);
}

HandRank RankFor(ThorimEncounterState const& state, Player* member, Player* holder, uint32 instanceId)
{
    if (member == holder || !HandCandidate(member, instanceId) || member->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        !OffCooldown(member, SPELL_HAND_OF_SACRIFICE))
        return HandRank::None;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_HAND_OF_SACRIFICE);
    if (!info || !member->IsWithinCombatRange(holder, info->GetMaxRange(true, member)) ||
        !member->IsWithinLOSInMap(holder))
        return HandRank::None;

    int32 const mana = static_cast<int32>(member->GetPower(POWER_MANA));
    int32 const cost = HandCost(member, SPELL_HAND_OF_SACRIFICE);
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
                   mana >= cost + HandCost(member, SPELL_DIVINE_SHIELD) &&
                   !StrikeWithin(state, ULDUAR_THORIM_HAND_SHIELD_STRIKE_LEAD_MS)
               ? HandRank::Damage
               : HandRank::None;
}

ObjectGuid ElectHandCaster(ThorimEncounterState const& state, Group* group, Player* holder, uint32 instanceId)
{
    ObjectGuid best;
    auto bestKey = std::make_tuple(HandRank::None, true, ObjectGuid::Empty);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        HandRank const rank = member ? RankFor(state, member, holder, instanceId) : HandRank::None;
        if (rank == HandRank::None)
            continue;

        ObjectGuid const guid = member->GetGUID();
        bool const other = guid != state.handCaster && guid != state.handReserve &&
                           guid != state.handReserveNext;
        auto const key = std::make_tuple(rank, other, guid);
        if (best.IsEmpty() || key < bestKey)
        {
            best = guid;
            bestKey = key;
        }
    }

    return best;
}

bool BareTankAhead(Group* group, uint32 instanceId)
{
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (MemberCounts(member, instanceId) && PlayerbotAI::IsTank(member) && member->getClass() != CLASS_PALADIN &&
            !ThorimLateHoldOpenerFor(member))
            return true;
    }

    return false;
}

bool HandReserveDue(ThorimEncounterState const& state, Group* group, Unit* boss, uint32 instanceId)
{
    return state.holdPair &&
           boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF) >= ULDUAR_THORIM_LATE_HOLD_FALLBACK_STACKS &&
           BareTankAhead(group, instanceId);
}

ObjectGuid ElectHandReserve(Group* group, uint32 instanceId, ObjectGuid kept, ObjectGuid taken)
{
    ObjectGuid best;
    auto bestKey = std::make_tuple(true, true, ObjectGuid::Empty);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetGUID() == taken || !HandCandidate(member, instanceId) ||
            PlayerbotAI::IsTank(member) || !OffCooldown(member, SPELL_HAND_OF_SACRIFICE) || !ShieldLeft(member))
            continue;

        ObjectGuid const guid = member->GetGUID();
        auto const key = std::make_tuple(member->HasAura(SPELL_AVENGING_WRATH_MARKER), guid != kept, guid);
        if (best.IsEmpty() || key < bestKey)
        {
            best = guid;
            bestKey = key;
        }
    }

    return best;
}
}

void ThorimTickHands(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ThorimPhase2Active(botAI))
    {
        state.handCaster = ObjectGuid::Empty;
        state.handElectedMs = 0;
        state.handReserve = ObjectGuid::Empty;
        state.handReserveNext = ObjectGuid::Empty;
        state.handScanMs = 0;
        return;
    }

    uint32 const now = getMSTime();
    if (state.handScanMs && getMSTimeDiff(state.handScanMs, now) < ULDUAR_THORIM_HAND_SCAN_INTERVAL_MS)
        return;

    state.handScanMs = now;

    Group* group = bot->GetGroup();
    Unit* boss = GetThorim(botAI);
    if (!group || !boss)
        return;

    uint32 const instanceId = bot->GetInstanceId();
    Player* holder = ObjectAccessor::GetPlayer(*bot, state.holdTank);
    ObjectGuid const caster =
        HandDue(state, boss, holder) ? ElectHandCaster(state, group, holder, instanceId) : ObjectGuid::Empty;
    if (state.handCaster.IsEmpty() && !caster.IsEmpty())
        state.handElectedMs = now;

    state.handCaster = caster;

    bool const reserve = HandReserveDue(state, group, boss, instanceId);
    state.handReserve = reserve ? ElectHandReserve(group, instanceId, state.handReserve, ObjectGuid::Empty)
                                : ObjectGuid::Empty;
    state.handReserveNext =
        state.handReserve.IsEmpty()
            ? ObjectGuid::Empty
            : ElectHandReserve(group, instanceId, state.handReserveNext, state.handReserve);
}

bool ThorimHandOnHolder(ThorimEncounterState const& state, Player* holder)
{
    return holder->HasAura(SPELL_HAND_OF_SACRIFICE) ||
           (!state.handCaster.IsEmpty() &&
            GetMSTimeDiffToNow(state.handElectedMs) < ULDUAR_THORIM_HAND_ON_WAY_MS);
}

bool ThorimHandReserved(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && (state->handReserve == bot->GetGUID() || state->handReserveNext == bot->GetGUID()) &&
           ThorimPhase2Active(botAI);
}

Player* ThorimHandTarget(PlayerbotAI* botAI, Player* bot, uint32& spellId)
{
    spellId = 0;
    ThorimEncounterState const* state = bot && bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    if (!state || state->handCaster != bot->GetGUID() || !ThorimPhase2Active(botAI))
        return nullptr;

    Player* holder = ObjectAccessor::GetPlayer(*bot, state->holdTank);
    if (!HandDue(*state, GetThorim(botAI), holder))
        return nullptr;

    bool const shield = !PlayerbotAI::IsTank(bot) && !ShieldRunning(bot);
    spellId = shield ? SPELL_DIVINE_SHIELD : SPELL_HAND_OF_SACRIFICE;
    Player* target = shield ? bot : holder;
    return botAI->CanCastSpell(spellId, target) ? target : nullptr;
}

bool CastThorimHand(PlayerbotAI* botAI, Player* target, uint32 spellId)
{
    if (!botAI->CastSpell(spellId, target))
        return false;

    if (spellId == SPELL_HAND_OF_SACRIFICE)
        ThorimNoteHandGiven(botAI->GetBot());

    return true;
}
}
