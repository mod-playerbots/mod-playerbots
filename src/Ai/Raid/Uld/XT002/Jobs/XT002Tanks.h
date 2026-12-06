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
struct XT002TankRoles
{
    Player* holder = nullptr;
    Player* pummeller = nullptr;
};

XT002TankRoles GetXT002TankRoles(Player* bot, Unit* xt002);

bool IsXT002PummellerTank(Player* bot, Unit* xt002);

bool IsXT002PummellerTauntDue(PlayerbotAI* botAI, Player* bot);
}

#endif
