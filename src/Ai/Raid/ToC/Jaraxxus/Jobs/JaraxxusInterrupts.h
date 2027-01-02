/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSINTERRUPTS_H
#define PLAYERBOTS_TOCJARAXXUSINTERRUPTS_H

#include "JaraxxusCommon.h"

namespace ToCJaraxxus
{
bool JaraxxusIsFelFireballCasting(Unit* boss);
char const* JaraxxusReadyInterrupt(Player* bot, Unit* boss);
bool JaraxxusIsFelFireballInterrupter(Player* bot, Unit* boss);
}

#endif
