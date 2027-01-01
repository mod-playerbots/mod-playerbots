/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRWALK_H
#define PLAYERBOTS_ULDHODIRWALK_H

#include "HodirCommon.h"
#include "HodirState.h"

namespace UldHodir
{
HodirLeg LegTo(Player* bot, Position const& dest);
bool KeepsLeg(Player* bot, HodirLeg& leg);
void ReleaseWalkElsewhere(RaidWalkAction& act, Position const& dest);
}

#endif
