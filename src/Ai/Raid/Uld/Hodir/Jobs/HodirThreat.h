/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRTHREAT_H
#define PLAYERBOTS_ULDHODIRTHREAT_H

#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldHodir
{
float GetHodirThreatShare(Unit* hodir, Player* bot);

bool IsHodirThreatKeptOut(PlayerbotAI* botAI, Player* bot, Position const& spot);

bool IsHodirThreatStepOutDue(PlayerbotAI* botAI, Player* bot);
bool IsHodirThreatStepOutClear(PlayerbotAI* botAI, Player* bot, Position const& dest);
Position FindHodirThreatStepOut(PlayerbotAI* botAI, Player* bot);
}

#endif
