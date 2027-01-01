/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002CARRIER_H
#define PLAYERBOTS_ULDXT002CARRIER_H

#include "XT002Common.h"

namespace UldXT002
{
bool CarriesDebuff(Player* bot);
bool CarryDebuff(RaidWalkAction& walker, Player* bot);
}

#endif
