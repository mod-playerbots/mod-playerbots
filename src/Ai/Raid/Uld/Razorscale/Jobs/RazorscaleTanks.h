/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALETANKS_H
#define PLAYERBOTS_ULDRAZORSCALETANKS_H

#include "RazorscaleCommon.h"

namespace UldRazorscale
{
bool PickMainTank(Player* bot);
bool FuseArmorSwapDue(Player* bot);
bool SwapMainTank(Player* bot);
}

#endif
