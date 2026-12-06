/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONBUFFS_H
#define PLAYERBOTS_ULDMIMIRONBUFFS_H

#include "MimironCommon.h"

namespace UldMimiron
{
Player* GetMimironFrostResistancePaladin(PlayerbotAI* botAI, Player* bot);

bool IsMimironFrostResistanceDue(PlayerbotAI* botAI, Player* bot);
}

#endif
