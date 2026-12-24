/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTORM_H
#define PLAYERBOTS_ULDHODIRSTORM_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "HodirState.h"

class Player;
class PlayerbotAI;

namespace UldHodir
{
struct HodirStormGather
{
    ObjectGuid carrier;
    Position rally;
    float dist = 0.0f;
    int32 msToPulse = 0;
    int32 msToWalk = 0;
};

Position const* SeedHodirStormRally(HodirState& state, Player* bot, Player* carrier);
void PushHodirStormRallyOutOfReach(HodirState& state, PlayerbotAI* botAI, Player* bot);
void LatchHodirStormReceivers(HodirState& state, Player* bot);

bool GetHodirStormCloudRally(Player* bot, Player* carrier, Position& out);

bool GetHodirStormGather(PlayerbotAI* botAI, Player* bot, HodirStormGather& out);

bool IsHodirStormGatherHeld(PlayerbotAI* botAI);

int32 GetHodirStormGatherCastSlackMs(PlayerbotAI* botAI, Player* bot);

bool UseHodirStormNitroBoosts(Player* bot, float dist);

bool IsHodirStormCloudSpreadDue(PlayerbotAI* botAI, Player* bot);
bool IsHodirStormCollectDue(PlayerbotAI* botAI, Player* bot);
}

#endif
