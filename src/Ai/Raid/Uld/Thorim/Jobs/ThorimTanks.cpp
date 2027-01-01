/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimTanks.h"
#include "Creature.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "PlayerbotAI.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "ThorimBlizzard.h"
#include "ThorimColossus.h"
#include "ThorimGauntlet.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimOpening.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include "UldTankCall.h"
#include <cmath>

namespace UldThorim
{
namespace
{
bool OnFloor(Player const* bot) { return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD; }

bool AtTankSpots(Player const* bot)
{
    return bot->GetExactDist2d(ULDUAR_THORIM_PHASE2_TANK_SPOT) <= ULDUAR_THORIM_SWAP_TANK_SPOT_RADIUS;
}

Player* ElectAnchorTank(Player* bot, ObjectGuid held)
{
    Unit* boss = GetThorim(bot);
    Player* holdsBoss = nullptr;
    Player* lowest = nullptr;
    for (Player* member : FloorMembers(bot))
    {
        if (!AiOf(member) || !PlayerbotAI::IsTank(member))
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

Spot TankStand(Player* bot)
{
    if (!ThorimPhase2Active(bot))
        return std::nullopt;

    ThorimPhase2Role const role = GetThorimPhase2Role(bot);
    bool const tank = role == ThorimPhase2Role::MainTank || role == ThorimPhase2Role::OffTank;
    return tank ? ThorimPhase2Spot(bot, role) : std::nullopt;
}

Creature* GauntletFlaggingMob(Player* bot)
{
    Unit* held = ThorimGauntletGiantHeld(bot);
    Creature* giant = held ? held->ToCreature() : nullptr;
    if (giant && giant->GetCannotReachTarget())
        return giant;

    if (!IsBotPlayer(bot) || !PastThorimPortcullis(bot) || !OnFloor(bot) || ThorimPhase2Active(bot))
        return nullptr;

    for (Unit* attacker : bot->getAttackers())
    {
        Creature* mob = attacker ? attacker->ToCreature() : nullptr;
        if (mob && mob->IsAlive() && IsThorimGauntletMob(mob) && mob->GetCannotReachTarget() == bot->GetGUID())
            return mob;
    }

    return nullptr;
}

Unit* GauntletUnreachableBy(Player* bot)
{
    Creature* mob = GauntletFlaggingMob(bot);
    ThorimEncounterState const* state = mob ? ThorimStateOf(bot) : nullptr;
    ObjectGuid const* held = state ? Known(state->gauntletUnreachable, bot->GetGUID()) : nullptr;
    uint32 const* since = held && *held == mob->GetGUID() ? Known(state->gauntletUnreachableSinceMs, bot->GetGUID())
                                                          : nullptr;
    return since && GetMSTimeDiffToNow(*since) >= ULDUAR_THORIM_UNREACH_GRACE_MS ? mob : nullptr;
}

void TrackGauntletUnreachable(ThorimEncounterState& state, Player* bot)
{
    Creature* mob = GauntletFlaggingMob(bot);
    ObjectGuid const flagging = mob ? mob->GetGUID() : ObjectGuid::Empty;
    ObjectGuid const* held = Known(state.gauntletUnreachable, bot->GetGUID());
    if (flagging == (held ? *held : ObjectGuid::Empty))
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

Creature* FightingThorim(Player* bot)
{
    Unit* boss = GetThorim(bot);
    return boss && boss->IsAlive() && boss->IsInCombat() ? boss->ToCreature() : nullptr;
}

Unit* UnreachableBy(Player* bot)
{
    if (!ThorimPhase2Active(bot))
        return GauntletUnreachableBy(bot);

    Creature* thorim = FightingThorim(bot);
    ObjectGuid const flagged =
        thorim && thorim->GetVictim() == bot ? thorim->GetCannotReachTarget() : ObjectGuid::Empty;
    ThorimEncounterState const* state = flagged && OnFloor(bot) ? ThorimStateOf(bot) : nullptr;
    return state && state->unreachable == flagged &&
                   GetMSTimeDiffToNow(state->unreachableSinceMs) >= ULDUAR_THORIM_UNREACH_GRACE_MS
               ? thorim
               : nullptr;
}

bool StepAllowed(Player* bot, Unit* boss, float x, float y)
{
    if (boss->GetEntry() == NPC_ANCIENT_RUNE_GIANT)
        return ThorimInRampBox(x, y) ||
               ULDUAR_THORIM_RUNE_GIANT_DOOR_SPOT.GetExactDist2d(x, y) <= ULDUAR_THORIM_RUNE_GIANT_DOOR_REACH;

    if (IsThorimGauntletMob(boss))
        return ThorimInRampBox(x, y) ||
               (x > ULDUAR_THORIM_ARENA_BOX_MAX_X && y < ULDUAR_THORIM_ARENA_BOX_MAX_Y &&
                ThorimRunicSmashSpotClear(bot, x));

    return ULDUAR_THORIM_NEAR_ARENA_CENTER.GetExactDist2d(x, y) <= ULDUAR_THORIM_UNREACH_ARENA_RADIUS;
}

bool WalksBackward(Player* bot, Position const& to, Unit* facing)
{
    return std::cos(bot->GetAbsoluteAngle(to) - bot->GetAbsoluteAngle(facing)) < 0.0f;
}

bool TakeThorim(RaidTankAction& self, Player* bot)
{
    Unit* boss = GetThorim(bot);
    if (!boss || !boss->IsAlive())
        return false;

    if (CurrentTargetOf(bot) != boss)
        return self.Attack(boss);

    return boss->GetVictim() != bot && AiOf(bot)->DoSpecificAction("taunt spell", Event(), true);
}
}

void ThorimTickHumanTankCalls(ThorimEncounterState& state, Player* bot)
{
    constexpr uint32 scanIntervalMs = 250;
    if (!ThorimPhase2Active(bot) || !ScanDue(state.humanCallScanMs, scanIntervalMs))
        return;

    uint32 const now = getMSTime();
    Unit* boss = GetThorim(bot);
    Player* holder = HeldBy(boss);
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

void ThorimTickAnchorTank(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
    {
        state.anchorTank = ObjectGuid::Empty;
        state.anchorTankScanMs = 0;
        return;
    }

    if (!ScanDue(state.anchorTankScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    Player* anchor = ElectAnchorTank(bot, state.anchorTank);
    state.anchorTank = anchor ? anchor->GetGUID() : ObjectGuid::Empty;
}

void TrackThorimUnreachable(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
    {
        TrackGauntletUnreachable(state, bot);
        return;
    }

    Creature* thorim = FightingThorim(bot);
    if (!thorim)
        return;

    ObjectGuid const flagged = thorim->GetCannotReachTarget();
    if (flagged != state.unreachable)
        state.unreachableSinceMs = getMSTime();
    state.unreachable = flagged;
}

bool IsThorimAnchorTank(Player const* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->anchorTank == bot->GetGUID();
}

bool ThorimTankSpotNeedsMove(Player* bot, Position const& spot)
{
    Unit* const boss = GetThorim(bot);
    if (boss && boss->GetVictim() == bot)
        return bot->GetExactDist2d(spot) > ULDUAR_THORIM_PHASE2_HOLDER_TOLERANCE;

    return bot->GetDistance(spot) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE;
}

bool ThorimTauntWouldSteal(Player* bot)
{
    Unit* boss = ThorimPhase2Active(bot) ? GetThorim(bot) : nullptr;
    if (!boss || CurrentTargetOf(bot) != boss || boss->GetVictim() == bot)
        return false;

    Player* holder = HeldBy(boss);
    return (holder && PlayerbotAI::IsTank(holder)) || (!AtTankSpots(bot) && !IsThorimAnchorTank(bot));
}

bool ThorimTankOnAnchor(Player* bot)
{
    Spot const stand = TankStand(bot);
    return stand && bot->GetDistance(*stand) <= ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;
}

bool ThorimTankBoundForOffTankSpot(Player* bot)
{
    Spot const stand = TankStand(bot);
    return stand && stand->GetExactDist2d(ULDUAR_THORIM_PHASE2_OFFTANK_SPOT) < ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE;
}

bool ThorimTankTowing(Player* bot)
{
    return ThorimPhase2Active(bot) && OnFloor(bot) && GetThorim(bot)->GetVictim() == bot &&
           bot->GetExactDist2d(ULDUAR_THORIM_PHASE2_TANK_SPOT) > ULDUAR_THORIM_PHASE2_HOLDER_TOLERANCE;
}

bool ThorimTankWaitingOnHolder(Player* bot)
{
    if (!PartOf(bot).tank)
        return false;

    Unit* boss = ThorimPhase2Active(bot) ? GetThorim(bot) : nullptr;
    Player* holder = boss && boss->IsAlive() ? HeldBy(boss) : nullptr;
    return holder && holder != bot && PlayerbotAI::IsTank(holder);
}

bool ThorimWaitingTankSwings(Player* bot)
{
    return ThorimTankWaitingOnHolder(bot) && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && bot->GetVictim() &&
           bot->GetVictim() == GetThorim(bot);
}

Spot ThorimUnreachableStep(Player* bot)
{
    Unit* boss = UnreachableBy(bot);
    if (!boss)
        return std::nullopt;

    float const step = boss->GetCombatReach() + bot->GetCombatReach() + ULDUAR_THORIM_UNREACH_STEP_MARGIN;
    float const clear = step - ULDUAR_THORIM_UNREACH_ARRIVED;
    if (boss->GetExactDist2d(bot) >= clear)
        return std::nullopt;

    float const turn = static_cast<float>(M_PI) / 6.0f;
    Spot nearest;
    for (int const k : {0, 1, -1, 2, -2, 3, -3, 4, -4})
    {
        Position spot = SpotAt(*boss, boss->GetAngle(bot) + turn * static_cast<float>(k), step);
        if (!StepAllowed(bot, boss, spot.m_positionX, spot.m_positionY))
            continue;

        spot.m_positionZ = bot->GetMapWaterOrGroundLevel(spot.m_positionX, spot.m_positionY, bot->GetPositionZ());
        if (spot.m_positionZ <= INVALID_HEIGHT)
            spot.m_positionZ = bot->GetPositionZ();

        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), spot.m_positionX, spot.m_positionY,
                                                            spot.m_positionZ, false) ||
            boss->GetExactDist2d(spot) < clear)
            continue;

        if (!ThorimSpotUnderBlizzard(bot, spot))
            return spot;

        if (!nearest)
            nearest = spot;
    }

    return nearest;
}

bool IsThorimStrikeSwapDue(Player* bot)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    if (!boss || !boss->IsInWorld() || boss->IsDuringRemoveFromWorld() || !boss->IsAlive() ||
        !ThorimHostile(boss, bot))
        return false;

    Player* holder = HeldBy(boss);
    if (!holder || holder == bot || !AtTankSpots(bot))
        return false;

    bool const main = PlayerbotAI::IsMainTank(bot);
    if (!(main ? PlayerbotAI::IsAssistTankOfIndex(holder, 0)
               : PlayerbotAI::IsAssistTankOfIndex(bot, 0) && PlayerbotAI::IsMainTank(holder)))
        return false;

    if (bot->HasAura(SPELL_UNBALANCING_STRIKE) || !holder->HasAura(SPELL_UNBALANCING_STRIKE))
        return false;

    float const takerPct = bot->GetHealthPct();
    return takerPct >= ULDUAR_THORIM_STRIKE_SWAP_TAKER_MIN_PCT || takerPct >= holder->GetHealthPct();
}

bool IsThorimTankPickupDue(Player* bot)
{
    Unit* boss = ThorimPhase2Active(bot) && OnFloor(bot) ? GetThorim(bot) : nullptr;
    if (!boss || !boss->IsAlive() || boss->GetVictim() == bot)
        return false;

    Player* holder = HeldBy(boss);
    if (holder && PlayerbotAI::IsTank(holder))
        return false;

    ThorimPhase2Role const role = GetThorimPhase2Role(bot);
    if (role != ThorimPhase2Role::OffTank || !bot->GetGroup())
        return role == ThorimPhase2Role::MainTank;

    Player* tank = ObjectAccessor::FindPlayer(PlayerbotAI::GetMainTankGuid(bot->GetGroup()));
    return !tank || !tank->IsAlive() || !NearThorimEncounter(tank);
}

bool ThorimRedirectWindow(Player* bot)
{
    if (ThorimSplitActive(bot))
    {
        ThorimEncounterState const* state = ThorimStateOf(bot);
        return state && state->balconyRelease != ThorimBalconyRelease::Held;
    }

    std::optional<uint32> const elapsedMs = ThorimPhase2ElapsedMs(bot);
    return elapsedMs && *elapsedMs <= ULDUAR_THORIM_REDIRECT_WINDOW_MS;
}

Player* ThorimRedirectTank(Player* bot)
{
    if (!ThorimPhase2Active(bot) || !ThorimRedirectWindow(bot))
        return nullptr;

    Player* holder = HeldBy(GetThorim(bot));
    if (holder && PlayerbotAI::IsTank(holder))
        return holder;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    ObjectGuid tankGuid = state ? state->anchorTank : ObjectGuid::Empty;
    if (tankGuid.IsEmpty() && bot->GetGroup())
        tankGuid = PlayerbotAI::GetMainTankGuid(bot->GetGroup());

    Player* tank = ObjectAccessor::GetPlayer(*bot, tankGuid);
    return tank && tank->IsAlive() ? tank : nullptr;
}

bool IsThorimRedirectDue(Player* bot)
{
    bool const rogue = bot->getClass() == CLASS_ROGUE;
    Player* tank = rogue || bot->getClass() == CLASS_HUNTER ? ThorimRedirectTank(bot) : nullptr;
    return tank && tank != bot &&
           bot->GetExactDist(tank) <= (rogue ? ULDUAR_THORIM_TRICKS_RANGE : ULDUAR_THORIM_MISDIRECTION_RANGE) &&
           CurrentTargetOf(bot) == GetThorim(bot) &&
           AiOf(bot)->CanCastSpell(rogue ? "tricks of the trade" : "misdirection", tank);
}

bool StepBackIntoReach(RaidWalkAction& self, Player* bot)
{
    Spot const step = ThorimUnreachableStep(bot);
    return step && GoTo(self, *step, MovementPriority::MOVEMENT_FORCED, true,
                        WalksBackward(bot, *step, UnreachableBy(bot)));
}

bool TakeThorimOnStrike(RaidTankAction& self, Player* bot)
{
    return IsThorimStrikeSwapDue(bot) && TakeThorim(self, bot);
}

bool PickThorimUp(RaidTankAction& self, Player* bot) { return IsThorimTankPickupDue(bot) && TakeThorim(self, bot); }
}
