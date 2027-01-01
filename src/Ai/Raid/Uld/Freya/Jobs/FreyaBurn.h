/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYABURN_H
#define PLAYERBOTS_ULDFREYABURN_H

#include "FreyaCommon.h"

namespace UldFreya
{
void UpdateBurn(FreyaBurnState& burn, Player* bot);

bool IsFreyaBurn(PlayerbotAI* botAI);
bool Burning(Player* bot);
bool TakesFreyaInBurn(Player* bot);
Position BurnSpore(Player* bot);

bool BossParked(Player* tank, Unit* freya, Position const& spore);
Position BurnTankSpot(Player* tank, Unit* freya, Position const& spore);
bool BurnTankSpotOpen(Player* bot, Position const& spot);

std::optional<Position> BurnMeleeSpot(Player* bot);
bool OffBurnSpot(Player* bot, Position const& spot);

bool StandsInBurn(Player* bot);
bool HoldsBurnReach(Player* bot);
bool TanksBurn(Player* bot);
}

#endif
