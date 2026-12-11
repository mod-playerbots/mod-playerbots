/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXSURVIVAL_H
#define PLAYERBOTS_ULDVEZAXSURVIVAL_H

#include <string>

class Player;
class PlayerbotAI;

namespace UldVezax
{
bool VezaxCarriesProfoundDarkness(PlayerbotAI* botAI);

Player* VezaxTankBuffHolder(PlayerbotAI* botAI);
bool VezaxHolderTakesTankBuffs(PlayerbotAI* botAI);
Player* VezaxMainTankHolder(PlayerbotAI* botAI);
Player* VezaxTankBuffTarget(PlayerbotAI* botAI, std::string const& spell);

bool VezaxLateSurgeRunning(PlayerbotAI* botAI);
bool VezaxHoldsExternalsForLateSurge(PlayerbotAI* botAI);
char const* VezaxLateSurgeExternal(PlayerbotAI* botAI, Player*& holder);

bool IsVezaxSurgeOfDarknessDue(PlayerbotAI* botAI, Player* bot);
}

#endif
