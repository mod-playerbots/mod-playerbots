/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MagStrategy.h"
#include "EncounterHelpers.h"
#include "MagHelpers.h"
#include "MagMultipliers.h"
#include "Playerbots.h"

using namespace MagHelpers;
using namespace EncounterHelpers;

void RaidMagtheridonStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("magtheridon no encounter in progress",
        { NextAction("magtheridon reset encounter states", ACTION_EMERGENCY + 10) }));

    triggers.push_back(new TriggerNode("magtheridon main tank should tank channelers",
        { NextAction("magtheridon main tank attack first three channelers", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("magtheridon assist tanks should tank channelers",
        { NextAction("magtheridon assist tanks attack last two channelers", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("magtheridon hunter should misdirect channelers",
        { NextAction("magtheridon misdirect channelers to main tank", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("magtheridon should focus attacks on channelers",
        { NextAction("magtheridon attack and mark channelers", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode("magtheridon dps hold is active",
        { NextAction("magtheridon select target for hold", ACTION_RAID) }));

    triggers.push_back(new TriggerNode("magtheridon burning abyssal spawned",
        { NextAction("magtheridon warlock cc burning abyssal", ACTION_RAID + 3) }));

    triggers.push_back(new TriggerNode("magtheridon pet should switch target",
        { NextAction("magtheridon command pet target", ACTION_RAID + 4) }));

    triggers.push_back(new TriggerNode("magtheridon should be tanked",
        { NextAction("magtheridon main tank position boss", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("magtheridon ranged should spread",
        { NextAction("magtheridon spread ranged", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode("magtheridon standing in debris",
        { NextAction("magtheridon move out of debris", ACTION_EMERGENCY + 7) }));

    triggers.push_back(new TriggerNode("magtheridon incoming blast nova",
        { NextAction("magtheridon use manticron cube", ACTION_EMERGENCY + 6) }));

    triggers.push_back(new TriggerNode("magtheridon should manage timers and assignments",
        { NextAction("magtheridon update timers and assignments", ACTION_EMERGENCY + 10) }));
}

void RaidMagtheridonStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MagtheridonDelayDpsCooldownsMultiplier(botAI));
    multipliers.push_back(new MagtheridonUseManticronCubeMultiplier(botAI));
    multipliers.push_back(new MagtheridonHoldDpsMultiplier(botAI));
    multipliers.push_back(new MagtheridonKeepInCombatBeforeReleaseMultiplier(botAI));
    multipliers.push_back(new MagtheridonControlTankActionsMultiplier(botAI));
    multipliers.push_back(new MagtheridonAvoidDebrisDangerMultiplier(botAI));
}

// Burning Abyssals are banished or feared, never killed, and they despawn after 60s.
void RaidMagtheridonStrategy::AppendTargetExclusions(
    GuidSet& exclusions, TargetValueExclusionType /*type*/)
{
    Player* bot = botAI->GetBot();
    if (!IsBossInProgress(bot, MAP_MAGTHERIDONS_LAIR, Id(MagBosses::DATA_MAGTHERIDON)))
        return;

    for (Unit* abyssal : GetBurningAbyssals(bot))
        exclusions.insert(abyssal->GetGUID());
}
