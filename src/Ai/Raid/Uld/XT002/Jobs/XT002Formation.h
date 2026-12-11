/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002FORMATION_H
#define PLAYERBOTS_ULDXT002FORMATION_H

#include <vector>

#include "XT002Common.h"

namespace UldXT002
{
bool GetXT002RangedSlot(Player* bot, Unit* xt002, Position& out);

std::vector<Position> GetXT002OtherFormationSlots(Player* bot);

bool IsXT002FormationWalkDue(PlayerbotAI* botAI, Player* bot);

bool IsXT002HomeWalkDue(Player* bot, Unit* xt002);

bool IsXT002HomeWalking(Player* bot);

std::vector<Position> GetXT002HomePullPoints(Player* bot, Unit* xt002);
}

#endif
