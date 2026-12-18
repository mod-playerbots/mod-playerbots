/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VoAStrategy.h"
#include "Action.h"
#include "AiObjectContext.h"
#include "Playerbots.h"
#include "Strategy.h"
#include "Trigger.h"
#include "VoATriggers.h"
#include "vector"

void RaidVoAStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    //
    // Emalon the Storm Watcher
    //
    triggers.push_back(new TriggerNode(
        "emalon lighting nova trigger",
        { NextAction("emalon lighting nova action", ACTION_RAID + 1) }));

    triggers.push_back(new TriggerNode(
        "emalon mark boss trigger",
        { NextAction("emalon mark boss action", ACTION_RAID) }));

    triggers.push_back(new TriggerNode(
        "emalon overcharge trigger",
        { NextAction("emalon overcharge action", ACTION_RAID) }));

    triggers.push_back(new TriggerNode(
        "emalon fall from floor trigger",
        { NextAction("emalon fall from floor action", ACTION_RAID) }));

    triggers.push_back(new TriggerNode(
        "emalon nature resistance trigger",
        { NextAction("emalon nature resistance action", ACTION_RAID) }));

    //
    // Koralon the Flame Watcher
    //

    triggers.push_back(new TriggerNode(
        "koralon fire resistance trigger",
        { NextAction("koralon fire resistance action", ACTION_RAID) }));

    triggers.push_back(new TriggerNode(
        "voa toravon frozen orb",
        { NextAction("voa toravon frozen orb action", ACTION_RAID + 2) }));

    triggers.push_back(new TriggerNode(
        "voa toravon tank swap",
        { NextAction("taunt spell", ACTION_EMERGENCY) }));
}

void RaidVoAStrategy::AppendTargetExclusions(GuidSet& exclusions, TargetValueExclusionType type)
{
    if (type != TargetValueExclusionType::TankTarget)
        return;

    if (botAI->GetBot()->GetMapId() != 624)
        return;

    AiObjectContext* context = botAI->GetAiObjectContext();

    Unit* boss = context->GetValue<Unit*>("find target", "toravon the ice watcher")->Get();
    if (!boss || !boss->IsAlive() || !boss->IsInCombat())
        return;

    for (ObjectGuid const guid : context->GetValue<GuidVector>("nearest hostile npcs")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        uint32 entry = unit->GetEntry();
        if (entry == NPC_FROZEN_ORB_10 || entry == NPC_FROZEN_ORB_25)
            exclusions.insert(guid);
    }
}
