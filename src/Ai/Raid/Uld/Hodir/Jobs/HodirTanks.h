/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRTANKS_H
#define PLAYERBOTS_ULDHODIRTANKS_H

#include "HodirCommon.h"
#include "HodirState.h"

namespace UldHodir
{
void UpdateHold(HodirState& state, Player* bot);
HodirHoldLatch const* HoldOf(Player* bot);
Position TankSpot(Player* bot, HodirHoldLatch const& hold);

bool KeepsTankSpot(Player* bot);
bool TauntWouldBeSuicide(Player* bot);
bool FrozenBlowsSwapDue(Player* bot);
bool TauntOffPartner(RaidTankAction& act, Player* bot);

bool TankDefensiveHeld(Player* bot);
uint32 TankDefensive(Player* bot);
bool PressTankDefensive(Player* bot);

bool RedirectDue(Player* bot);
Player* RedirectTank(Player* bot);
Unit* RedirectDump(Player* bot);
}

#endif
