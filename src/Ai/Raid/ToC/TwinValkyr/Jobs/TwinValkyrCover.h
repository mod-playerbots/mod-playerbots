/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRCOVER_H
#define PLAYERBOTS_TOCTWINVALKYRCOVER_H

class Player;
class PlayerbotAI;

namespace ToCTwinValkyr
{
struct TwinValkyrState;

void UpdateOrbCover(TwinValkyrState& state, Player* bot);
char const* TwinOrbCoverSpell(PlayerbotAI* botAI);
bool TwinValkyrOrbCoverHeld(PlayerbotAI* botAI);
}

#endif
