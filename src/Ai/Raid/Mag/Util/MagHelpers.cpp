/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MagHelpers.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <initializer_list>
#include <mutex>

using namespace EncounterHelpers;

namespace MagHelpers
{

namespace
{

std::mutex magStateMutex;
std::unordered_map<uint32, MagInstanceState> magStates;

}

Unit* GetMagtheridon(Player* bot)
{
    if (!IsBossInProgress(bot, MAP_MAGTHERIDONS_LAIR, Id(MagBosses::DATA_MAGTHERIDON)))
        return nullptr;

    return FindThreatTarget(bot, "magtheridon");
}

std::vector<CubeInfo> GetManticronCubes(Player* bot)
{
    GuidVector const guids = FindGameObjectGuidsAround(
        bot, MAGTHERIDON_SPAWN_POSITION, MAG_ROOM_SEARCH_RADIUS,
        { Id(MagObjects::GO_MANTICRON_CUBE) });

    std::vector<CubeInfo> cubes;
    cubes.reserve(guids.size());
    for (ObjectGuid const& guid : guids)
    {
        if (GameObject* cube = ObjectAccessor::GetGameObject(*bot, guid))
            cubes.push_back({ guid, cube->GetPositionX(), cube->GetPositionY() });
    }

    return cubes;
}

// The Channelers all have the same entry, so the DB GUIDs are needed to tell them apart.
Creature* GetChanneler(Player* bot, uint32 dbGuid)
{
    Map* map = bot->GetMap();
    if (!map)
        return nullptr;

    auto it = map->GetCreatureBySpawnIdStore().find(dbGuid);
    if (it == map->GetCreatureBySpawnIdStore().end())
        return nullptr;

    Creature* channeler = it->second;
    if (!channeler->IsAlive())
        return nullptr;

    return channeler;
}

// Sorted by GUID so every warlock indexes the same Burning Abyssal.
GuidVector FindBurningAbyssalGuids(Player* bot)
{
    GuidVector guids = FindCreatureGuidsAround(
        bot, MAGTHERIDON_SPAWN_POSITION, MAG_ROOM_SEARCH_RADIUS,
        { Id(MagNpcs::NPC_BURNING_ABYSSAL) });

    std::sort(guids.begin(), guids.end());
    return guids;
}

std::vector<Unit*> GetBurningAbyssals(Player* bot)
{
    GuidVector const& guids = GetInstanceObjectList(
        MagState(bot->GetInstanceId()).burningAbyssals, MAG_CACHE_INTERVAL_MS, bot,
        FindBurningAbyssalGuids);

    std::vector<Unit*> abyssals;
    abyssals.reserve(guids.size());
    for (ObjectGuid const guid : guids)
    {
        Creature* abyssal = ObjectAccessor::GetCreature(*bot, guid);
        if (abyssal && abyssal->IsAlive())
            abyssals.push_back(abyssal);
    }

    return abyssals;
}

bool IsMagtheridonActive(Unit* magtheridon)
{
    return magtheridon && !magtheridon->HasAura(Id(MagSpells::SPELL_SHADOW_CAGE));
}

bool IsAnyChannelerAlive(Player* bot)
{
    for (uint32 const dbGuid : { SOUTH_CHANNELER_DB_GUID, WEST_CHANNELER_DB_GUID,
        EAST_CHANNELER_DB_GUID, NORTHWEST_CHANNELER_DB_GUID, NORTHEAST_CHANNELER_DB_GUID })
    {
        if (GetChanneler(bot, dbGuid))
            return true;
    }

    return false;
}

// Magtheridon is released when the last Channeler dies, but he stays caged and unselectable for 3s.
bool IsMagtheridonReleasePending(Player* bot, Unit* magtheridon)
{
    return magtheridon && !IsMagtheridonActive(magtheridon) && !IsAnyChannelerAlive(bot);
}

bool IsMagtheridonDpsHoldActive(Player* bot, Unit* magtheridon)
{
    if (!IsMagtheridonActive(magtheridon) || PlayerbotAI::IsMainTank(bot))
        return false;

    std::optional<uint32> const& holdStartMs =
        MagState(magtheridon->GetInstanceId()).magDpsHoldStartMs;
    return !holdStartMs || getMSTimeDiff(*holdStartMs, getMSTime()) <= MAG_DPS_HOLD_MS;
}

// Send pets to their owner's target, but not to Magtheridon during the DPS hold. Pets can otherwise
// get stuck attacking Burning Abyssals.
Unit* GetMagtheridonPetTarget(PlayerbotAI* botAI, Creature* pet)
{
    if (!pet)
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !pet->IsValidAttackTarget(target))
        return nullptr;

    Player* bot = botAI->GetBot();
    Unit* magtheridon = GetMagtheridon(bot);
    if (target == magtheridon && IsMagtheridonDpsHoldActive(bot, magtheridon))
        return nullptr;

    return target;
}

bool IsCubeClicker(Player* bot)
{
    return MagState(bot->GetInstanceId()).botToCubeAssignments.contains(bot->GetGUID());
}

bool IsBlastNovaCasting(Unit* magtheridon)
{
    return magtheridon && magtheridon->FindCurrentSpellBySpellId(Id(MagSpells::SPELL_BLAST_NOVA));
}

bool IsBlastNovaInterimOver(uint32 instanceId)
{
    MagInstanceState const& state = MagState(instanceId);
    if (!state.blastNovaStartMs)
        return false;

    uint32 const elapsedMs = getMSTimeDiff(*state.blastNovaStartMs, getMSTime());
    return elapsedMs >= BLAST_NOVA_INTERIM_MS + state.blastNovaDelayMs;
}

bool IsCeilingCollapsed(Player* bot)
{
    return MagState(bot->GetInstanceId()).ceilingCollapseApplied;
}

std::vector<Position> FindDebrisPositions(Player* bot)
{
    return GetDynamicObjectPositions(
        bot, DEBRIS_SEARCH_RADIUS, Id(MagSpells::SPELL_DEBRIS_VISUAL));
}

bool GetActiveDebrisPosition(PlayerbotAI* botAI, Position& debris)
{
    std::vector<Position> const& debrisPositions = botAI->GetAiObjectContext()
        ->GetValue<std::vector<Position>>("mag debris positions")->RefGet();
    if (debrisPositions.empty())
        return false;

    debris = debrisPositions.front();
    return true;
}

bool IsPositionInActiveDebris(PlayerbotAI* botAI, float x, float y, float radius)
{
    Position debris;
    return GetActiveDebrisPosition(botAI, debris) && debris.GetExactDist2d(x, y) <= radius;
}

std::vector<GameObject*> GetActiveConflagrations(PlayerbotAI* botAI)
{
    std::vector<GameObject*> blazes;
    auto const& gameObjects =
        botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest game objects")->RefGet();
    for (auto const& goGuid : gameObjects)
    {
        GameObject* go = botAI->GetGameObject(goGuid);
        if (!go || !go->isSpawned() || go->GetEntry() != Id(MagObjects::GO_BLAZE))
            continue;

        blazes.push_back(go);
    }

    return blazes;
}

bool IsPositionInConflagration(std::vector<GameObject*> const& blazes, float x, float y)
{
    for (GameObject* blaze : blazes)
    {
        if (blaze->GetDistance2d(x, y) < CONFLAGRATION_HAZARD_RADIUS)
            return true;
    }

    return false;
}

bool IsPositionInActiveConflagration(PlayerbotAI* botAI, float x, float y)
{
    return IsPositionInConflagration(GetActiveConflagrations(botAI), x, y);
}

// Shared encounter state

MagInstanceState& MagState(uint32 instanceId)
{
    std::lock_guard lock(magStateMutex);
    return magStates[instanceId];
}

bool MagResetInstance(uint32 instanceId)
{
    std::lock_guard lock(magStateMutex);
    auto it = magStates.find(instanceId);
    if (it == magStates.end())
        return false;

    MagInstanceState const& state = it->second;
    bool const wasSet = state.magDpsHoldStartMs || state.blastNovaStartMs ||
        state.blastNovaDelayMs || state.wasCastingBlastNova || state.ceilingCollapseApplied ||
        !state.botToCubeAssignments.empty();

    magStates.erase(it);
    return wasSet;
}

}
