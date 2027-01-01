/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONPREPULL_H
#define PLAYERBOTS_ULDMIMIRONPREPULL_H

#include "RaidPrePull.h"

namespace UldMimiron
{
std::optional<uint32> MimironWakesAtMs(PlayerbotAI* botAI);
void SetMimironPrePullJob(PlayerbotAI* botAI, RaidPrePullJob& job);
}

#endif
