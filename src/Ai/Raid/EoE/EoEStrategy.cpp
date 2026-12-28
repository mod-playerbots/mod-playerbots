/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EoEStrategy.h"
#include "EncounterHelpers.h"
#include "EoEDefinitions.h"
#include "RaidBurstWindow.h"

void RaidEoEStrategy::OnTick()
{
    EncounterHelpers::TrackTankHold(botAI);
    EoEMalygosDefinition().OnTick(botAI);
}

void RaidEoEStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    EoEMalygosDefinition().AddTriggerNodes(triggers);
}

void RaidEoEStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RaidTankHoldMultiplier(botAI));
    EoEMalygosDefinition().AddMultipliers(botAI, multipliers);
}
