/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONSTATE_H
#define _PLAYERBOT_SARTHARIONSTATE_H

#include "ObjectGuid.h"
#include "SartharionCommon.h"

#include <unordered_map>

class Player;
class PlayerbotAI;

namespace OsSartharion
{
struct SartharionEncounterState
{
    uint32 fightStartMs = 0;
    uint32 refreshedMs = 0;

    bool mainTankDragged = false;
    uint32 mainTankDragArrivedMs = 0;
    uint32 mainTankDragStartedMs = 0;

    bool burstWindowOpen = false;
    bool tormentWaveReached = false;

    bool loneOffTank = false;
    bool drakesGone = false;

    bool portalSquadElected = false;
    GuidUnorderedSet portalSquad;
    GuidUnorderedSet platformDealer;

    bool tenebronWait = false;
    bool tenebronWaitOver = false;
    uint32 tenebronWaitStartMs = 0;

    bool giftUp = false;
    bool shadronTripDone = false;
    bool squadShort = false;
    GuidUnorderedSet realmRetreat;

    bool tormentUp = false;
    bool vesperonTripDone = false;
    bool finishShadron = false;

    GuidUnorderedSet threatBrake;

    ObjectGuid offTankDrake;
    bool offTankChase = false;
    uint32 offTankChaseFlipMs = 0;

    uint32 waveSummonedMs = 0;
    TsunamiWave waveSide = TsunamiWave::None;

    bool offTankWarned = false;

    std::unordered_map<ObjectGuid, uint32> shiftedMs;
};

SartharionEncounterState const* SartharionStateOf(Player* bot);
bool LoneOffTankRaid(Player* bot);
bool LeftRealmRecently(Player* bot);
bool DrakesGone(Player* bot);
bool SquadWaitsForTenebron(Player* bot);
bool ShadronTripDone(Player* bot);
bool SquadShort(Player* bot);
bool SquadFinishesShadron(Player* bot);

void TickSartharion(PlayerbotAI* botAI);

void SartharionNoteDragStarted(Player* bot, uint32 startedMs);
void SartharionNoteDragArrived(Player* bot, uint32 arrivedMs);
void SartharionNoteDragDone(Player* bot);

void ResetSartharionEncounter(PlayerbotAI* botAI);
}

#endif
