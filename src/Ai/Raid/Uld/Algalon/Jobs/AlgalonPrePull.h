/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONPREPULL_H
#define PLAYERBOTS_ULDALGALONPREPULL_H

#include "RaidPrePull.h"

namespace UldAlgalon
{
std::optional<uint32> AlgalonCanBeHitAtMs(PlayerbotAI* botAI);
void SetAlgalonPrePullJob(PlayerbotAI* botAI, RaidPrePullJob& job);
}

#endif
