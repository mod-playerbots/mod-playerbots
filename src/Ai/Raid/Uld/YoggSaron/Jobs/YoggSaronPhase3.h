/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPHASE3_H
#define PLAYERBOTS_YOGGSARONPHASE3_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
Position const& YoggSaronPhaseThreeSpot(Player* bot);
bool YoggSaronStationReaches(Player* bot, Position const& spot, Unit* target);
bool YoggSaronBesideDealer(Player* bot);
bool YoggSaronPhase3UnderBurnLine(Player* bot);
bool YoggSaronPhase3Burn(Player* bot);
bool YoggSaronPhase3LustWanted(Player* bot);

bool SanityDue(Player* bot);
bool WalkToSanityWell(YoggSaronWalker& legs, Player* bot);
bool Phase3StationDue(Player* bot);
bool WalkToPhase3Station(YoggSaronWalker& legs, Player* bot);
bool Phase3LustDue(Player* bot);
bool BrainLustDue(Player* bot);
bool CastLust(Player* bot);
bool YoggDotDue(Player* bot);
bool CastYoggDot(Player* bot);
bool MortalStrikeDue(Player* bot);
bool StrikeMortally(Player* bot);
}

#endif
