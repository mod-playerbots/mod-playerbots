/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonState.h"
#include "AlgalonDefensives.h"
#include "AlgalonExplosions.h"
#include "AlgalonStateWrite.h"
#include "Player.h"
#include "Timer.h"
#include "UldData.h"
#include <cstring>

namespace UldAlgalon
{
namespace
{
AlgalonEncounterState* WritableState(Player* bot)
{
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return nullptr;

    return algalonEncounterStates.Find(bot->GetInstanceId());
}

void DropKite(AlgalonEncounterState& state, ObjectGuid const& guid)
{
    state.kiteHoleAssignments.erase(guid);
    state.kites.erase(guid);
}
}

RaidInstanceState<AlgalonEncounterState> algalonEncounterStates;

AlgalonEncounterState const* FindState(Player* bot)
{
    AlgalonEncounterState const* state = WritableState(bot);
    return state && getMSTimeDiff(state->lastTickMs, getMSTime()) <= ULDUAR_ALGALON_STATE_STALE_MS ? state : nullptr;
}

AlgalonEncounterState const* EngagedState(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged ? state : nullptr;
}

void ClaimAlgalonTankCut(Player* bot, AlgalonTankCut const& cut)
{
    AlgalonEncounterState* state = WritableState(bot);
    if (!state || !cut.target)
        return;

    bool const layOnHands = !std::strcmp(cut.why, "loh");
    (layOnHands ? state->layOnHandsClaimMs : state->tankCutClaimMs) = getMSTime();
}

void ClaimAlgalonExplosionCover(Player* bot, AlgalonExplosionCover const& cover)
{
    AlgalonEncounterState* state = WritableState(bot);
    if (!state)
        return;

    state->coverStar = cover.star;
    state->coverClaimMs = getMSTime();
}

void ClaimAlgalonExplosionPersonal(Player* bot, AlgalonPersonalPick const& pick)
{
    AlgalonEncounterState* state = WritableState(bot);
    if (!state)
        return;

    state->personalStars[bot->GetGUID()] = pick.star;
    if (pick.spellId == SPELL_ALGALON_ICE_BLOCK)
        state->personalBlocks[bot->GetGUID()] = pick.star;
}

void DropAlgalonNitroRunner(Player* bot)
{
    if (AlgalonEncounterState* state = WritableState(bot))
        state->nitroRunners.erase(bot->GetGUID());
}

void LatchAlgalonShelter(Player* bot)
{
    AlgalonEncounterState* state = WritableState(bot);
    AlgalonScanUnit const* hole = state ? ShelterHole(bot, *state) : nullptr;
    if (!hole)
        return;

    auto const latched = state->shelterAssignments.find(bot->GetGUID());
    if (latched == state->shelterAssignments.end() || latched->second != hole->guid)
        state->shelterAssignments[bot->GetGUID()] = hole->guid;
}

void StartAlgalonKite(Player* bot, ObjectGuid const& hole, AlgalonKite const& kite)
{
    AlgalonEncounterState* state = WritableState(bot);
    if (!state)
        return;

    state->kiteHoleAssignments[bot->GetGUID()] = hole;
    state->kites[bot->GetGUID()] = kite;
}

void NoteAlgalonKite(Player* bot, AlgalonKite const& kite)
{
    if (AlgalonEncounterState* state = WritableState(bot))
        state->kites[bot->GetGUID()] = kite;
}

void DropAlgalonKite(Player* bot)
{
    if (AlgalonEncounterState* state = WritableState(bot))
        DropKite(*state, bot->GetGUID());
}

void KeepAlgalonDodge(Player* bot, AlgalonDodgeGoal const& goal)
{
    if (AlgalonEncounterState* state = WritableState(bot))
        state->dodgeGoals[bot->GetGUID()] = goal;
}

void DropAlgalonDodge(Player* bot)
{
    if (AlgalonEncounterState* state = WritableState(bot))
        state->dodgeGoals.erase(bot->GetGUID());
}

void RefuseAlgalonKiteHole(Player* bot, ObjectGuid const& hole)
{
    AlgalonEncounterState* state = WritableState(bot);
    if (!state)
        return;

    state->kiteRefusedHoles.insert(hole);
    DropKite(*state, bot->GetGUID());
}

void AlgalonNoteHealAhead(Player* healer, PredictiveHealing::HealAhead const& plan)
{
    if (AlgalonEncounterState* state = WritableState(healer))
        PredictiveHealing::NoteAheadCast(state->prediction, healer, plan);
}

void AlgalonNoteSpikeHeal(Player* healer)
{
    if (AlgalonEncounterState* state = WritableState(healer))
        PredictiveHealing::NoteSpikeCast(state->prediction, healer);
}
}
