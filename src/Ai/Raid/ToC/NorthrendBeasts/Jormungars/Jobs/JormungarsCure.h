/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSCURE_H
#define PLAYERBOTS_TOCJORMUNGARSCURE_H

#include "JormungarsState.h"

namespace ToCNorthrendBeasts
{
struct CurePairing
{
    WormMember const* carrier = nullptr;
    WormMember const* nearestBile = nullptr;
};

bool RunsFar(WormMember const& carrier);
bool CureReachable(JormungarsState const& state, WormMember const& walker, WormMember const& partner);
void PairRunners(JormungarsState& state);
CurePairing PairingOf(JormungarsState const& state, Player* bot, WormMember const* me, BeastsTankDuty duty);
}

#endif
