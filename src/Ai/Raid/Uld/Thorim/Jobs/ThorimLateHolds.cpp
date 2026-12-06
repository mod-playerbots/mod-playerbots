/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimLateHolds.h"

#include <algorithm>
#include <iterator>

#include "AiObjectContext.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimHands.h"
#include "ThorimHealing.h"
#include "ThorimState.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{
constexpr uint32 SPELL_LAST_STAND_AURA = 12976;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_IMMUNE_SHIELD_MARKER = 61988;

struct ThorimHoldCooldown
{
    uint8 playerClass;
    char const* name;
    uint32 spellId;
    uint32 auraId;
};

constexpr ThorimHoldCooldown HOLD_COOLDOWNS[] = {
    {CLASS_DRUID, "survival instincts", 61336, 61336},
    {CLASS_WARRIOR, "shield wall", 871, 871},
    {CLASS_WARRIOR, "last stand", 12975, SPELL_LAST_STAND_AURA},
    {CLASS_PALADIN, "divine protection", SPELL_DIVINE_PROTECTION, SPELL_DIVINE_PROTECTION},
    {CLASS_DEATH_KNIGHT, "icebound fortitude", 48792, 48792},
    {CLASS_DEATH_KNIGHT, "vampiric blood", 55233, 55233},
};

constexpr ThorimHoldCooldown HOLD_FALLBACKS[] = {
    {CLASS_DRUID, "barkskin", 22812, 22812},
    {CLASS_DRUID, "frenzied regeneration", 22842, 22842},
};

constexpr char const* HOLD_BLOCKED_NODES[] = {"frenzied regeneration", "divine shield"};

struct ThorimHoldExternal
{
    uint8 playerClass;
    char const* name;
    bool lowOnly;
    bool hand;
};

constexpr ThorimHoldExternal HOLD_EXTERNALS[] = {
    {CLASS_PRIEST, "pain suppression", false, false},
    {CLASS_PRIEST, "guardian spirit", false, false},
    {CLASS_PALADIN, "hand of sacrifice", false, true},
    {CLASS_PALADIN, "lay on hands", true, false},
};

constexpr char const* HOLD_EXTERNAL_NODES[] = {"pain suppression", "pain suppression on party",
                                               "guardian spirit on party", "lay on hands", "lay on hands on party"};

bool CanPayHoldSpell(Player* caster, SpellInfo const* info)
{
    if (info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE)
        return true;

    return info->CalcPowerCost(caster, info->GetSchoolMask()) <=
           static_cast<int32>(caster->GetPower(Powers(info->PowerType)));
}

bool HoldCooldownReady(PlayerbotAI* botAI, Player* bot, ThorimHoldCooldown const& row)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(row.spellId);
    return info && row.playerClass == bot->getClass() && bot->HasSpell(row.spellId) &&
           info->CheckShapeshift(bot->GetShapeshiftForm()) == SPELL_CAST_OK && CanPayHoldSpell(bot, info) &&
           botAI->CanCastSpell(row.spellId, bot);
}

bool HoldCooldownReadyFor(Player* tank, ThorimHoldCooldown const& row)
{
    return row.playerClass == tank->getClass() && tank->HasSpell(row.spellId) &&
           !tank->GetSpellHistory()->HasCooldown(row.spellId) &&
           (row.spellId != SPELL_DIVINE_PROTECTION || !tank->HasAura(SPELL_IMMUNE_SHIELD_MARKER));
}

bool HoldFallbackLeft(Player* tank)
{
    return std::any_of(std::begin(HOLD_FALLBACKS), std::end(HOLD_FALLBACKS),
                       [tank](ThorimHoldCooldown const& row) { return HoldCooldownReadyFor(tank, row); });
}

bool HoldFallback(uint32 spellId)
{
    return std::any_of(std::begin(HOLD_FALLBACKS), std::end(HOLD_FALLBACKS),
                       [spellId](ThorimHoldCooldown const& row) { return row.spellId == spellId; });
}

bool HoldCooldownRunning(Player* holder)
{
    return std::any_of(std::begin(HOLD_COOLDOWNS), std::end(HOLD_COOLDOWNS),
                       [holder](ThorimHoldCooldown const& row) { return holder->HasAura(row.auraId); });
}

bool HoldCooldownBegunWithin(Player* holder, uint32 withinMs)
{
    return std::any_of(std::begin(HOLD_COOLDOWNS), std::end(HOLD_COOLDOWNS),
                       [holder, withinMs](ThorimHoldCooldown const& row)
                       {
                           Aura const* aura = holder->GetAura(row.auraId);
                           return aura &&
                                  aura->GetMaxDuration() - aura->GetDuration() <= static_cast<int32>(withinMs);
                       });
}

bool OpensHold(ThorimEncounterState const& state, Player* tank)
{
    return state.holdStacks >= ThorimLateHoldOpenStacks(tank);
}

bool OpeningHold(ThorimEncounterState const& state, Player* tank)
{
    return state.holdTank == tank->GetGUID() && OpensHold(state, tank) &&
           GetMSTimeDiffToNow(state.holdSinceMs) <= ULDUAR_THORIM_LATE_HOLD_OPEN_MS;
}

uint32 ExternalSpellId(PlayerbotAI* casterAI, ThorimHoldExternal const& external)
{
    return casterAI->GetAiObjectContext()->GetValue<uint32>("spell id", external.name)->Get();
}

bool ExternalReady(Player* member, ThorimHoldExternal const& external, Player* holder, uint32 instanceId)
{
    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    if (!memberAI || member == holder || !MemberCounts(member, instanceId) ||
        member->getClass() != external.playerClass || !PlayerbotAI::IsHeal(member))
        return false;

    uint32 const spellId = ExternalSpellId(memberAI, external);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !member->HasSpell(spellId) || member->GetSpellHistory()->HasCooldown(spellId) ||
        !CanPayHoldSpell(member, info))
        return false;

    return member->IsWithinCombatRange(holder, info->GetMaxRange(true, member)) && member->IsWithinLOSInMap(holder);
}

void ElectHoldExternal(ThorimEncounterState& state, Player* bot, Group* group)
{
    bool const late = state.holdStacks >= ULDUAR_THORIM_LATE_HOLD_STACKS;
    Player* holder = late && state.holdExternalDone != state.holdSerial
                         ? ObjectAccessor::GetPlayer(*bot, state.holdTank)
                         : nullptr;
    if (!holder || !holder->IsAlive())
    {
        state.holdExternalCaster = ObjectGuid::Empty;
        return;
    }

    uint32 const instanceId = bot->GetInstanceId();
    for (size_t index = 0; index < std::size(HOLD_EXTERNALS); ++index)
    {
        if (HOLD_EXTERNALS[index].hand && ThorimHandOnHolder(state, holder))
            continue;

        ObjectGuid const kept = index == state.holdExternal ? state.holdExternalCaster : ObjectGuid::Empty;
        Player* best = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !ExternalReady(member, HOLD_EXTERNALS[index], holder, instanceId))
                continue;

            if (!best || member->GetGUID() == kept || (best->GetGUID() != kept && member->GetGUID() < best->GetGUID()))
                best = member;
        }

        if (best)
        {
            state.holdExternal = static_cast<uint8>(index);
            state.holdExternalCaster = best->GetGUID();
            return;
        }
    }

    state.holdExternalCaster = ObjectGuid::Empty;
}

bool ExternalDue(ThorimEncounterState const& state, Player* holder, ThorimHoldExternal const& external)
{
    if (holder->GetHealthPct() <
        (external.lowOnly ? ULDUAR_THORIM_LATE_HOLD_LAY_ON_HANDS_PCT : ULDUAR_THORIM_LATE_HOLD_EXTERNAL_LOW_PCT))
        return true;

    return !external.lowOnly &&
           GetMSTimeDiffToNow(state.holdSinceMs) >= ULDUAR_THORIM_LATE_HOLD_EXTERNAL_GRACE_MS &&
           ThorimHoldBare(state, holder) && !ThorimHandOnHolder(state, holder);
}

int32 ManaCost(Player* caster, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && info->PowerType == POWER_MANA ? info->CalcPowerCost(caster, info->GetSchoolMask()) : 0;
}

int32 HeldExternalManaCost(PlayerbotAI* botAI, Player* bot)
{
    int32 cost = 0;
    for (ThorimHoldExternal const& external : HOLD_EXTERNALS)
    {
        if (external.lowOnly || external.playerClass != bot->getClass())
            continue;

        uint32 const spellId = ExternalSpellId(botAI, external);
        if (spellId && bot->HasSpell(spellId) && !bot->GetSpellHistory()->HasCooldown(spellId))
            cost = std::max(cost, ManaCost(bot, spellId));
    }

    return cost;
}
}

void ThorimTickLateHolds(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ThorimPhase2Active(botAI))
    {
        state.holdTank.Clear();
        state.holdStacks = 0;
        state.holdCovered = false;
        state.holdPair = false;
        state.holdScanMs = 0;
        state.holdExternalCaster = ObjectGuid::Empty;
        return;
    }

    uint32 const now = getMSTime();
    if (state.holdScanMs && getMSTimeDiff(state.holdScanMs, now) < ULDUAR_THORIM_LATE_HOLD_SCAN_INTERVAL_MS)
        return;

    state.holdScanMs = now;

    Group* group = bot->GetGroup();
    Unit* boss = GetThorim(botAI);
    if (!group || !boss)
        return;

    uint32 tanks = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (MemberCounts(member, bot->GetInstanceId()) && PlayerbotAI::IsTank(member))
            ++tanks;
    }

    state.holdPair = tanks >= 2;

    Unit* victim = boss->IsAlive() ? boss->GetVictim() : nullptr;
    Player* taker = victim ? victim->ToPlayer() : nullptr;
    bool const tankHolds = taker && PlayerbotAI::IsTank(taker);
    bool const taken = tankHolds && taker->GetGUID() != state.holdTank;
    bool const extended = tankHolds && !taken && !taker->HasAura(SPELL_UNBALANCING_STRIKE) &&
                          ThorimStrikeMissedSince(state, state.holdSinceMs + ULDUAR_THORIM_LATE_HOLD_OPEN_MS);
    if (taken || extended)
    {
        state.holdTank = taker->GetGUID();
        ++state.holdSerial;
        state.holdSinceMs = now;
        state.holdStacks = boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF);
        state.holdCovered = false;
    }

    if (tankHolds && !state.holdCovered)
        state.holdCovered = HoldCooldownBegunWithin(taker, GetMSTimeDiffToNow(state.holdSinceMs));

    ElectHoldExternal(state, bot, group);
}

bool ThorimLateHoldsAhead(PlayerbotAI* botAI)
{
    ThorimEncounterState const* state = ThorimStateOf(botAI->GetBot());
    return state && state->holdPair && ThorimPhase2Active(botAI);
}

bool ThorimLateHoldsNear(PlayerbotAI* botAI)
{
    if (!ThorimLateHoldsAhead(botAI))
        return false;

    Unit* boss = GetThorim(botAI);
    return boss && boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF) >= ULDUAR_THORIM_LATE_HOLD_FALLBACK_STACKS;
}

bool ThorimLateHoldWrathHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return bot->getClass() == CLASS_PALADIN && ThorimLateHoldsNear(botAI) && ThorimLateHoldOpenerFor(bot);
}

bool ThorimOverdrawsExternal(PlayerbotAI* botAI, uint32 spellId)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsHeal(bot) || !ThorimLateHoldsAhead(botAI))
        return false;

    int32 const cost = ManaCost(bot, spellId);
    if (cost <= 0)
        return false;

    int32 const held = HeldExternalManaCost(botAI, bot);
    return held > 0 && static_cast<int32>(bot->GetPower(POWER_MANA)) < cost + held;
}

std::vector<std::string> ThorimLateHoldCooldownNames()
{
    std::vector<std::string> names;
    for (ThorimHoldCooldown const& row : HOLD_COOLDOWNS)
        names.push_back(row.name);

    names.insert(names.end(), std::begin(HOLD_BLOCKED_NODES), std::end(HOLD_BLOCKED_NODES));
    return names;
}

std::vector<std::string> ThorimLateHoldExternalNames()
{
    return std::vector<std::string>(std::begin(HOLD_EXTERNAL_NODES), std::end(HOLD_EXTERNAL_NODES));
}

std::vector<uint32> ThorimLateHoldCooldowns(PlayerbotAI* botAI, Player* bot)
{
    std::vector<uint32> ready;
    ThorimEncounterState const* state =
        bot && bot->IsAlive() && PlayerbotAI::IsTank(bot) ? ThorimStateOf(bot) : nullptr;
    if (!state || !ThorimPhase2Active(botAI))
        return ready;

    ThorimMine const* mine = MineOf(bot);
    Unit* boss = GetThorim(botAI);
    if (!OpeningHold(*state, bot) || (mine && mine->lateHoldOpened == state->holdSerial) || !boss ||
        boss->GetVictim() != bot)
    {
        return ready;
    }

    for (ThorimHoldCooldown const& row : HOLD_COOLDOWNS)
        if (HoldCooldownReady(botAI, bot, row))
            ready.push_back(row.spellId);

    if (ready.empty())
        for (ThorimHoldCooldown const& row : HOLD_FALLBACKS)
            if (HoldCooldownReady(botAI, bot, row))
                ready.push_back(row.spellId);

    return ready;
}

bool CastThorimLateHoldCooldown(PlayerbotAI* botAI, std::vector<uint32> const& spellIds)
{
    Player* bot = botAI->GetBot();
    for (uint32 const spellId : spellIds)
    {
        if (!botAI->CastSpell(spellId, bot))
            continue;

        if (!HoldFallback(spellId) || !HoldFallbackLeft(bot))
            ThorimNoteLateHoldOpened(bot);

        return true;
    }

    return false;
}

uint32 ThorimLateHoldOpenerFor(Player* tank)
{
    if (!tank)
        return 0;

    for (ThorimHoldCooldown const& row : HOLD_COOLDOWNS)
        if (HoldCooldownReadyFor(tank, row))
            return row.spellId;

    return 0;
}

uint32 ThorimLateHoldCallFor(Player* tank)
{
    if (uint32 const opener = ThorimLateHoldOpenerFor(tank))
        return opener;

    if (!tank)
        return 0;

    for (ThorimHoldCooldown const& row : HOLD_FALLBACKS)
        if (HoldCooldownReadyFor(tank, row))
            return row.spellId;

    return 0;
}

uint32 ThorimLateHoldOpenStacks(Player const* tank)
{
    return tank->getClass() == CLASS_PALADIN ? ULDUAR_THORIM_LATE_HOLD_PALADIN_STACKS
                                             : ULDUAR_THORIM_LATE_HOLD_STACKS;
}

bool ThorimHoldBare(ThorimEncounterState const& state, Player* holder)
{
    if (state.holdCovered || HoldCooldownRunning(holder))
        return false;

    return !ThorimLateHoldOpenerFor(holder) ||
           (OpensHold(state, holder) &&
            GetMSTimeDiffToNow(state.holdSinceMs) > ULDUAR_THORIM_LATE_HOLD_OPEN_MS);
}

Player* ThorimLateHoldExternalTarget(PlayerbotAI* botAI, Player* bot, char const*& spell)
{
    spell = nullptr;
    ThorimEncounterState const* state = bot && bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    if (!state || state->holdExternalCaster != bot->GetGUID() || state->holdExternalDone == state->holdSerial ||
        !ThorimPhase2Active(botAI))
        return nullptr;

    Player* holder = ObjectAccessor::GetPlayer(*bot, state->holdTank);
    ThorimHoldExternal const& external = HOLD_EXTERNALS[state->holdExternal];
    uint32 const spellId = ExternalSpellId(botAI, external);
    if (!holder || !holder->IsAlive() || !spellId || !ExternalDue(*state, holder, external) ||
        (external.hand && ThorimHandOnHolder(*state, holder)) || !botAI->CanCastSpell(spellId, holder))
        return nullptr;

    spell = external.name;
    return holder;
}

bool CastThorimLateHoldExternal(PlayerbotAI* botAI, Player* holder, char const* spell)
{
    if (!botAI->CastSpell(spell, holder))
        return false;

    ThorimNoteLateHoldExternal(botAI->GetBot());
    return true;
}
}
