/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DKVALUES_H
#define PLAYERBOTS_DKVALUES_H

#include "Value.h"

class PlayerbotAI;
class Player;
class Unit;

class HysteriaTargetGuidValue : public CalculatedValue<ObjectGuid>
{
public:
    HysteriaTargetGuidValue(PlayerbotAI* botAI)
        : CalculatedValue<ObjectGuid>(botAI, "hysteria target guid", 2 * IN_MILLISECONDS)
    {
    }

protected:
    ObjectGuid Calculate() override;

private:
    static constexpr float MIN_HEALTH_PCT = 50.0f;

    static uint8 PhysicalTier(Player* member);
};

class HysteriaTargetValue : public UnitCalculatedValue
{
public:
    HysteriaTargetValue(PlayerbotAI* botAI) : UnitCalculatedValue(botAI, "hysteria target") {}

protected:
    Unit* Calculate() override;
};

#endif
