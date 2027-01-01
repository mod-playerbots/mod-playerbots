/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANCATAPULT_H
#define PLAYERBOTS_ULDFLAMELEVIATHANCATAPULT_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
enum class CatapultCall : uint8
{
    No,
    Wait,
    Go
};

void TickTurrets(FlameLeviathanState& state, Unit* boss);
void TickCatapultSlots(FlameLeviathanState& state, Player* bot, Unit* boss);
CatapultCall CatapultTurn(Player* bot);
bool IsNextToThrow(FlameLeviathanState const& state, Player* gunner);
Position ThrowAim(Unit* boss);
bool FightTurrets(RaidTankAction& act, Player* bot);
}

#endif
