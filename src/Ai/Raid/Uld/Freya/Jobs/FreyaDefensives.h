/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYADEFENSIVES_H
#define PLAYERBOTS_ULDFREYADEFENSIVES_H

#include "FreyaCommon.h"

namespace UldFreya
{
uint32 AddTankDefensive(Player* bot);
bool PressAddTankDefensive(Player* bot);
bool AddTankSavesDefensives(Player* bot);

char const* ExternalToGive(Player* bot);
bool GiveExternal(Player* bot);
bool HoldsExternals(Player* bot);
}

#endif
