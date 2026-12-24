/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISHEALING_H
#define PLAYERBOTS_ULDIGNISHEALING_H

class Player;
class PlayerbotAI;

namespace UldIgnis
{
Player* GetIgnisSlagPotVictim(PlayerbotAI* botAI);
bool IsIgnisSlagPotVictim(Player* bot);

bool IsIgnisSlagPotHealDue(PlayerbotAI* botAI, Player* bot);
}

#endif
