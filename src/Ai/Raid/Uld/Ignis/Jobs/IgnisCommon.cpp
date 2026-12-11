/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisCommon.h"

#include "CellImpl.h"
#include "Creature.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "InstanceScript.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "UldEncounterGate.h"
#include "Unit.h"

namespace UldIgnis
{
const Position ULDUAR_IGNIS_BOSS_ANCHOR = Position(587.5f, 277.8f, 360.8f);
const Position ULDUAR_IGNIS_WATER_POOL_WEST = Position(526.771f, 277.796f, 360.802f);
const Position ULDUAR_IGNIS_WATER_POOL_EAST = Position(646.771f, 277.796f, 360.802f);

static bool IgnisPassesSearchCheck(Player* bot, Creature const* ignis)
{
    return ignis->InSamePhase(bot->GetPhaseMask()) && ignis->GetEntry() == NPC_IGNIS && ignis->IsAlive() &&
           bot->IsWithinDist(ignis, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS) && bot->InSamePhase(ignis);
}

Unit* GetIgnisIf(PlayerbotAI* botAI, bool (*wanted)(Creature const*))
{
    Player* bot = botAI->GetBot();

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
    {
        Creature* ignis = bot->FindNearestCreature(NPC_IGNIS, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS, true);
        return ignis && wanted(ignis) ? ignis : nullptr;
    }

    Creature* tracked = instance->GetCreature(ULD_BOSS_IGNIS);
    if (!tracked || !wanted(tracked) || !IgnisPassesSearchCheck(bot, tracked))
        return nullptr;

    return tracked;
}

Unit* GetIgnis(PlayerbotAI* botAI)
{
    return GetIgnisIf(botAI, [](Creature const*) { return true; });
}

Unit* GetEngagedIgnis(PlayerbotAI* botAI)
{
    return GetIgnisIf(botAI, [](Creature const* ignis) { return ignis->IsInCombat(); });
}

bool IsIgnisEngaged(PlayerbotAI* botAI) { return GetEngagedIgnis(botAI) != nullptr; }

void CollectIgnisRoomCreatures(WorldObject const* from, uint32 entry, std::vector<Creature*>& out)
{
    constexpr size_t expectedMatches = 32;
    out.reserve(expectedMatches);

    Acore::AllCreaturesOfEntryInRange check(from, entry, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS);
    Acore::CreatureListSearcher<Acore::AllCreaturesOfEntryInRange> searcher(from, out, check);
    Cell::VisitObjects(from, searcher, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS);
}

bool IsIgnisConstructActivated(Unit const* construct)
{
    if (!construct || !construct->IsAlive() || construct->GetEntry() != NPC_IGNIS_IRON_CONSTRUCT)
        return false;

    return !construct->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
           !construct->HasAura(SPELL_IGNIS_CONSTRUCT_INACTIVE);
}

bool IsIgnisConstructMolten(Unit const* construct)
{
    return construct && construct->HasAura(SPELL_IGNIS_MOLTEN);
}

bool IsIgnisConstructBrittle(Unit const* construct)
{
    return construct && (construct->HasAura(SPELL_IGNIS_BRITTLE_10) || construct->HasAura(SPELL_IGNIS_BRITTLE_25));
}

Unit* GetNearestIgnisConstructMatching(WorldObject const* from,
                                       std::function<bool(Unit const*)> const& predicate)
{
    if (!from)
        return nullptr;

    std::vector<Creature*> constructs;
    CollectIgnisRoomCreatures(from, NPC_IGNIS_IRON_CONSTRUCT, constructs);

    Unit* best = nullptr;
    float bestDistance = ULDUAR_IGNIS_ROOM_SEARCH_RADIUS;

    for (Creature* construct : constructs)
    {
        if (!IsIgnisConstructActivated(construct) || !predicate(construct))
            continue;

        float const distance = from->GetExactDist2d(construct);
        if (distance > bestDistance)
            continue;

        best = construct;
        bestDistance = distance;
    }

    return best;
}

Position const& GetIgnisNearestWaterPool(WorldObject const* from)
{
    if (!from)
        return ULDUAR_IGNIS_WATER_POOL_WEST;

    return from->GetExactDist2d(&ULDUAR_IGNIS_WATER_POOL_EAST) <
                   from->GetExactDist2d(&ULDUAR_IGNIS_WATER_POOL_WEST)
               ? ULDUAR_IGNIS_WATER_POOL_EAST
               : ULDUAR_IGNIS_WATER_POOL_WEST;
}
}
