/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXCRASH_H
#define PLAYERBOTS_ULDVEZAXCRASH_H

#include "Position.h"
#include "VezaxCommon.h"

#include <vector>

class Player;
class PlayerbotAI;

namespace UldVezax
{
struct VezaxHazard
{
    Position position;
    float radius = ULDUAR_VEZAX_HAZARD_RADIUS;
};

void GatherVezaxHazards(Player* bot, std::vector<VezaxHazard>& hazards,
                        float searchRadius = ULDUAR_VEZAX_HAZARD_SEARCH_RADIUS);

bool TryGetVezaxNearestHazard(Player* bot, std::vector<VezaxHazard> const& hazards,
                              VezaxHazard& hazard);

bool VezaxCanSoakShadowCrashField(Player* bot);

bool TryGetVezaxShadowCrashImpact(PlayerbotAI* botAI, Position& impact);
bool VezaxWalkMeetsShadowCrash(PlayerbotAI* botAI, Position const& destination);
bool VezaxReachSpellMeetsShadowCrash(PlayerbotAI* botAI);
bool VezaxMarkWalkMeetsShadowCrash(PlayerbotAI* botAI);
bool VezaxEscapeUnderway(PlayerbotAI* botAI);

bool VezaxDodgesShadowCrash(Player* bot);
bool TryGetVezaxDodgeSpot(Player* bot, Position const& impact, Position& spot);

bool IsVezaxShadowCrashDodgeDue(PlayerbotAI* botAI, Player* bot);
bool IsVezaxShadowCrashSoakDue(PlayerbotAI* botAI, Player* bot);
}

#endif
