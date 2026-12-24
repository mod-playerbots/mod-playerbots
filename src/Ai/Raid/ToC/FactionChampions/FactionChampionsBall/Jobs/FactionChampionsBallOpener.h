/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLOPENER_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLOPENER_H

#include <vector>

#include "FactionChampionsBallState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdateOpener(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members);

Unit* FactionChampionsOpener(PlayerbotAI* botAI, uint32& spellId);
}

#endif
