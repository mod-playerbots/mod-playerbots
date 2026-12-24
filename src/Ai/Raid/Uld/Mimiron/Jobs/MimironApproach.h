/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONAPPROACH_H
#define PLAYERBOTS_ULDMIMIRONAPPROACH_H

#include <vector>

#include "MimironCommon.h"

namespace UldMimiron
{
std::vector<MimironApproach> GetMimironSlotApproaches(PlayerbotAI* botAI, Player* bot, Position const& slot,
                                                      MimironFirefighterHazards const& hazards);

bool GetMimironTargetApproach(PlayerbotAI* botAI, Player* bot, Unit* target, float range,
                              Position& out);

bool GetMimironSightApproach(PlayerbotAI* botAI, Player* bot, Unit* target, float range,
                             Position& out);

float GetMimironApproachRange(PlayerbotAI* botAI, Player* bot);

bool IsMimironTargetApproachDue(PlayerbotAI* botAI, Player* bot);
}

#endif
