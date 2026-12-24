/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesCommon.h"

#include "Creature.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"

#include <list>

namespace OsDrakes
{
uint32 DrakeDataId(SoloDrake drake)
{
    switch (drake)
    {
        case SoloDrake::Tenebron:
            return OS_DATA_TENEBRON;
        case SoloDrake::Shadron:
            return OS_DATA_SHADRON;
        default:
            return OS_DATA_VESPERON;
    }
}

uint32 DrakeEntry(SoloDrake drake)
{
    switch (drake)
    {
        case SoloDrake::Tenebron:
            return NpcId::Tenebron;
        case SoloDrake::Shadron:
            return NpcId::Shadron;
        default:
            return NpcId::Vesperon;
    }
}

uint32 DiscipleEntry(SoloDrake drake)
{
    switch (drake)
    {
        case SoloDrake::Shadron:
            return NpcId::DiscipleOfShadron;
        case SoloDrake::Vesperon:
            return NpcId::DiscipleOfVesperon;
        default:
            return 0;
    }
}

bool SoloDrakeFightLive(Player* bot, SoloDrake drake)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    return instance && instance->GetBossState(DrakeDataId(drake)) == IN_PROGRESS;
}

Creature* GetSoloDrake(Player* bot, SoloDrake drake)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;

    Creature* unit = bot->GetMap()->GetCreature(instance->GetGuidData(DrakeDataId(drake)));
    if (!unit || !unit->IsAlive() || !bot->InSamePhase(unit) || !bot->IsWithinDist(unit, DRAKE_FIGHT_RADIUS))
        return nullptr;

    return unit;
}

Creature* SoloDrakeAnyPhase(Player* bot, SoloDrake drake)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;

    Creature* unit = bot->GetMap()->GetCreature(instance->GetGuidData(DrakeDataId(drake)));
    return unit && unit->IsAlive() ? unit : nullptr;
}

Unit* FindNearDrakeUnit(Player* bot, std::vector<uint32> const& entries, float radius, bool requireSelectable)
{
    if (!bot)
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, entries, radius);

    Unit* nearest = nullptr;
    float best = 0.0f;
    for (Creature* creature : found)
    {
        if (!creature || !creature->IsAlive())
            continue;

        if (requireSelectable && creature->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        float const dist = bot->GetExactDist2d(creature);
        if (!nearest || dist < best)
        {
            nearest = creature;
            best = dist;
        }
    }
    return nearest;
}
}
