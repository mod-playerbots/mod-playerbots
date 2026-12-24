/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronWalk.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

namespace UldYoggSaron
{
bool YoggSaronWalkMakingProgress(PlayerbotAI* botAI, char const* node, Position const& destination)
{
    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();
    float const distance = bot->GetExactDist(destination);

    bool giveUp = false;
    std::vector<YoggSaronWalkLatch>& latches = Mine(bot).walks[node];

    YoggSaronWalkLatch* latch = nullptr;
    for (YoggSaronWalkLatch& candidate : latches)
    {
        if (candidate.destination.GetExactDist(destination) < 1.0f)
        {
            latch = &candidate;
            break;
        }
    }

    if (!latch)
    {
        latches.push_back(YoggSaronWalkLatch{destination, distance, now, now});
        latch = &latches.back();
    }

    bool const fresh = getMSTimeDiff(latch->lastAskedMs, now) >= ULDUAR_YOGG_SARON_WALK_GIVE_UP_MS;
    bool const arrived = distance <= ULDUAR_YOGG_SARON_WALK_ARRIVED_RADIUS;
    latch->lastAskedMs = now;

    if (latch->gaveUpMs && getMSTimeDiff(latch->gaveUpMs, now) >= ULDUAR_YOGG_SARON_WALK_RETRY_MS)
    {
        latch->gaveUpMs = 0;
        latch->bestDistance = distance;
        latch->lastProgressMs = now;
    }

    if (latch->gaveUpMs)
    {
        giveUp = true;
    }
    else if (fresh || arrived || distance < latch->bestDistance)
    {
        latch->bestDistance = distance;
        latch->lastProgressMs = now;
    }
    else if (getMSTimeDiff(latch->lastProgressMs, now) >= ULDUAR_YOGG_SARON_WALK_GIVE_UP_MS)
    {
        latch->gaveUpMs = now;
        giveUp = true;
    }

    return !giveUp;
}

bool YoggSaronWalkGaveUp(Player* bot, char const* node, Position const& destination)
{
    YoggSaronMine const* mine = MineOf(bot);
    if (!mine)
        return false;

    auto const walks = mine->walks.find(node);
    return walks != mine->walks.end() &&
           std::any_of(walks->second.begin(), walks->second.end(), [&destination](YoggSaronWalkLatch const& latch)
                       { return latch.gaveUpMs && latch.destination.GetExactDist(destination) < 1.0f; });
}

void YoggSaronReleaseStalledWalk(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (bot->isMoving() || !last.msTime ||
        getMSTimeDiff(last.msTime, getMSTime()) <= ULDUAR_YOGG_SARON_WALK_STALL_MS)
        return;

    last.clear();
}
}
