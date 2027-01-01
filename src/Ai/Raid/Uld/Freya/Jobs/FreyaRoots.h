/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAROOTS_H
#define PLAYERBOTS_ULDFREYAROOTS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool Rooted(Player* player);
bool BreakRoots(RaidTankAction& act, Player* bot);
Player* AllyToFree(Player* bot);
bool FreeAlly(Player* bot);
}

#endif
