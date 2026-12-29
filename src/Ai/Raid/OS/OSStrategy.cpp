/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSStrategy.h"

#include "EncounterHelpers.h"
#include "OSDefinitions.h"
#include "OSSeams.h"
#include "RaidBurstWindow.h"
#include "Sartharion.h"
#include "Strategy.h"

void RaidOsStrategy::AppendTargetExclusions(GuidSet& exclusions, TargetValueExclusionType type)
{
    ObsidianSanctum::AppendSartharionTargetExclusions(botAI, exclusions, type);
}

void RaidOsStrategy::OnTick()
{
    EncounterHelpers::TrackTankHold(botAI);

    for (EncounterDefinition const* encounter : OsEncounterDefinitions())
        encounter->OnTick(botAI);
}

void RaidOsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    for (EncounterDefinition const* encounter : OsEncounterDefinitions())
        encounter->AddTriggerNodes(triggers);
}

// don't reorder: the engine stops at the first multiplier that zeroes an action
void RaidOsStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RaidTankHoldMultiplier(botAI));

    for (EncounterDefinition const* encounter : OsEncounterDefinitions())
        encounter->AddMultipliers(botAI, multipliers);

    multipliers.push_back(
        new RaidBurstWindowMultiplier(botAI, "os burst window", &ObsidianSanctum::OsLiveBurstWindow));
}
