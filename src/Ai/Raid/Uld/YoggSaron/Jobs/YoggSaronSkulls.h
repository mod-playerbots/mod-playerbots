/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSKULLS_H
#define PLAYERBOTS_YOGGSARONSKULLS_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
std::vector<Position> YoggSaronSkullsWithin(Player* bot, float range);
std::size_t YoggSaronSkullsInArc(Player* bot);
bool YoggSaronFacingClearOfSkulls(std::vector<Position> const& skulls, Position const& from, Position const& target);

bool SkullsInView(Player* bot);
bool TurnFromSkulls(YoggSaronWalker& legs, Player* bot);
}

#endif
