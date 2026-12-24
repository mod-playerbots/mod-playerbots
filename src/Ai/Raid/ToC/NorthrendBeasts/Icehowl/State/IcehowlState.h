/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCICEHOWLSTATE_H
#define PLAYERBOTS_TOCICEHOWLSTATE_H

#include <unordered_map>
#include <vector>

#include "EncounterHelpers.h"
#include "IcehowlCommon.h"
#include "ObjectGuid.h"
#include "Position.h"

namespace ToCNorthrendBeasts
{
struct IcehowlChargeState
{
    uint32 memoMs = 0;
    bool memoValid = false;

    bool inCycle = false;
    uint32 cycleMs = 0;
    uint32 lastPassiveMs = 0;
    ObjectGuid gazeTarget;
    bool frozen = false;
    bool latched = false;
    bool expired = false;
    uint32 latchMs = 0;
    Position start;
    Position end;
};

// order is the deal order: melee before ranged, or ranged take the few bearings near his back
enum class BreathRole : uint8
{
    Healer,
    Melee,
    Ranged
};

struct BreathMember
{
    ObjectGuid guid;
    BreathRole role;
};

struct BreathBearing
{
    int32 step;
    float room;
    bool meleeOnly;
};

enum class BreathSpread : uint8
{
    Off = 0,
    Up = 1,
    Grace = 2,
    Moving = 3,
    Daze = 4,
};

struct IcehowlBreathState
{
    uint32 memoMs = 0;
    bool memoValid = false;

    BreathSpread spread = BreathSpread::Off;
    bool active = false;
    bool latched = false;
    bool victimOut = false;
    uint32 victimOutMs = 0;
    bool movedSeen = false;
    uint32 lastMovingMs = 0;
    Position spot;
    float front = 0.0f;
    float anchor = 0.0f;
    float stepDeg = 0.0f;
    std::vector<BreathBearing> bearings;
    std::vector<EncounterHelpers::HazardCircle> pools;

    uint32 rosterMs = 0;
    bool rosterValid = false;
    std::vector<BreathMember> roster;

    std::unordered_map<ObjectGuid, int32> slots;
    bool dealDirty = false;
};

IcehowlChargeState const* ChargeStateOf(PlayerbotAI* botAI);
IcehowlBreathState const* BreathStateOf(PlayerbotAI* botAI);
void TickIcehowlCharge(PlayerbotAI* botAI);
void TickIcehowlBreath(PlayerbotAI* botAI);
}

#endif
