/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRTANKS_H
#define PLAYERBOTS_ULDHODIRTANKS_H

#include "Define.h"
#include "Position.h"
#include "HodirState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldHodir
{
bool HodirTauntWouldBeSuicide(PlayerbotAI* botAI, Player* bot);

uint32 GetHodirTankDefensive(PlayerbotAI* botAI, Player* bot);

bool IsHodirTankDefensiveHeld(PlayerbotAI* botAI);

void UpdateHodirHold(HodirState& state, PlayerbotAI* botAI, Player* bot);
HodirHoldLatch const* HodirHoldOf(PlayerbotAI* botAI, Player* bot);
Position HodirTankSpot(Player* bot, Unit* hodir, HodirHoldLatch const& hold, bool offTank);
bool IsHodirFrozenBlowsSwapDue(PlayerbotAI* botAI, Player* bot);
bool IsHodirRedirectDue(PlayerbotAI* botAI, Player* bot);
}

#endif
