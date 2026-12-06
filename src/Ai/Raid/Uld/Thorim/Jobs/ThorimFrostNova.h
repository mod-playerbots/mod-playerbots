/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMFROSTNOVA_H
#define PLAYERBOTS_ULDTHORIMFROSTNOVA_H

#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
struct ThorimEncounterState;

void ScanThorimSifLanding(ThorimEncounterState& state, Player* bot);
void ThorimTickFrostNovaCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI);

bool ThorimFrostNovaPending(Player* bot);
bool ThorimFrostNovaStepping(Player* bot);
bool ThorimFrostNovaStepShort(Player* bot, Position const& spot);
bool ThorimFrostNovaStep(PlayerbotAI* botAI, Player* bot, Unit* boss, Position& spot);
}

#endif
