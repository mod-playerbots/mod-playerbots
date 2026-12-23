/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NewRpgOutdoorPvP.h"
#include "LastMovementValue.h"
#include "OutdoorPvP.h"
#include "OutdoorPvPMgr.h"
#include "Playerbots.h"

bool NewRpgOutdoorPvpAction::Execute(Event)
{
    if (!bot->IsPvP())
    {
        botAI->rpgInfo.ChangeToIdle();
        return false;
    }
    if (!bot->IsOutdoorPvPActive())
        return false;

    uint32 zoneId = bot->GetZoneId();
    OutdoorPvP* outdoorPvP = sOutdoorPvPMgr->GetOutdoorPvPToZoneId(zoneId);
    if (!outdoorPvP || zoneId == AREA_NAGRAND)
    {
        botAI->rpgInfo.ChangeToIdle();
        return false;
    }

    OutdoorPvP::OPvPCapturePointMap const& capturePointMap = outdoorPvP->GetCapturePoints();

    NewRpgInfo& info = botAI->rpgInfo;
    auto* dataPtr = std::get_if<NewRpgInfo::OutdoorPvP>(&info.data);
    if (!dataPtr)
        return false;
    auto& data = *dataPtr;
    // Re-resolve stored spawn ID from the capture point map each tick (avoids dangling pointers)
    OPvPCapturePoint* objective = nullptr;
    if (data.capturePointSpawnId && !capturePointMap.empty())
    {
        auto it = capturePointMap.find(data.capturePointSpawnId);
        if (it != capturePointMap.end())
        {
            OPvPCapturePoint* capturePoint = it->second;
            if (capturePoint && capturePoint->_capturePoint)
            {
                float threshold = capturePoint->GetMinValue();
                float slider = capturePoint->GetSlider();
                uint8 faction = bot->GetTeamId();
                LOG_DEBUG("playerbots", "[NEW RPG] Bot {} with faction {} is evaluating existing RPG objective {} with threshold {} and slider value {}", bot->GetName(), faction, capturePoint->_capturePoint->GetName(), threshold, slider);
                if ((faction == TEAM_HORDE && slider >= -threshold) ||
                    (faction == TEAM_ALLIANCE && slider <= threshold))
                    objective = capturePoint;
            }
        }
        if (!objective)
            data.capturePointSpawnId = 0;
    }

    if (!objective)
    {
        objective = SelectNewObjective(capturePointMap);
        if (!objective)
        {
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }
        data.capturePointSpawnId = objective->m_capturePointSpawnId;
        LOG_DEBUG("playerbots","[NEW RPG] Bot {} selected OutDoorPvP target capturePointSpawnId {}", bot->GetName(), data.capturePointSpawnId);
    }

    GameObject* objectiveGO = objective->_capturePoint;
    if (!objectiveGO)
        return false;

    if (objectiveGO->GetGoType() != GAMEOBJECT_TYPE_CAPTURE_POINT)
        return false;

    float radius = objectiveGO->GetGOInfo()->capturePoint.radius / 2.0f;
    if (!objectiveGO->IsWithinDistInMap(bot, radius))
        return MoveFarTo(WorldPosition(objectiveGO));

    return PatrolCapturePoint(objectiveGO, radius);
}

OPvPCapturePoint* NewRpgOutdoorPvpAction::SelectNewObjective(OutdoorPvP::OPvPCapturePointMap const& capturePointMap)
{
    OPvPCapturePoint* objective = nullptr;
    uint8 faction = bot->GetTeamId();
    std::vector<OPvPCapturePoint*> candidateObjectives;

    if (capturePointMap.empty())
    {
        botAI->rpgInfo.ChangeToIdle();
        return objective;
    }
    for (auto const& [guid, point] : capturePointMap)
    {
        GameObject* capturePointObject = point->_capturePoint;
        if (!capturePointObject)
            continue;

        float threshold = point->GetMinValue();
        float slider = point->GetSlider();
        if (faction == TEAM_HORDE && slider > -threshold)
            candidateObjectives.push_back(point);
        else if (faction == TEAM_ALLIANCE && slider < threshold)
            candidateObjectives.push_back(point);
    }
    if (candidateObjectives.empty())
    {
        LOG_DEBUG("playerbots", "[New RPG] Bot {} found no valid outdoor PVP objectives to capture", bot->GetName());
        botAI->rpgInfo.ChangeToIdle();
        return objective;
    }
    int randomIndex = urand(0, candidateObjectives.size() - 1);
    objective = candidateObjectives[randomIndex];
    return objective;
}

bool NewRpgOutdoorPvpAction::PatrolCapturePoint(GameObject* objectiveGO, float radius)
{
    if (AI_VALUE(LastMovement&, "last movement").IsHoldActive())
        return true;

    // Pause at random at the current spot before the bot selects a new patrol point. This is a
    // movement hold with NORMAL priority, not an AI delay. Combat movement stops it immediately.
    if (urand(0, 2) == 0)
    {
        SetNextMovementDelay(urand(3000, 6000), MovementPriority::MOVEMENT_NORMAL);
        return true;
    }

    float patrolRadius = radius * 0.8f;
    if (MoveRandomNear(patrolRadius, MovementPriority::MOVEMENT_NORMAL, objectiveGO))
        return true;

    // When the bot finds no patrol spot in this tick, pause. Do not try again at each tick.
    SetNextMovementDelay(urand(3000, 6000), MovementPriority::MOVEMENT_NORMAL);
    return true;
}
