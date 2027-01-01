/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMFROSTNOVA_H
#define PLAYERBOTS_ULDTHORIMFROSTNOVA_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;
void ScanThorimSifLanding(ThorimEncounterState& state, Player* bot);
void ThorimTickFrostNovaCastBreaks(ThorimEncounterState& state, Player* bot);
bool ThorimFrostNovaPending(Player* bot);
bool ThorimFrostNovaStepping(Player* bot);
bool ThorimFrostNovaStepShort(Player* bot, Position const& spot);
bool ThorimFrostNovaStep(Player* bot, Unit* boss, Position& spot);
bool ThorimFrostNovaWalkHeld(Player* bot, Position const& destination);
bool ThorimFrostNovaCastHeld(Player* bot);
}

#endif
