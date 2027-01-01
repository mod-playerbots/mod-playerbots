/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNTARGETS_H
#define PLAYERBOTS_ULDKOLOGARNTARGETS_H

#include "KologarnCommon.h"

namespace UldKologarn
{
Unit* DpsPick(Player* bot);

Unit* NearestRubble(Player* bot);
bool FrostTrapDue(Player* bot);
}

#endif
