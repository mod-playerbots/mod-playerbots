/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxState.h"
#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "VezaxCommon.h"
#include "VezaxStateWrite.h"

namespace UldVezax
{
RaidInstanceState<VezaxState> vezaxStates;

namespace
{
using PetStances = std::unordered_map<ObjectGuid, ReactStates>;
RaidInstanceState<PetStances> hushedPets;

ObjectGuid MarkedCamper(Unit* vezax, VezaxState const& state)
{
    if (!vezax->HasAura(SPELL_VEZAX_SARONITE_BARRIER))
        return ObjectGuid::Empty;

    for (auto const& ref : vezax->GetMap()->GetPlayers())
        if (Player* player = ref.GetSource();
            player && player->IsAlive() && player->HasAura(SPELL_MARK_OF_THE_FACELESS) &&
            vezax->GetVictim() != player && state.slotAssignments.count(player->GetGUID()))
            return player->GetGUID();

    return ObjectGuid::Empty;
}
}

VezaxState const& StateOf(Player* bot)
{
    static VezaxState const none{};
    VezaxState const* state = ViewOf(bot).engaged ? vezaxStates.Find(bot->GetInstanceId()) : nullptr;
    return state ? *state : none;
}

VezaxMine& Mine(Player* bot) { return vezaxStates.For(bot->GetInstanceId()).mine[bot->GetGUID()]; }

void ResetVezax(PlayerbotAI* botAI) { vezaxStates.Reset(botAI->GetBot()->GetInstanceId()); }

void Hush(Creature* pet)
{
    // emplace, not assign: a second hush would save passive as the stance to give back.
    hushedPets.For(pet->GetInstanceId()).emplace(pet->GetGUID(), pet->GetReactState());
    pet->SetReactState(REACT_PASSIVE);
}

void Unhush(Creature* pet)
{
    if (!IsHushed(pet))
        return;

    PetStances& stances = hushedPets.For(pet->GetInstanceId());
    pet->SetReactState(stances.at(pet->GetGUID()));
    stances.erase(pet->GetGUID());
}

bool IsHushed(Creature* pet)
{
    PetStances const* stances = hushedPets.Find(pet->GetInstanceId());
    return stances && stances->count(pet->GetGUID());
}

void VezaxNoteShadowCrash(Unit* vezax, Position const& impact, uint32 flightMs)
{
    VezaxState& state = vezaxStates.For(vezax->GetInstanceId());
    state.crashImpact = impact;
    state.crashCastMs = getMSTime();
    state.crashWindowMs = flightMs + ULDUAR_VEZAX_SHADOW_CRASH_LAND_SLACK_MS;
    state.crashMarked = MarkedCamper(vezax, state);
}

void VezaxNoteVaporKilled(Unit* vapor) { vezaxStates.For(vapor->GetInstanceId()).vaporKilled = true; }

void VezaxNoteAnimusSummoned(Unit* vapor)
{
    VezaxState& state = vezaxStates.For(vapor->GetInstanceId());
    state.animusSummoned = true;
    state.animusSummonMs = getMSTime();
}

void VezaxNoteVaporSummon(Unit* vezax)
{
    VezaxState& state = vezaxStates.For(vezax->GetInstanceId());
    ++state.vaporSummons;
    state.vaporSummonMs = getMSTime();
}

void VezaxNoteSurge(Unit* vezax)
{
    VezaxState& state = vezaxStates.For(vezax->GetInstanceId());
    if (state.animusSummoned)
        ++state.animusSurges;
}
}
