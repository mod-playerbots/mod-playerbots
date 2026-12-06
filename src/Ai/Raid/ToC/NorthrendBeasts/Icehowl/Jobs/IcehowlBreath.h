/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCICEHOWLBREATH_H
#define PLAYERBOTS_TOCICEHOWLBREATH_H

#include "IcehowlCommon.h"
#include "Position.h"

namespace ToCNorthrendBeasts
{
struct IcehowlBreathState;

struct IcehowlBreathStand
{
    Position spot;
    Position icehowl;
    float bearing = 0.0f;
    float bandMin = 0.0f;
    float bandMax = 0.0f;
    float trigger = 0.0f;
    float arrive = 0.0f;
};

float IcehowlBreathStepDeg(Unit* anyUnitOnMap);

bool GetIcehowlBreathStand(PlayerbotAI* botAI, IcehowlBreathStand& stand);

bool IsOnIcehowlBreathStand(IcehowlBreathStand const& stand, float x, float y, float degrees, float yards);

bool HasIcehowlBreathSlot(PlayerbotAI* botAI);
void RefreshBreath(PlayerbotAI* botAI, Player* bot, Map* map, IcehowlBreathState& state);
}

#endif
