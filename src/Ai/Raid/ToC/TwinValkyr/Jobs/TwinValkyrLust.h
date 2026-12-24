/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRLUST_H
#define PLAYERBOTS_TOCTWINVALKYRLUST_H

class Player;
class PlayerbotAI;

namespace ToCTwinValkyr
{
bool TwinValkyrLustWindowOpen(PlayerbotAI* botAI);
bool TwinValkyrBurstHeld(PlayerbotAI* botAI);
bool TwinValkyrLustAtHand(Player* bot);
}

#endif
