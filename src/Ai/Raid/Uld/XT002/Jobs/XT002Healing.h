/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002HEALING_H
#define PLAYERBOTS_ULDXT002HEALING_H

#include <string>
#include <vector>

#include "XT002Common.h"
#include "XT002State.h"

namespace UldXT002
{
void ElectXT002BuffTank(XT002BuffTankState& state, Player* bot, Unit* xt002);

Player* GetXT002BuffTank(Player* bot, Unit* xt002);

Player* GetXT002BuffTarget(PlayerbotAI* botAI, std::string const& spell);

struct XT002BombHealLatch
{
    Player* carrier = nullptr;
    bool sent = false;
};

void UpdateXT002BombHeals(XT002BombHealState& state, Player* bot);

XT002BombHealLatch GetXT002BombHealLatch(Player* bot);

Player* GetXT002BombHealTarget(Player* bot);

std::vector<Player*> GetXT002BombCarriers(Player* bot);

bool IsXT002HolderBuffDue(PlayerbotAI* botAI, Player* bot, uint8 classId, std::string const& spell,
                          char const* strategy);

bool IsXT002BombHealWalkDue(Player* bot);

bool IsXT002BombCarrierHealDue(Player* bot);
}

#endif
