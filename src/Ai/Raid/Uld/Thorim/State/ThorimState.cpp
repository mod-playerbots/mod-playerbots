/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimState.h"

#include <utility>
#include <vector>

#include "Player.h"
#include "PlayerbotAI.h"
#include "ThorimStateWrite.h"
#include "Timer.h"
#include "Unit.h"

namespace UldThorim
{
RaidInstanceState<ThorimEncounterState> thorimStates;

ThorimEncounterState const* ThorimStateOf(Player const* bot)
{
    ThorimEncounterState const* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr;
    if (!state || !state->refreshMs || getMSTimeDiff(state->refreshMs, getMSTime()) > ULDUAR_THORIM_STATE_STALE_MS)
        return nullptr;

    return state;
}

ThorimMine& Mine(Player* self) { return thorimStates.For(self->GetInstanceId()).mine[self->GetGUID()]; }

ThorimMine const* MineOf(Player const* self)
{
    ThorimEncounterState const* state = ThorimStateOf(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

ThorimSquad SquadOf(ThorimEncounterState const& state, Player const* member)
{
    auto const itr = state.squads.find(member->GetGUID());
    return itr == state.squads.end() ? ThorimSquad::Arena : static_cast<ThorimSquad>(itr->second);
}

void ThorimNoteOrbEscape(Player* bot, Position const& spot)
{
    if (!bot)
        return;

    ThorimEncounterState& state = thorimStates.For(bot->GetInstanceId());
    auto const noted = state.orbEscapes.find(bot->GetGUID());
    if (noted != state.orbEscapes.end() &&
        noted->second.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) <= 1.0f)
        return;

    state.orbEscapes[bot->GetGUID()] = spot;
}

void ThorimNoteFollowMasterStripped(Player* bot)
{
    if (!bot)
        return;

    thorimStates.For(bot->GetInstanceId()).followMasterStripped.insert(bot->GetGUID());
}

void ThorimNoteFollowMasterRestored(Player* bot)
{
    if (ThorimEncounterState* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr)
        state->followMasterStripped.erase(bot->GetGUID());
}

void ThorimNoteArenaArrived(Player* bot, bool arrived)
{
    ThorimEncounterState& state = thorimStates.For(bot->GetInstanceId());
    if (arrived)
        state.arenaAnchorArrived.insert(bot->GetGUID());
    else
        state.arenaAnchorArrived.erase(bot->GetGUID());
}

void ThorimRingMarkArrived(Player* bot)
{
    if (bot)
        thorimStates.For(bot->GetInstanceId()).ringArrived.insert(bot->GetGUID());
}

void ThorimRingClearArrived(Player* bot)
{
    if (bot)
        thorimStates.For(bot->GetInstanceId()).ringArrived.erase(bot->GetGUID());
}

void ThorimNoteRingCovered(Player* bot, bool covered)
{
    ThorimEncounterState& state = thorimStates.For(bot->GetInstanceId());
    if (covered != (state.ringStepped.count(bot->GetGUID()) > 0))
    {
        if (covered)
            state.ringStepped.insert(bot->GetGUID());
        else
            state.ringStepped.erase(bot->GetGUID());

        state.ringArrived.erase(bot->GetGUID());
    }
}

void ThorimNoteOpeningReleased(Player* bot)
{
    thorimStates.For(bot->GetInstanceId()).openingReleased.insert(bot->GetGUID());
}

void ThorimNoteBalconyStep(Player* bot, uint8 step)
{
    if (ThorimEncounterState* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr)
        state->balconyStep[bot->GetGUID()] = step;
}

void ThorimNoteDpsTarget(Player* bot, ObjectGuid target)
{
    if (ThorimEncounterState* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr)
        state->dpsTargets[bot->GetGUID()] = target;
}

void ThorimNoteMarksCleared(Player* bot) { thorimStates.For(bot->GetInstanceId()).marksCleared = true; }

void ThorimNotePetRecall(Player* bot, Unit* pet)
{
    if (ThorimEncounterState* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr)
        state->petRecallMs[pet->GetGUID()] = getMSTime();
}

void ThorimNotePetOrder(Player* bot, Unit* pet)
{
    if (ThorimEncounterState* state = bot ? thorimStates.Find(bot->GetInstanceId()) : nullptr)
        state->petRecallMs[pet->GetGUID()] = getMSTime();
}

uint32 ThorimTrackPetUnreachable(Player* bot, Unit* pet, bool flagged)
{
    ThorimEncounterState* state = bot && pet ? thorimStates.Find(bot->GetInstanceId()) : nullptr;
    if (!state)
        return 0;

    if (!flagged)
    {
        state->petUnreachSinceMs.erase(pet->GetGUID());
        return 0;
    }

    auto const [since, fresh] = state->petUnreachSinceMs.try_emplace(pet->GetGUID(), getMSTime());
    return fresh ? 0 : GetMSTimeDiffToNow(since->second);
}

void ThorimNoteSlowDispel(Player* healer, Player* walker)
{
    ThorimEncounterState* state = healer && walker ? thorimStates.Find(healer->GetInstanceId()) : nullptr;
    if (!state)
        return;

    state->mine[walker->GetGUID()].slowDispelLitMs = state->lightningOrbLitMs;
}

void ThorimNoteLateHoldOpened(Player* tank)
{
    if (ThorimEncounterState* state = tank ? thorimStates.Find(tank->GetInstanceId()) : nullptr)
        state->mine[tank->GetGUID()].lateHoldOpened = state->holdSerial;
}

void ThorimNoteLateHoldExternal(Player* healer)
{
    if (ThorimEncounterState* state = healer ? thorimStates.Find(healer->GetInstanceId()) : nullptr)
        state->holdExternalDone = state->holdSerial;
}

void ThorimNoteHandGiven(Player* paladin)
{
    ThorimEncounterState* state = paladin ? thorimStates.Find(paladin->GetInstanceId()) : nullptr;
    if (!state)
        return;

    if (state->handDone == state->holdSerial)
        state->handAgainDone = state->holdSerial;
    else
        state->handDone = state->holdSerial;
}

bool ThorimFollowMasterStripped(Player const* bot)
{
    ThorimEncounterState const* state = bot && bot->GetInstanceId() ? thorimStates.Find(bot->GetInstanceId()) : nullptr;
    return state && state->followMasterStripped.count(bot->GetGUID()) > 0;
}

bool ThorimFollowMasterRestoreDue(Player* bot)
{
    ThorimEncounterState const* state = bot && bot->GetInstanceId() ? thorimStates.Find(bot->GetInstanceId()) : nullptr;
    return state && state->followMasterStripped.count(bot->GetGUID()) && state->resetDone.count(bot->GetGUID());
}

void TrackThorimEngagement(ThorimEncounterState& state, Unit* boss)
{
    if (boss->IsInCombat())
        state.resetDone.clear();

    if ((boss->GetHealth() < boss->GetMaxHealth() || boss->IsInCombat()) &&
        boss->GetPositionZ() >= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        state.phase2StartMs = 0;
}

namespace
{
ObjectGuid GuidOf(ObjectGuid guid) { return guid; }

template <class V>
ObjectGuid GuidOf(std::pair<ObjectGuid const, V> const& entry)
{
    return entry.first;
}

template <class Assignments>
void Unassign(Assignments& assignments)
{
    std::vector<ObjectGuid> guids;
    for (auto const& entry : assignments)
        guids.push_back(GuidOf(entry));

    for (ObjectGuid guid : guids)
        assignments.erase(guid);
}
}

void ResetThorimEncounterState(PlayerbotAI* botAI)
{
    ThorimEncounterState* found = thorimStates.Find(botAI->GetBot()->GetInstanceId());
    if (!found)
        return;

    ThorimEncounterState& state = *found;
    Unassign(state.meleeSlots);
    Unassign(state.ringArrived);
    Unassign(state.ringStepped);
    Unassign(state.barrierBailing);
    Unassign(state.arenaAnchorArrived);
    Unassign(state.orbEscapes);
    Unassign(state.balconyStep);
    Unassign(state.dpsTargets);
    Unassign(state.rangedSlots);
    Unassign(state.openingSlots);
    Unassign(state.balconyHoldSlots);
    Unassign(state.openingReleased);
    state.petRecallMs.clear();
    state.petUnreachSinceMs.clear();

    state.resetDone.clear();
    for (ObjectGuid guid : state.followMasterStripped)
        state.resetDone.insert(guid);

    state.runicSmashSide = 0;
    state.runicSmashSeenMs = 0;
    state.smashScanMs = 0;
    state.packHealth.clear();
    state.packHurtMs = 0;
    state.packScanMs = 0;
    state.packSeekMob = ObjectGuid::Empty;
    state.leverPulled = false;
    state.leadNext = 0;
    state.leadStepMs = 0;
    state.chargedOrbGuid = ObjectGuid::Empty;
    state.orbScanMs = 0;
    state.lightningOrbGuid = ObjectGuid::Empty;
    state.lightningOrbScanMs = 0;
    state.lightningOrbLitMs = 0;
    state.lightningOrbLastLitMs = 0;
    state.ringSlots = {};
    state.ringAnchor = 0.0f;
    state.ringLatched = false;
    state.ringOrb.Clear();
    state.ringSolveMs = 0;
    state.mine.clear();
    state.chainLightningEndMs = 0;
    state.chainLightningStartMs = 0;
    state.blizzardSpots.clear();
    state.blizzardBunnies.clear();
    state.blizzardScanMs = 0;
    state.bossGuid.Clear();
    state.colossusGuid.Clear();
    state.colossusScanMs = 0;
    state.runeGiantGuid.Clear();
    state.runeGiantScanMs = 0;
    state.squads.clear();
    state.squadsAssigned = false;
    state.sifJoined = false;
    state.sifSpot = Position();
    state.sifLandedMs = 0;
    state.sifScanMs = 0;
    state.humanSquadScanMs = 0;
    state.marksCleared = false;
    state.phase2StartMs = 0;
    state.unreachable = ObjectGuid::Empty;
    state.unreachableSinceMs = 0;
    Unassign(state.gauntletUnreachable);
    state.gauntletUnreachableSinceMs.clear();
    state.unbalancingStrikeMs = 0;
    state.strikeScanMs = 0;
    state.holdTank.Clear();
    state.holdSerial = 0;
    state.holdSinceMs = 0;
    state.holdStacks = 0;
    state.holdCovered = false;
    state.holdPair = false;
    state.holdScanMs = 0;
    state.holdExternalCaster = ObjectGuid::Empty;
    state.holdExternal = 0;
    state.holdExternalDone = 0;
    state.handCaster = ObjectGuid::Empty;
    state.handElectedMs = 0;
    state.handReserve = ObjectGuid::Empty;
    state.handReserveNext = ObjectGuid::Empty;
    state.handDone = 0;
    state.handAgainDone = 0;
    state.handScanMs = 0;
}
}
