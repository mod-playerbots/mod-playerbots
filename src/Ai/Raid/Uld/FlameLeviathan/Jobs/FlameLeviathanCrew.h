/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANCREW_H
#define PLAYERBOTS_ULDFLAMELEVIATHANCREW_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void TickSeats(FlameLeviathanState& state, Player* bot);
Unit* FlameLeviathanPickupChopper(PlayerbotAI* botAI, Player* member);
Player* FlameLeviathanPickupFor(Player* driver);
Unit* FlameLeviathanFerryTarget(Player* passenger);
bool FlameLeviathanToldToLeave(Player* member);
bool FlameLeviathanBarredFromGun(Player* member, Unit* demolisher);
}

#endif
