/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKTHREAT_H
#define PLAYERBOTS_TOCANUBARAKTHREAT_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
bool AnubarakThreatCapped(Player* bot);

char const* GetAnubarakCleaveBuffToDrop(PlayerbotAI* botAI);
bool AnubarakBurrowerThreatCapped(Player* bot, Unit* burrower);
bool AnubarakBurrowerThreatCappedNear(Player* bot, Position const& at, float range);
bool AnubarakBurrowerAreaCapped(Player* bot, Unit* burrower);
bool AnubarakBurrowerAreaCappedNear(Player* bot, Position const& at, float range);

struct AnubarakRedirect
{
    Player* tank = nullptr;
    Unit* dump = nullptr;
};
bool GetAnubarakRedirect(Player* bot, AnubarakRedirect& out);

bool AnubarakRedirectDue(PlayerbotAI* botAI, Player* bot);
void UpdateThreatCap(Player* bot, AnubarakState* state);
}

#endif
