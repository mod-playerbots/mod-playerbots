/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002TANKS_H
#define PLAYERBOTS_ULDXT002TANKS_H

#include "XT002Common.h"

namespace UldXT002
{
XT002TankRoles TankRolesFor(Player* bot, Unit* xt002);
XT002TankRoles const& TankRolesOf(Player* bot);
Unit* PummellerToTaunt(Player* bot);
bool TauntPummeller(Player* bot);
}

#endif
