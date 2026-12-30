/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OSDEFINITIONS_H
#define PLAYERBOTS_OSDEFINITIONS_H

#include "RaidEncounter.h"
#include <vector>

EncounterDefinition const& OsSartharionDefinition();
EncounterDefinition const& OsDrakesTenebronDefinition();
EncounterDefinition const& OsDrakesShadronDefinition();
EncounterDefinition const& OsDrakesVesperonDefinition();
EncounterDefinition const& OsRaidWideDefinition();

inline std::vector<EncounterDefinition const*> const& OsEncounterDefinitions()
{
    static std::vector<EncounterDefinition const*> const definitions = {
        &OsSartharionDefinition(), &OsDrakesTenebronDefinition(), &OsDrakesShadronDefinition(),
        &OsDrakesVesperonDefinition(), &OsRaidWideDefinition(),
    };
    return definitions;
}

#endif
