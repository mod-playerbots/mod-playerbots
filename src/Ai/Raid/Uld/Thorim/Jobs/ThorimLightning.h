/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMLIGHTNING_H
#define PLAYERBOTS_ULDTHORIMLIGHTNING_H

#include "Position.h"
#include "RaidDefensive.h"
#include "ThorimState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
Unit* ThorimChargedThunderOrb(PlayerbotAI* botAI, uint32 markerSpell);
void ScanThorimOrb(ThorimEncounterState& state, Player* bot, uint32 markerSpell);
bool GetThorimLightningChargeHit(PlayerbotAI* botAI, RaidPredictedHit& hit);

float ThorimConeReach(Player* bot, uint32 setOffMs);
bool ThorimWalkBeatsCone(Player* bot, Position const& spot, uint32 setOffMs);
bool ThorimNoteChainLightning(ThorimEncounterState& state, Unit* boss);
bool ThorimChainWaitDue(ThorimEncounterState const& state, Unit* boss);
uint32 ThorimChainWaitSetOff(ThorimEncounterState const& state, Unit* boss);
bool ThorimChainLightningLandsWithin(ThorimEncounterState const& state, Unit* boss, uint32 withinMs);
}

#endif
