/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSNETHERPOWER_H
#define PLAYERBOTS_TOCJARAXXUSNETHERPOWER_H

#include "JaraxxusState.h"

namespace ToCJaraxxus
{
bool JaraxxusHasNetherPower(Unit* jaraxxus);
uint32 JaraxxusNetherPowerStacks(PlayerbotAI* botAI);
bool JaraxxusIsNetherPowerRemover(Player* bot);
}

#endif
