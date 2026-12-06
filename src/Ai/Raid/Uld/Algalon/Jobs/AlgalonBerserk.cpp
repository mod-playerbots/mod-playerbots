/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBerserk.h"

#include <algorithm>
#include <limits>
#include <string>
#include <tuple>

#include "AlgalonCommon.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "Unit.h"

namespace UldAlgalon
{
namespace
{
uint32 BerserkHoldStartMs(AlgalonEncounterState const& state)
{
    uint32 const berserkMs = state.introEndMs + ULDUAR_ALGALON_BERSERK_MS;
    uint32 start = berserkMs;
    if (state.nextBigBangMs && MsUntil(state.nextBigBangMs, berserkMs) >= 0 &&
        MsUntil(state.nextBigBangMs, berserkMs) <= ULDUAR_ALGALON_BERSERK_BIG_BANG_MS)
        start = state.nextBigBangMs + ULDUAR_ALGALON_BIG_BANG_CAST_MS + ULDUAR_ALGALON_BIG_BANG_STILL_MS;

    uint32 const moves = state.bigBangHitMs + ULDUAR_ALGALON_BIG_BANG_STILL_MS;
    return state.bigBangHitMs && MsUntil(moves, start) > 0 ? moves : start;
}

int32 ShieldLeftMs(Player* paladin)
{
    Aura const* shield = paladin->GetAura(SPELL_ALGALON_DIVINE_SHIELD);
    return shield ? shield->GetDuration() : 0;
}

bool ShieldReadyWithin(Player* paladin, int32 withinMs)
{
    if (paladin->getClass() != CLASS_PALADIN || !paladin->HasSpell(SPELL_ALGALON_DIVINE_SHIELD))
        return false;

    auto const outlasts = [&](uint32 spellId)
    {
        Aura const* aura = paladin->GetAura(spellId);
        return aura && aura->GetDuration() > withinMs;
    };

    return static_cast<int64>(paladin->GetSpellHistory()->GetRemainingCooldown(SPELL_ALGALON_DIVINE_SHIELD)) <=
               withinMs &&
           !outlasts(SPELL_ALGALON_FORBEARANCE) && !outlasts(SPELL_ALGALON_AVENGING_WRATH_MARKER);
}

bool HoldsWithin(Player* paladin, int32 withinMs)
{
    return InFight(paladin) && paladin->getClass() == CLASS_PALADIN &&
           (ShieldLeftMs(paladin) > ULDUAR_ALGALON_BERSERK_SHIELD_MIN_MS || ShieldReadyWithin(paladin, withinMs));
}

Player* ShieldedTaunter(Creature* boss, int32& leftMs)
{
    Unit::AuraEffectList const& taunts = boss->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT);
    if (taunts.empty())
        return nullptr;

    Unit* caster = taunts.back()->GetCaster();
    Player* taunter = caster ? caster->ToPlayer() : nullptr;
    if (!InFight(taunter))
        return nullptr;

    leftMs = std::min(taunts.back()->GetBase()->GetDuration(), ShieldLeftMs(taunter));
    return leftMs > 0 ? taunter : nullptr;
}

bool TauntReaches(Player* paladin, uint32 spellId, Unit* target, int32 withinMs)
{
    SpellInfo const* info = paladin->HasSpell(spellId) ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && target && CanPay(paladin, info) &&
           static_cast<int64>(paladin->GetSpellHistory()->GetRemainingCooldown(spellId)) <= withinMs &&
           paladin->IsWithinDistInMap(target, info->GetMaxRange(paladin->IsFriendlyTo(target), paladin)) &&
           paladin->IsWithinLOSInMap(target);
}

int32 UntilPunchMs(AlgalonEncounterState const& state, uint32 now)
{
    if (!state.lastPunchMs)
        return std::numeric_limits<int32>::max();

    uint32 const cast = state.bigBangHitMs - ULDUAR_ALGALON_BIG_BANG_CAST_MS;
    uint32 const moves = state.bigBangHitMs + ULDUAR_ALGALON_BIG_BANG_STILL_MS;
    uint32 due = state.lastPunchMs;
    do
    {
        due += ULDUAR_ALGALON_PHASE_PUNCH_INTERVAL_MS;
        if (state.bigBangHitMs && MsUntil(due, cast) >= 0 && MsUntil(due, moves) < 0)
            due = moves;
    } while (MsUntil(due, now) < -ULDUAR_ALGALON_PUNCH_SLACK_MS);

    return MsUntil(due, now);
}

bool PunchLands(Creature* boss, Player* paladin, int32 tauntMs, int32 punchMs, int32 holdMs)
{
    float const gap = std::max(0.0f, paladin->GetExactDist2d(boss) - ULDUAR_ALGALON_MELEE_REACH);
    int32 const runMs = static_cast<int32>(gap / std::max(1.0f, boss->GetSpeed(MOVE_RUN)) * IN_MILLISECONDS);
    return punchMs >= tauntMs + runMs - ULDUAR_ALGALON_PUNCH_SLACK_MS && punchMs <= tauntMs + holdMs;
}

bool PickTaunt(Player* paladin, Creature* boss, Player* victim, int32 withinMs, Unit*& target, uint32& tauntId)
{
    if (TauntReaches(paladin, SPELL_ALGALON_HAND_OF_RECKONING, boss, withinMs))
    {
        target = boss;
        tauntId = SPELL_ALGALON_HAND_OF_RECKONING;
        return true;
    }

    if (!victim || victim == paladin || !TauntReaches(paladin, SPELL_ALGALON_RIGHTEOUS_DEFENSE, victim, withinMs))
        return false;

    target = victim;
    tauntId = SPELL_ALGALON_RIGHTEOUS_DEFENSE;
    return true;
}

AlgalonBerserkTurn BerserkTurn(Group* group, Creature* boss, AlgalonEncounterState const& state, uint32 now)
{
    AlgalonBerserkTurn best;
    if (!state.berserk || state.bigBangCasting || boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
        boss->GetDiminishing(DIMINISHING_TAUNT) >= DIMINISHING_LEVEL_TAUNT_IMMUNE)
        return best;

    int32 tauntLeftMs = 0;
    Player* taunter = ShieldedTaunter(boss, tauntLeftMs);
    int32 const untilMs = std::max({0, MsUntil(BerserkHoldStartMs(state), now), tauntLeftMs});
    if (untilMs > ULDUAR_ALGALON_BERSERK_SHIELD_LEAD_MS)
        return best;

    Player* victim = BossHolder(boss);
    int32 const tauntMs = std::max(0, untilMs - ULDUAR_ALGALON_BERSERK_TAUNT_LEAD_MS);
    int32 const punchMs = UntilPunchMs(state, now);
    auto const rank = [&](AlgalonBerserkTurn const& turn)
    {
        return std::make_tuple(PunchLands(boss, turn.paladin, tauntMs, punchMs, ULDUAR_ALGALON_PUNCH_HOLD_MS),
                               !turn.shielded, turn.paladin != victim,
                               turn.tauntId != SPELL_ALGALON_HAND_OF_RECKONING, turn.paladin->GetExactDist2d(boss),
                               turn.paladin->GetGUID());
    };

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        AlgalonBerserkTurn turn;
        if (!IsBot(member) || member == taunter || IsAlgalonPhased(member) || !HoldsWithin(member, 0) ||
            !PickTaunt(member, boss, victim, tauntMs, turn.target, turn.tauntId))
            continue;

        turn.paladin = member;
        turn.untilMs = untilMs;
        turn.shielded = ShieldLeftMs(member) > ULDUAR_ALGALON_BERSERK_SHIELD_MIN_MS;
        if (!best.paladin || rank(turn) < rank(best))
            best = turn;
    }

    if (best.paladin)
        best.waitsForPunch = punchMs <= ULDUAR_ALGALON_PUNCH_WAIT_MS &&
                             PunchLands(boss, best.paladin, 0, punchMs, ULDUAR_ALGALON_PUNCH_WAIT_MS);

    return best;
}

bool KeepsShield(Player* bot, AlgalonEncounterState const& state)
{
    int32 const untilStart = MsUntil(BerserkHoldStartMs(state), getMSTime());
    return state.engaged && state.introEndMs && untilStart <= ULDUAR_ALGALON_SHIELD_KEPT_MS &&
           ShieldReadyWithin(bot, std::max(0, untilStart));
}

void CallHumanPaladin(Group* group, Creature* boss, AlgalonEncounterState& state, AlgalonBerserkTurn const& turn,
                      uint32 now)
{
    int32 leftMs = 0;
    if (!state.berserk || state.bigBangCasting || turn.paladin || MsUntil(BerserkHoldStartMs(state), now) > 0 ||
        boss->GetDiminishing(DIMINISHING_TAUNT) >= DIMINISHING_LEVEL_TAUNT_IMMUNE || ShieldedTaunter(boss, leftMs))
        return;

    Player* sender = FindTracker(group);
    for (GroupReference* ref = group->GetFirstMember(); sender && ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (IsBot(member) || !CanStayOut(member) || !HoldsWithin(member, 0) ||
            !state.berserkCalled.insert(member->GetGUID()).second)
            continue;

        SendAlgalonCall(sender, member->GetName() + ", Algalon is enraged: Divine Shield, then taunt him");
        return;
    }
}
}

bool AlgalonBerserkTurn::ShieldDue() const { return paladin && !shielded; }

bool AlgalonBerserkTurn::StandsBy() const
{
    return paladin && shielded && untilMs <= ULDUAR_ALGALON_BERSERK_STAND_BY_MS;
}

bool AlgalonBerserkTurn::TauntDue() const
{
    return paladin && untilMs <= ULDUAR_ALGALON_BERSERK_TAUNT_LEAD_MS && !waitsForPunch;
}

void TrackBerserk(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    state.berserk = boss->HasAura(SPELL_ALGALON_BERSERK);
    if (!state.introEndMs)
        return;

    int32 const untilStart = MsUntil(BerserkHoldStartMs(state), now);
    bool held = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!InFight(member))
            continue;

        if (Aura const* punch = member->GetAura(SPELL_ALGALON_PHASE_PUNCH))
        {
            uint32 const landed = now - static_cast<uint32>(punch->GetMaxDuration() - punch->GetDuration());
            if (!state.lastPunchMs || MsUntil(landed, state.lastPunchMs) > 0)
                state.lastPunchMs = landed;
        }

        held = held ||
               (untilStart <= ULDUAR_ALGALON_TAUNTS_HELD_MS && HoldsWithin(member, std::max(0, untilStart)));
    }

    state.tauntsHeld = held;
    AlgalonBerserkTurn const turn = BerserkTurn(group, boss, state, now);
    CallHumanPaladin(group, boss, state, turn, now);

    PlayerbotAI* holderAI = turn.paladin ? GET_PLAYERBOT_AI(turn.paladin) : nullptr;
    if (holderAI && (turn.ShieldDue() || turn.StandsBy()))
        holderAI->RequestSpellInterrupt();
}

AlgalonBerserkTurn GetAlgalonBerserkTurn(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    Creature* boss = state && state->engaged && group ? FindAlgalon(bot) : nullptr;
    if (!boss || bot->getClass() != CLASS_PALADIN)
        return {};

    AlgalonBerserkTurn const turn = BerserkTurn(group, boss, *state, getMSTime());
    return turn.paladin == bot ? turn : AlgalonBerserkTurn();
}

bool IsAlgalonBerserkHoldDue(Player* bot)
{
    AlgalonBerserkTurn const turn = GetAlgalonBerserkTurn(bot);
    return turn.ShieldDue() || turn.StandsBy();
}

bool AlgalonTauntsHeld(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->tauntsHeld;
}

bool AlgalonKeepsFromWrath(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && KeepsShield(bot, *state);
}

bool AlgalonKeepsFromForbearance(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->berserk && KeepsShield(bot, *state);
}
}
