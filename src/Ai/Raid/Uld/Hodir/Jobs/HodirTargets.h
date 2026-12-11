/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRTARGETS_H
#define PLAYERBOTS_ULDHODIRTARGETS_H

#include "HodirState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldHodir
{
bool IsHodirTrappedAllyBreaker(Player* bot, Unit* block);

void RankHodirBreakers(HodirState& state, PlayerbotAI* botAI, Player* bot);
Unit* GetHodirAssignedHelperBlock(PlayerbotAI* botAI, Player* bot);

bool IsHodirDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
Unit* GetHodirDpsTarget(PlayerbotAI* botAI, Player* bot);
}

#endif
