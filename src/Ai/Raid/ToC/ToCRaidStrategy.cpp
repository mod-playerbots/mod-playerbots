/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCRaidStrategy.h"
#include "EncounterHelpers.h"
#include "RaidBurstWindow.h"
#include "RaidDirectTargeting.h"
#include "ToCData.h"
#include "ToCDefinitions.h"
#include "FactionChampions.h"
#include "ToCSharedMultipliers.h"
#include "ToCRaidWide.h"

void RaidTrialOfTheCrusaderStrategy::OnTick()
{
    EncounterHelpers::TrackTankHold(botAI);

    for (EncounterDefinition const* encounter : ToCEncounterDefinitions())
        encounter->OnTick(botAI);

    TrialOfTheCrusaderHelpers::FactionChampionsTakePullRequest(botAI);
    TrialOfTheCrusaderHelpers::UpdateToCStagingPark(botAI);

    if (_legacyRtiChecked)
        return;

    _legacyRtiChecked = true;
    RaidRestoreLegacyRti(botAI, TrialOfTheCrusaderHelpers::TRIAL_OF_THE_CRUSADER_MAP_ID);
}

void RaidTrialOfTheCrusaderStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    for (EncounterDefinition const* encounter : ToCEncounterDefinitions())
        encounter->AddTriggerNodes(triggers);

    triggers.push_back(new TriggerNode("pull", {
        NextAction("faction champions chain request", ACTION_RAID + 4.7f) }));
}

void RaidTrialOfTheCrusaderStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RaidTankHoldMultiplier(botAI));

    for (EncounterDefinition const* encounter : ToCEncounterDefinitions())
        encounter->AddMultipliers(botAI, multipliers);

    multipliers.push_back(new RaidBurstWindowMultiplier(botAI, "toc burst window", &ToCLiveBurstWindow));
}
