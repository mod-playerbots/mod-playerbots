/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002WAY_H
#define PLAYERBOTS_ULDXT002WAY_H

#include "XT002Common.h"

namespace UldXT002
{
bool BehindPuddles(Player* bot);
bool WalkAroundPuddles(RaidWalkAction& walker, Player* bot, Position const& goal);
bool WalkBackToTarget(RaidWalkAction& walker, Player* bot);
}

#endif
