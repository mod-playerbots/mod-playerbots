/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMCAMP_H
#define PLAYERBOTS_ULDTHORIMCAMP_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;

void UpdateThorimCamp(ThorimEncounterState& state, Player* bot);
void ThorimTickCampCastBreaks(ThorimEncounterState& state, Player* bot);
uint8 const* RangedSlotOf(Player* bot);
Position const& RangedSpot(uint8 slot);
Position ThorimRangedSpot(Player* bot, Unit* boss, uint8 slot);
bool ThorimCampWalkBridgesChain(Player* bot, uint8 slot, Position const& shelter);
bool ThorimCampSpotInLitCone(Player* bot, Position const& spot);
bool ThorimCampUnderLitOrb(Player* bot);
bool ThorimCampInLitCone(Player* bot);
bool ThorimCampWalkEntersLitCone(Player* bot, Position const& spot);
bool ThorimCampWaitingOnChain(Player* bot);
Spot ThorimCampBlizzardEscape(Player* bot);
}

#endif
