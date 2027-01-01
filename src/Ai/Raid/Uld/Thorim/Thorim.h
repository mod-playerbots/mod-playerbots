/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIM_H
#define PLAYERBOTS_ULDTHORIM_H

#include "PlayerbotAI.h"
#include "ThorimCommon.h"

namespace UldThorim
{
inline Unit* GetThorim(PlayerbotAI* botAI) { return GetThorim(botAI->GetBot()); }
}

using UldThorim::GetThorim;
using UldThorim::NearThorimEncounter;
using UldThorim::ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;

#endif
