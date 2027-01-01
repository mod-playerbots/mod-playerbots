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
Unit* PickupChopper(Player* member);
Player* PickupFor(Player* driver);
Unit* FerryTarget(Player* passenger);
bool IsToldToLeave(Player* bot);
bool IsBarredFromGun(Player* bot, Unit* demolisher);
}

#endif
