/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKHANDS_H
#define PLAYERBOTS_TOCANUBARAKHANDS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
Player* GetAnubarakKiterToProtect(Player* bot);
bool GetAnubarakEscortSpot(Player* bot, Position& out);
bool IsAnubarakEscort(PlayerbotAI* botAI);
bool AnubarakHandReserved(PlayerbotAI* botAI);
bool AnubarakSwarmFreedomHeld(PlayerbotAI* botAI);
Player* GetAnubarakKiterToFree(Player* bot);
bool AnubarakKiterNeedsImmunity(Player* bot);

std::vector<Player*> ProtectorOrder(Player* bot);
void RefreshProtection(Player* bot, AnubarakState* state);
void RefreshPaladinDuties(Player* bot, AnubarakState* state);
bool AnubarakHopEscortDue(PlayerbotAI* botAI, Player* bot);
}

#endif
