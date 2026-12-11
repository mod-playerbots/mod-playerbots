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
void TickTurrets(FlameLeviathanState& state, Unit* boss);
bool FlameLeviathanShutdownSoon(Player* bot);
enum class FlameLeviathanCatapultCall : uint8
{
    No,
    Wait,
    Go
};

FlameLeviathanCatapultCall FlameLeviathanCatapultTurn(PlayerbotAI* botAI, Player* bot);
Position FlameLeviathanThrowAim(Unit* boss);
Unit* FlameLeviathanRiderTurret(Player* bot);
bool FlameLeviathanRiderStranded(Player* bot);
}

#endif
