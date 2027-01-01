/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANTARGETS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANTARGETS_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
struct FlameLeviathanLiftShot
{
    Unit* lift = nullptr;
    Position aim;
    uint32 flightMs = 0;
};

Unit* WeaponTarget(Player* bot);
Unit* FrozenVehicle(Player* bot, float minRange, float maxRange);
Unit* BestAdd(Player* bot, float minRange, float maxRange, float splash, std::optional<Position> const& post = {});
Unit* AddInCone(Player* bot, float radius);
std::vector<Unit*> FreeCrates(Player* bot);
std::vector<Unit*> ArenaCrates(Player* bot);
std::optional<FlameLeviathanLiftShot> Mechanolift(Player* bot);
}

#endif
