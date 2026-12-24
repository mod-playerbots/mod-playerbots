/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRTANKS_H
#define PLAYERBOTS_TOCTWINVALKYRTANKS_H

#include <vector>

#include "ObjectGuid.h"
#include "TwinValkyrCommon.h"

class Group;

namespace ToCTwinValkyr
{
std::vector<ObjectGuid> ResolveTwinTanks(Group* group);
std::vector<ObjectGuid> TwinTankGuids(Player* bot);
TwinTankRole TankRoleOf(Player* bot);

Player* GetTwinTank(Player* bot, Unit* twin);
bool IsTwinTank(Player* bot, Unit* twin);
bool TwinValkyrFetchDue(PlayerbotAI* botAI, Unit* twin);
char const* TwinTankFormSpell(PlayerbotAI* botAI);
}

#endif
