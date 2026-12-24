/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaSpores.h"

#include "Creature.h"
#include "FreyaHazards.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

#include <limits>
#include <list>
#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
Unit* GetFreyaConservatorSpore(Unit* conservator)
{
    if (!conservator || !conservator->IsAlive())
        return nullptr;

    std::list<Creature*> found;
    conservator->GetCreatureListWithEntryInGrid(found, NPC_HEALTHY_SPORE, ULDUAR_FREYA_SPORE_SEARCH_RADIUS);

    Creature* best = nullptr;
    float bestDist = 0.0f;
    for (Creature* spore : found)
    {
        if (!spore || !spore->IsAlive())
            continue;

        float const dist = spore->GetExactDist2d(conservator);
        if (!best || dist < bestDist)
        {
            best = spore;
            bestDist = dist;
        }
    }

    return best;
}

std::vector<Unit*> GetFreyaSpores(PlayerbotAI* botAI)
{
    std::vector<Unit*> spores;
    for (ObjectGuid const& guid : GetFreyaScan(botAI).Stalkers())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && unit->GetEntry() == NPC_HEALTHY_SPORE)
            spores.push_back(unit);
    }

    return spores;
}

Unit* GetFreyaTargetSpore(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    if (PlayerbotAI::IsMelee(bot))
        if (Unit* parked = GetFreyaConservatorSpore(GetFreyaScanUnitByEntry(botAI, NPC_ANCIENT_CONSERVATOR)))
            return parked;

    std::vector<Position> const beams = GetFreyaSunBeamPositions(botAI, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS);
    auto const pooled = [&beams](Unit* spore)
    {
        for (Position const& beam : beams)
            if (spore->GetExactDist2d(beam.GetPositionX(), beam.GetPositionY()) < ULDUAR_FREYA_SPORE_RADIUS)
                return true;

        return false;
    };

    Unit* nearest = nullptr;
    Unit* clean = nullptr;
    Unit* roomy = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    float cleanDistance = std::numeric_limits<float>::max();
    float roomyDistance = std::numeric_limits<float>::max();
    for (Unit* spore : GetFreyaSpores(botAI))
    {
        float const distance = bot->GetDistance2d(spore);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = spore;
        }

        if (pooled(spore))
            continue;

        if (distance < cleanDistance)
        {
            cleanDistance = distance;
            clean = spore;
        }

        if (distance < roomyDistance &&
            CountFreyaRaidNear(botAI, spore->GetPosition(), ULDUAR_FREYA_SPORE_RADIUS, bot) <
                ULDUAR_FREYA_SPORE_CROWD)
        {
            roomyDistance = distance;
            roomy = spore;
        }
    }

    if (roomy)
        return roomy;

    return clean ? clean : nearest;
}

Unit* GetFreyaNaturesFuryShelter(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Unit* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    for (Unit* spore : GetFreyaSpores(botAI))
    {
        if (CountFreyaRaidNear(botAI, spore->GetPosition(), ULDUAR_FREYA_NATURES_FURY_RADIUS, bot))
            continue;

        float const distance = bot->GetDistance2d(spore);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = spore;
        }
    }

    return best;
}

std::vector<Position> GetFreyaAlliesNear(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    std::vector<Position> allies;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
            continue;

        if (bot->GetExactDist2d(member) < radius)
            allies.push_back(member->GetPosition());
    }

    return allies;
}

bool IsFreyaHealingSporeDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    if (bot->HasAura(SPELL_POTENT_PHEROMONES))
        return false;

    if (!GetFreyaScanUnitByEntry(botAI, NPC_ANCIENT_CONSERVATOR))
        return false;

    Unit* spore = GetFreyaTargetSpore(botAI);
    if (!spore)
        return false;

    return bot->GetExactDist2d(spore) > ULDUAR_FREYA_SPORE_RADIUS - 1.0f;
}

bool IsFreyaNaturesFuryBailDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    if (!bot->HasAura(SPELL_NATURES_FURY_10) && !bot->HasAura(SPELL_NATURES_FURY_25))
        return false;

    return CountFreyaRaidNear(botAI, bot->GetPosition(), ULDUAR_FREYA_NATURES_FURY_RADIUS, bot) > 0;
}
}
