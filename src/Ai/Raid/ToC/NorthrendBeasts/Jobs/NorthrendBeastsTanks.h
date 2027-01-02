/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCNORTHRENDBEASTSTANKS_H
#define PLAYERBOTS_TOCNORTHRENDBEASTSTANKS_H

#include <array>
#include <vector>

#include "NorthrendBeastsState.h"

namespace ToCNorthrendBeasts
{
std::vector<Player*> GetBeastsTankRoster(Player* bot);

BeastsTankDuty GetBeastsTankDuty(PlayerbotAI* botAI);

Player* GetBeastsDutyHolder(PlayerbotAI* botAI, BeastsTankDuty duty);

Unit* GetBeastOfDuty(PlayerbotAI* botAI, BeastsTankDuty duty);

BeastsTankDuty GetDutyOfBeast(PlayerbotAI* botAI, Unit* beast);

void Deal(Player* bot, BeastsState& state, std::array<Creature*, DUTY_COUNT> const& dutyCreature);
}

#endif
