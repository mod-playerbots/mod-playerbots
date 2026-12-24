/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSDEFENSIVES_H
#define PLAYERBOTS_TOCJARAXXUSDEFENSIVES_H

#include <vector>

#include "RaidDefensive.h"
#include "JaraxxusCommon.h"

namespace ToCJaraxxus
{
bool GetJaraxxusBurningInferno(PlayerbotAI* botAI, RaidPredictedHit& hit);
bool GetJaraxxusPersonalHit(PlayerbotAI* botAI, RaidPredictedHit& hit);
bool JaraxxusRaidCoverHeld(PlayerbotAI* botAI);
bool JaraxxusMagicHitOnBot(PlayerbotAI* botAI);
bool JaraxxusRaidCoverPinned(Player* member);
std::vector<Player*> GetJaraxxusPinnedCasters(Player* bot);
}

#endif
