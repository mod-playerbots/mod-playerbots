/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBRAIN_H
#define PLAYERBOTS_YOGGSARONBRAIN_H

#include "YoggSaronState.h"
#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
bool YoggSaronShouldLeaveBrainLevel(Player* bot);
bool YoggSaronLeavingBrainLevel(Player* bot);

uint32 YoggSaronInduceMadnessLeftMs(Player* bot);
bool YoggSaronInduceMadnessWithin(Player* bot, uint32 ms);

uint32 YoggSaronExitLeadMs(Player* bot);
bool YoggSaronExitHoldsCast(Player* bot, std::string const& spell);
bool YoggSaronExitPoisonHeld(Player* bot);

Position const& YoggSaronBrainSpot(Player* bot);
void ScanYoggSaronBrainSpotSight(YoggSaronEncounterState& state, Player* bot);

bool YoggSaronBrainHeld(Player* bot);
bool YoggSaronBrainDotHeld(Player* bot);
bool YoggSaronBrainHoldInForce(Player* bot);
void YoggSaronTickBrainHold(YoggSaronEncounterState& state, Player* bot);

bool OffBrainSpot(Player* bot);
bool WalkToBrainSpot(YoggSaronWalker& legs, Player* bot);
bool NitroToBrainDue(Player* bot);
bool NitroToBrain(Player* bot);
bool DashToBrainDue(Player* bot);
bool DashToBrain(Player* bot);
bool ChargeBrainDue(Player* bot);
bool ChargeBrain(Player* bot);
bool ExitDue(Player* bot);
bool TakeExitPortal(YoggSaronWalker& legs, Player* bot);
}

#endif
