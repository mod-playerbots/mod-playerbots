/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONSTATE_H
#define _PLAYERBOT_SARTHARIONSTATE_H

#include "OSGeometry.h"
#include "ObjectGuid.h"
#include "RaidPredictiveHealing.h"
#include <unordered_map>
#include <unordered_set>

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
    bool lustWindowOpen = false;
    bool tormentWaveReached = false;

    bool loneOffTank = false;
    bool drakesGone = false;

    bool portalSquadElected = false;
    std::unordered_set<ObjectGuid> portalSquad;
    std::unordered_set<ObjectGuid> squadHealers;
    std::unordered_set<ObjectGuid> platformDealer;

    bool tenebronWait = false;
    bool tenebronWaitOver = false;
    uint32 tenebronWaitStartMs = 0;

    bool giftUp = false;
    bool shadronTripDone = false;
    bool squadShort = false;
    std::unordered_set<ObjectGuid> realmRetreat;

    bool tormentUp = false;
    bool vesperonTripDone = false;
    bool finishShadron = false;
    bool finishVesperon = false;

    std::unordered_set<ObjectGuid> threatBrake;
    std::unordered_set<ObjectGuid> pullHold;
    std::unordered_map<ObjectGuid, ObjectGuid> drakeBrake;
    std::unordered_set<ObjectGuid> drakeBrakeOver;

    ObjectGuid offTankDrake;
    bool offTankChase = false;
    uint32 offTankChaseFlipMs = 0;
    bool offTankHaul = false;

    uint32 waveSummonedMs = 0;
    ObsidianSanctum::Wave waveSide = ObsidianSanctum::Wave::None;

    bool offTankWarned = false;

    std::unordered_map<ObjectGuid, uint32> shiftedMs;
    std::unordered_map<ObjectGuid, uint32> looseBlazes;

    PredictiveHealing::Prediction prediction;
};

struct SartharionTactics
{
    ObsidianSanctum::Point shadronTankSpot;
    float healerLineX;
    float healerLineTolerance;
    float pullThreatFloor;
    float twoDrakesCooldownPct;
    float realmEnterPct;
    float realmEnterHealerPct;
};

SartharionEncounterState const& SartharionStateOf(Player* bot);
SartharionTactics const& SartharionTacticsOf(SartharionEncounterState const& state);
uint32 EncounterElapsedMs(Player* bot);
void Mark(std::unordered_set<ObjectGuid>& marked, Player* player, bool wanted);

void TickSartharion(PlayerbotAI* botAI);
void ResetSartharionEncounter(PlayerbotAI* botAI);

void SartharionNoteDrag(Player* bot, uint32 startedMs, uint32 arrivedMs);
void SartharionNoteDragDone(Player* bot);
void SartharionNoteHealAhead(Player* healer, PredictiveHealing::HealAhead const& plan);
void SartharionNoteSpikeHeal(Player* healer);
}

#endif
