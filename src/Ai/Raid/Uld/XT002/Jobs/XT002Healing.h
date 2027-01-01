/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002HEALING_H
#define PLAYERBOTS_ULDXT002HEALING_H

#include "XT002Common.h"
#include "XT002State.h"

namespace UldXT002
{
struct HolderBuff
{
    uint8 classId;
    char const* spell;
    bool ownCopy = false;
    bool discShield = false;

    Player* operator()(Player* bot) const;
};

void ElectBuffTank(XT002BuffTankState& state, Player* bot);
Player* BuffTankOf(Player* bot);

void UpdateBombHeals(XT002BombHealState& state, Player* bot);
bool SentToCarrier(Player* bot);
Player* CarrierToReach(Player* bot);
bool WalkToCarrier(RaidWalkAction& walker, Player* bot);
Player* CarrierToHeal(Player* bot);
bool HealCarrier(Player* bot);
}

#endif
