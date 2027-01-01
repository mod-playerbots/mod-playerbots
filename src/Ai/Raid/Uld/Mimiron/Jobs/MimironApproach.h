/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONAPPROACH_H
#define PLAYERBOTS_ULDMIMIRONAPPROACH_H

#include "MimironActions.h"

namespace UldMimiron
{
std::vector<MimironApproach> const& ApproachesOf(Player* bot);

std::optional<Position> SightApproach(Player* bot, Unit* target);
bool ApproachDue(Player* bot);
bool ApproachTarget(MimironMover& mover, Player* bot);
}

#endif
