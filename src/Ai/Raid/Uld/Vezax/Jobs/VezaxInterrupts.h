/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXINTERRUPTS_H
#define PLAYERBOTS_ULDVEZAXINTERRUPTS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldVezax
{
char const* VezaxReadyInterrupt(Player* bot, Unit* target);
bool VezaxIsSearingFlamesInterrupter(Player* bot, Unit* boss);

bool IsVezaxSearingFlamesInterruptDue(PlayerbotAI* botAI, Player* bot);
}

#endif
