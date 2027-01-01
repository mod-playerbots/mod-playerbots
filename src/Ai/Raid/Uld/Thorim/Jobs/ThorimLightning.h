/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMLIGHTNING_H
#define PLAYERBOTS_ULDTHORIMLIGHTNING_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;
Unit* ThorimLitOrb(Player* bot);
Unit* ThorimChargedOrb(Player* bot);
void ScanThorimLitOrb(ThorimEncounterState& state, Player* bot);
void ScanThorimChargedOrb(ThorimEncounterState& state, Player* bot);
float ThorimConeReach(Player* bot, uint32 setOffMs);
bool ThorimWalkBeatsCone(Player* bot, Position const& spot, uint32 setOffMs);
void ThorimNoteChainLightning(ThorimEncounterState& state, Unit* boss);
bool ThorimChainWaitDue(ThorimEncounterState const& state, Unit* boss);
uint32 ThorimChainWaitSetOff(ThorimEncounterState const& state, Unit* boss);
bool ThorimChainLightningLandsWithin(ThorimEncounterState const& state, Unit* boss, uint32 withinMs);
RaidPersonalPick ThorimPersonalDefensive(Player* bot);
bool CastThorimPersonalDefensive(Player* bot);
}

#endif
