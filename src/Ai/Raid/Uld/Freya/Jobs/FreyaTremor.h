/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYATREMOR_H
#define PLAYERBOTS_ULDFREYATREMOR_H

#include "FreyaCommon.h"

class Spell;

namespace UldFreya
{
Spell* TremorOf(Player* bot);
bool CastingIntoTremor(Player* bot);
bool StopCastForTremor(Player* bot);
}

#endif
