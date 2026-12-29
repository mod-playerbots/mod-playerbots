/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimTanks.h"

#include <cmath>
#include <string>

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "ThorimBlizzard.h"
#include "ThorimColossus.h"
#include "ThorimGauntlet.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include "UldTankCall.h"

namespace UldThorim
{
void ThorimTickHumanTankCalls(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !ThorimPhase2Active(botAI))
        return;

    Unit* boss = GetThorim(botAI);
    if (!boss)
        return;

    constexpr uint32 scanIntervalMs = 250;
    uint32 const now = getMSTime();
    if (getMSTimeDiff(state.humanCallScanMs, now) < scanIntervalMs)
        return;

    state.humanCallScanMs = now;

    Unit* victim = boss->GetVictim();
    Player* holder = victim ? victim->ToPlayer() : nullptr;
    ObjectGuid const holderGuid = holder ? holder->GetGUID() : ObjectGuid::Empty;
    uint32 const stacks = boss->GetAuraCount(SPELL_THORIM_LIGHTNING_CHARGE_BUFF);
    if (holderGuid != state.humanCallHolder ||
        (holder && !holder->HasAura(SPELL_UNBALANCING_STRIKE) &&
         ThorimStrikeMissedSince(state, state.humanCallTurnMs + ULDUAR_THORIM_LATE_HOLD_OPEN_MS)))
    {
        state.humanCallHolder = holderGuid;
        state.humanCallTurnDone = false;
        state.humanCallTurnMs = now;
        state.humanCallTurnLate = holder && stacks >= ThorimLateHoldOpenStacks(holder);
    }

    if (!holder || IsBotPlayer(holder) || holder->HasAura(SPELL_UNBALANCING_STRIKE))
        return;

    uint32 const spellId = ReadyTankDefensiveSpell(holder, true, 0, 0);
    if (spellId && holder->GetHealthPct() < ULDUAR_THORIM_HUMAN_CALL_LOW_PCT)
    {
        CallHumanTankDefensive(bot, holder, spellId, 0, UldTankCallReason("uld_tank_call_low", "you are low"));
        return;
    }

    bool const opening =
        state.humanCallTurnLate && getMSTimeDiff(state.humanCallTurnMs, now) <= ULDUAR_THORIM_LATE_HOLD_OPEN_MS;
    uint32 const opener = opening ? ThorimLateHoldCallFor(holder) : 0;
    if (!state.humanCallTurnDone && opener)
        state.humanCallTurnDone = CallHumanTankDefensive(
            bot, holder, opener, 0,
            UldTankCallReason("uld_tank_call_thorim_stacks", "Thorim hits hard (%count stacks)", stacks));
}

namespace
{

bool ThorimTankCanAnchor(Player* member)
{
    return member && GET_PLAYERBOT_AI(member) && member->IsAlive() && member->GetMapId() == ULDUAR_MAP_ID &&
           PlayerbotAI::IsTank(member) && member->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;
}

Player* ElectThorimAnchorTank(PlayerbotAI* botAI, Group* group, ObjectGuid held)
{
    Unit* boss = GetThorim(botAI);
    Player* holdsBoss = nullptr;
    Player* lowest = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!ThorimTankCanAnchor(member))
            continue;

        if (member->GetGUID() == held)
            return member;

        if (boss && boss->GetVictim() == member)
            holdsBoss = member;

        if (!lowest || member->GetGUID() < lowest->GetGUID())
            lowest = member;
    }

    return holdsBoss ? holdsBoss : lowest;
}

}

void ThorimTickAnchorTank(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !NearThorimEncounter(bot))
        return;

    if (!ThorimPhase2Active(botAI))
    {
        state.anchorTank = ObjectGuid::Empty;
        state.anchorTankScanMs = 0;
        return;
    }

    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint32 const now = getMSTime();
    if (state.anchorTankScanMs &&
        getMSTimeDiff(state.anchorTankScanMs, now) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.anchorTankScanMs = now;

    Player* anchor = ElectThorimAnchorTank(botAI, group, state.anchorTank);
    state.anchorTank = anchor ? anchor->GetGUID() : ObjectGuid::Empty;
}

bool IsThorimAnchorTank(Player const* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return bot && state && state->anchorTank == bot->GetGUID();
}

bool ThorimTankSpotNeedsMove(PlayerbotAI* botAI, Player* bot, Position const& spot)
{
    Unit* const boss = GetThorim(botAI);
    if (boss && boss->GetVictim() == bot)
        return bot->GetExactDist2d(&spot) > ULDUAR_THORIM_PHASE2_HOLDER_TOLERANCE;

    return bot->GetDistance(spot) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE;
}

bool ThorimAtTankSpots(Player const* bot)
{
    return bot && bot->GetExactDist2d(&ULDUAR_THORIM_PHASE2_TANK_SPOT) <= ULDUAR_THORIM_SWAP_TANK_SPOT_RADIUS;
}

bool ThorimTankOnAnchor(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || !ThorimPhase2Active(botAI))
        return false;

    ThorimPhase2Role const role = GetThorimPhase2Role(botAI, bot);
    if (role != ThorimPhase2Role::MainTank && role != ThorimPhase2Role::OffTank)
        return false;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    Position spot;
    return TryGetThorimPhase2Spot(botAI, bot, role, spot) &&
           bot->GetDistance(spot) <= ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;
}

bool ThorimTankBoundForOffTankSpot(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || !ThorimPhase2Active(botAI) || bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    ThorimPhase2Role const role = GetThorimPhase2Role(botAI, bot);
    if (role != ThorimPhase2Role::MainTank && role != ThorimPhase2Role::OffTank)
        return false;

    Position spot;
    return TryGetThorimPhase2Spot(botAI, bot, role, spot) &&
           spot.GetExactDist2d(&ULDUAR_THORIM_PHASE2_OFFTANK_SPOT) < ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE;
}

bool ThorimTankWaitingOnHolder(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || !PlayerbotAI::IsTank(bot))
        return false;

    bool waiting = false;
    if (ThorimPhase2Active(botAI))
    {
        Unit* boss = GetThorim(botAI);
        Unit* victim = boss && boss->IsAlive() ? boss->GetVictim() : nullptr;
        Player* holder = victim ? victim->ToPlayer() : nullptr;
        waiting = holder && holder != bot && PlayerbotAI::IsTank(holder);
    }

    return waiting;
}

namespace
{
Creature* ThorimGauntletFlaggingMob(PlayerbotAI* botAI, Player* bot)
{
    Unit* held = ThorimGauntletGiantHeld(botAI, bot);
    Creature* giant = held ? held->ToCreature() : nullptr;
    if (giant && giant->GetCannotReachTarget())
        return giant;

    if (!IsBotPlayer(bot) || !PastThorimPortcullis(bot) || bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD ||
        ThorimPhase2Active(botAI))
        return nullptr;

    for (Unit* attacker : bot->getAttackers())
    {
        Creature* mob = attacker ? attacker->ToCreature() : nullptr;
        if (mob && mob->IsAlive() && IsThorimGauntletMob(mob) && mob->GetCannotReachTarget() == bot->GetGUID())
            return mob;
    }

    return nullptr;
}

Unit* ThorimGauntletUnreachableBy(PlayerbotAI* botAI, Player* bot)
{
    Creature* mob = ThorimGauntletFlaggingMob(botAI, bot);
    ThorimEncounterState const* state = mob ? ThorimStateOf(bot) : nullptr;
    if (!state)
        return nullptr;

    auto const held = state->gauntletUnreachable.find(bot->GetGUID());
    auto const since = state->gauntletUnreachableSinceMs.find(bot->GetGUID());
    if (held == state->gauntletUnreachable.end() || held->second != mob->GetGUID() ||
        since == state->gauntletUnreachableSinceMs.end() ||
        GetMSTimeDiffToNow(since->second) < ULDUAR_THORIM_UNREACH_GRACE_MS)
        return nullptr;

    return mob;
}

void TrackThorimGauntletUnreachable(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Creature* mob = ThorimGauntletFlaggingMob(botAI, bot);
    ObjectGuid const flagging = mob ? mob->GetGUID() : ObjectGuid::Empty;
    auto const held = state.gauntletUnreachable.find(bot->GetGUID());
    if (flagging == (held != state.gauntletUnreachable.end() ? held->second : ObjectGuid::Empty))
        return;

    if (!flagging)
    {
        state.gauntletUnreachable.erase(bot->GetGUID());
        state.gauntletUnreachableSinceMs.erase(bot->GetGUID());
        return;
    }

    state.gauntletUnreachable[bot->GetGUID()] = flagging;
    state.gauntletUnreachableSinceMs[bot->GetGUID()] = getMSTime();
}

bool ThorimUnreachableStepAllowed(Player* bot, Unit* boss, float x, float y)
{
    if (boss->GetEntry() == NPC_ANCIENT_RUNE_GIANT)
        return ThorimInRampBox(x, y);

    if (IsThorimGauntletMob(boss))
        return ThorimInRampBox(x, y) ||
               (x > ULDUAR_THORIM_ARENA_BOX_MAX_X && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
                ThorimRunicSmashSpotClear(GET_PLAYERBOT_AI(bot), bot, x));

    return ULDUAR_THORIM_NEAR_ARENA_CENTER.GetExactDist2d(x, y) <= ULDUAR_THORIM_UNREACH_ARENA_RADIUS;
}
}

Unit* ThorimUnreachableBy(PlayerbotAI* botAI, Player* bot)
{
    if (!bot)
        return nullptr;

    if (!ThorimPhase2Active(botAI))
        return ThorimGauntletUnreachableBy(botAI, bot);

    Unit* boss = GetThorim(botAI);
    Creature* thorim = boss && boss->IsAlive() && boss->IsInCombat() ? boss->ToCreature() : nullptr;
    if (!thorim || thorim->GetVictim() != bot)
        return nullptr;

    ObjectGuid const flagged = thorim->GetCannotReachTarget();
    if (!flagged || bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return nullptr;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || state->unreachable != flagged ||
        GetMSTimeDiffToNow(state->unreachableSinceMs) < ULDUAR_THORIM_UNREACH_GRACE_MS)
        return nullptr;

    return thorim;
}

void TrackThorimUnreachable(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!ThorimPhase2Active(botAI))
    {
        TrackThorimGauntletUnreachable(state, botAI);
        return;
    }

    Unit* boss = GetThorim(botAI);
    Creature* thorim = boss && boss->IsAlive() && boss->IsInCombat() ? boss->ToCreature() : nullptr;
    if (!thorim)
        return;

    ObjectGuid const flagged = thorim->GetCannotReachTarget();
    if (flagged != state.unreachable)
        state.unreachableSinceMs = getMSTime();
    state.unreachable = flagged;
}

bool ThorimUnreachableStep(Player* bot, Unit* boss, Position& out)
{
    if (!bot || !boss)
        return false;

    float const step = boss->GetCombatReach() + bot->GetCombatReach() + ULDUAR_THORIM_UNREACH_STEP_MARGIN;
    float const clear = step - ULDUAR_THORIM_UNREACH_ARRIVED;
    if (boss->GetExactDist2d(bot) >= clear)
        return false;

    float const away = boss->GetAngle(bot);
    float const turn = static_cast<float>(M_PI) / 6.0f;
    bool found = false;
    for (int const k : {0, 1, -1, 2, -2, 3, -3, 4, -4})
    {
        float const bearing = away + turn * static_cast<float>(k);
        float x = boss->GetPositionX() + step * std::cos(bearing);
        float y = boss->GetPositionY() + step * std::sin(bearing);
        if (!ThorimUnreachableStepAllowed(bot, boss, x, y))
            continue;

        float z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
        if (z <= INVALID_HEIGHT)
            z = bot->GetPositionZ();

        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z, false) ||
            boss->GetExactDist2d(x, y) < clear)
            continue;

        Position const spot(x, y, z);
        if (!found)
        {
            out = spot;
            found = true;
        }

        if (!ThorimSpotUnderBlizzard(bot, spot))
        {
            out = spot;
            return true;
        }
    }

    return found;
}

bool IsThorimStrikeSwapDue(PlayerbotAI* botAI, Player* bot)
{
    if (!NearThorimEncounter(bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsInWorld() || boss->IsDuringRemoveFromWorld())
        return false;

    if (!boss->IsAlive() || !boss->IsHostileTo(bot))
        return false;

    bool const isMainTank = PlayerbotAI::IsMainTank(bot);
    bool const isFirstAssistTank = PlayerbotAI::IsAssistTankOfIndex(bot, 0);
    if (!isMainTank && !isFirstAssistTank)
        return false;

    Unit* activeTank = boss->GetVictim();
    if (!activeTank || activeTank == bot)
        return false;

    Player* activeTankPlayer = activeTank->ToPlayer();
    if (!activeTankPlayer)
        return false;

    bool const partnerIsSwapTank = isMainTank ? PlayerbotAI::IsAssistTankOfIndex(activeTankPlayer, 0)
                                              : PlayerbotAI::IsMainTank(activeTankPlayer);
    if (!partnerIsSwapTank)
        return false;

    if (!ThorimAtTankSpots(bot))
        return false;

    if (bot->HasAura(SPELL_UNBALANCING_STRIKE) || !activeTank->HasAura(SPELL_UNBALANCING_STRIKE))
        return false;

    float const takerPct = bot->GetHealthPct();
    bool const tooLow = takerPct < ULDUAR_THORIM_STRIKE_SWAP_TAKER_MIN_PCT && takerPct < activeTank->GetHealthPct();
    return !tooLow;
}

bool IsThorimTankPickupDue(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimPhase2Active(botAI))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsInWorld() || boss->IsDuringRemoveFromWorld())
        return false;

    if (!boss->IsAlive() || !boss->IsHostileTo(bot))
        return false;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    Unit* victim = boss->GetVictim();
    if (victim == bot)
        return false;

    if (Player* holder = victim ? victim->ToPlayer() : nullptr)
        if (PlayerbotAI::IsTank(holder))
            return false;

    ThorimPhase2Role const role = GetThorimPhase2Role(botAI, bot);
    if (role == ThorimPhase2Role::MainTank)
        return true;

    if (role != ThorimPhase2Role::OffTank)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    ObjectGuid const mainTank = PlayerbotAI::GetMainTankGuid(group);
    if (mainTank.IsEmpty())
        return true;

    Player* tank = ObjectAccessor::FindPlayer(mainTank);
    return !tank || !tank->IsAlive() || !NearThorimEncounter(tank);
}
}
