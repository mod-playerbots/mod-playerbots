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
#include "Unit.h"
#include "VezaxStateWrite.h"

#include <unordered_map>

namespace UldVezax
{
RaidInstanceState<VezaxEncounterState> vezaxEncounterStates;

VezaxEncounterState const* VezaxStateOf(PlayerbotAI* botAI)
{
    return VezaxEncounterActive(botAI) ? vezaxEncounterStates.Find(botAI->GetBot()->GetInstanceId()) : nullptr;
}

struct VezaxHushedPets
{
    std::unordered_map<ObjectGuid, ReactStates> stances;
};

static RaidInstanceState<VezaxHushedPets> vezaxHushedPets;

namespace
{
ObjectGuid VezaxMarkedCamper(Unit* vezax, VezaxEncounterState const& state)
{
    if (!vezax->HasAura(SPELL_VEZAX_SARONITE_BARRIER))
        return ObjectGuid::Empty;

    Map::PlayerList const& players = vezax->GetMap()->GetPlayers();
    for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
    {
        Player* player = itr->GetSource();
        if (!player || !player->IsAlive() || !player->HasAura(SPELL_MARK_OF_THE_FACELESS) ||
            vezax->GetVictim() == player)
            continue;

        if (state.slotAssignments.find(player->GetGUID()) != state.slotAssignments.end())
            return player->GetGUID();
    }

    return ObjectGuid::Empty;
}
}

void VezaxNoteShadowCrash(Unit* vezax, Position const& impact, uint32 flightMs)
{
    if (!vezax)
        return;

    VezaxEncounterState& state = vezaxEncounterStates.For(vezax->GetInstanceId());
    state.crashImpact = impact;
    state.crashCastMs = getMSTime();
    state.crashWindowMs = flightMs + ULDUAR_VEZAX_SHADOW_CRASH_LAND_SLACK_MS;
    state.crashMarked = VezaxMarkedCamper(vezax, state);
}

void VezaxHushPet(Creature* pet)
{
    // emplace, not assign: a second hush would save passive as the stance to give back.
    vezaxHushedPets.For(pet->GetInstanceId()).stances.emplace(pet->GetGUID(), pet->GetReactState());
    pet->SetReactState(REACT_PASSIVE);
}

void VezaxUnhushPet(Creature* pet)
{
    VezaxHushedPets* hushed = vezaxHushedPets.Find(pet->GetInstanceId());
    if (!hushed)
        return;

    auto const it = hushed->stances.find(pet->GetGUID());
    if (it == hushed->stances.end())
        return;

    pet->SetReactState(it->second);
    hushed->stances.erase(it);
}

bool VezaxIsHushedPet(Creature* pet)
{
    VezaxHushedPets const* hushed = vezaxHushedPets.Find(pet->GetInstanceId());
    return hushed && hushed->stances.count(pet->GetGUID());
}

void VezaxNoteVaporKilled(Unit* vapor)
{
    if (vapor)
        vezaxEncounterStates.For(vapor->GetInstanceId()).vaporKilled = true;
}

void VezaxNoteAnimusSummoned(Unit* vapor)
{
    if (!vapor)
        return;

    VezaxEncounterState& state = vezaxEncounterStates.For(vapor->GetInstanceId());
    state.animusSummoned = true;
    state.animusSummonMs = getMSTime();
}

void VezaxNoteVaporSummon(Unit* vezax)
{
    if (!vezax)
        return;

    VezaxEncounterState& state = vezaxEncounterStates.For(vezax->GetInstanceId());
    ++state.vaporSummons;
    state.vaporSummonMs = getMSTime();
}

void ResetVezaxEncounter(PlayerbotAI* botAI) { vezaxEncounterStates.Reset(botAI->GetBot()->GetInstanceId()); }

void VezaxNoteSurge(Unit* vezax)
{
    if (!vezax)
        return;

    VezaxEncounterState& state = vezaxEncounterStates.For(vezax->GetInstanceId());
    if (state.animusSummoned)
        ++state.animusSurges;
}
}
