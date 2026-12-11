/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONDODGES_H
#define _PLAYERBOT_SARTHARIONDODGES_H

#include "SartharionCommon.h"

namespace OsSartharion
{
struct SartharionSnapshot
{
    Unit* boss = nullptr;
    bool encounterActive = false;
    bool dodgeLive = false;
};

SartharionSnapshot const& SartharionSnapshotFor(PlayerbotAI* botAI);

bool NeedsPlatformReturn(Player* bot);
bool NeedsTsunamiDodge(Player* bot);
bool NeedsFissureDodge(Player* bot);
Unit* FissureNear(Player* bot, float radius);
bool FissureBlocks(Player* bot, float x, float y);

enum class SartharionMechanic : uint8
{
    None,
    Fissure,
    Tsunami,
    OffPlatform
};

SartharionMechanic LiveMechanic(PlayerbotAI* botAI);
}

#endif
