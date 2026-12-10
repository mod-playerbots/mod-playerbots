/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_TOCMULTIPLIERS_NORTHRENDBEASTS_H
#define PLAYERBOTS_RAID_TOCMULTIPLIERS_NORTHRENDBEASTS_H

#include "Multiplier.h"
#include "RaidBurstWindow.h"

class NorthrendBeastsControlTankMovementMultiplier : public Multiplier
{
public:
    NorthrendBeastsControlTankMovementMultiplier(
        PlayerbotAI* botAI) : Multiplier(botAI, "northrend beasts control tank movement multiplier") {}
    float GetValue(Action* action) override;
};

class NorthrendBeastsTauntGuardMultiplier : public Multiplier
{
public:
    NorthrendBeastsTauntGuardMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "northrend beasts taunt guard") {}
    float GetValue(Action* action) override;
};

RaidBurstWindow ToCNorthrendBeastsBurstWindow(PlayerbotAI* botAI);

#endif
