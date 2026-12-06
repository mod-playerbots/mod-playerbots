/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXMARK_H
#define PLAYERBOTS_ULDVEZAXMARK_H

#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldVezax
{
bool TryGetVezaxMarkSpot(Player* bot, Position& position);
Unit* GetVezaxMarkedAlly(Player* bot);
bool TryGetVezaxMarkBreakSpot(Player* bot, Unit* marked, Position& spot);

bool IsVezaxMarkOfTheFacelessDue(PlayerbotAI* botAI, Player* bot);
bool IsVezaxMarkBreakDue(PlayerbotAI* botAI, Player* bot);
}

#endif
