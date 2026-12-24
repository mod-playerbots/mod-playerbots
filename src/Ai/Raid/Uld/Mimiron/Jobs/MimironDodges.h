/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONDODGES_H
#define PLAYERBOTS_ULDMIMIRONDODGES_H

#include <optional>

#include "MimironCommon.h"

namespace UldMimiron
{
bool IsMimironFireHoldActive(Player* bot);

bool IsMimironNearFrostBomb(PlayerbotAI* botAI);
bool IsMimironNearRocket(PlayerbotAI* botAI);
bool IsMimironNearBombBotBlast(PlayerbotAI* botAI);
bool IsMimironHeldByFire(PlayerbotAI* botAI);

bool IsMimironShockBlastDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironBarrageUp(PlayerbotAI* botAI);
bool IsMimironRocketDodgeDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironMineDodgeDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironFlamesDodgeDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironFireBotDodgeDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironFrostBombDodgeDue(PlayerbotAI* botAI);
Unit* GetMimironPhase4MkII(PlayerbotAI* botAI, Player* bot);
std::optional<float> GetMimironPhase4BombLean(PlayerbotAI* botAI, Player* bot, Unit* frostBomb);
}

#endif
