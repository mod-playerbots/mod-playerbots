/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBRAIN_H
#define PLAYERBOTS_YOGGSARONBRAIN_H

#include <string>

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
bool YoggSaronShouldLeaveBrainLevel(PlayerbotAI* botAI);

bool YoggSaronLeavingBrainLevel(Player* bot);

uint32 YoggSaronInduceMadnessLeftMs(PlayerbotAI* botAI);

uint32 YoggSaronExitLeadMs(Player* bot);

bool YoggSaronExitHoldsCast(PlayerbotAI* botAI, std::string const& spell);
bool YoggSaronExitPoisonHeld(PlayerbotAI* botAI);

Position YoggSaronBrainSpot(Player* bot);
void ScanYoggSaronBrainSpotSight(YoggSaronEncounterState& state, Player* bot);

bool YoggSaronBrainHeld(PlayerbotAI* botAI);
bool YoggSaronBrainDotHeld(PlayerbotAI* botAI);

bool YoggSaronInduceMadnessWithin(PlayerbotAI* botAI, uint32 ms);
bool YoggSaronBrainHoldInForce(Player* bot);
void YoggSaronTickBrainHold(YoggSaronEncounterState& state, PlayerbotAI* botAI);
}

#endif
