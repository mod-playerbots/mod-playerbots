/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALETANKS_H
#define PLAYERBOTS_ULDRAZORSCALETANKS_H

class Player;
class PlayerbotAI;

namespace UldRazorscale
{
bool IsRazorscaleFuseArmorSwapDue(PlayerbotAI* botAI, Player* bot);

bool IsRazorscaleFuseArmorSwapUseful(Player* bot);
}

#endif
