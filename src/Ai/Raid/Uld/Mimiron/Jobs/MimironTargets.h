/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONTARGETS_H
#define PLAYERBOTS_ULDMIMIRONTARGETS_H

#include <string>
#include <vector>

#include "MimironCommon.h"

namespace UldMimiron
{
struct MimironFightState;

std::vector<ObjectGuid> GetMimironKeptFireBots(PlayerbotAI* botAI, Player* bot);
bool IsMimironFireBotProtected(PlayerbotAI* botAI, Player* bot, Unit* fireBot);
bool IsMimironFireBotCullActive(PlayerbotAI* botAI, Player* bot);
void UpdateMimironFireBots(MimironFightState& state, PlayerbotAI* botAI, Player* bot);

std::string GetMimironBombBotSnare(Player* bot);

float GetMimironBombBotApproach(Player* bot, Unit* bombBot);

Unit* GetMimironBombBotChasing(PlayerbotAI* botAI, Player* bot);

Unit* GetMimironPhase4Focus(PlayerbotAI* botAI, Player* bot, bool melee);

Unit* GetMimironDpsTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget, bool allowFallback);

bool IsMimironPetControlDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironBombBotSnareDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
}

#endif
