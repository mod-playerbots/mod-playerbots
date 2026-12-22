/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LOCKPICKTARGETVALUE_H
#define PLAYERBOTS_LOCKPICKTARGETVALUE_H

#include "ObjectGuid.h"
#include "Value.h"

class PlayerbotAI;

// The door or chest a "lockpick" command sent the bot to.
struct LockpickTarget
{
    ObjectGuid Guid;  // empty when the bot has nothing to pick
    // Game object guids are counted per map, so the guid alone does not name the object.
    uint32 MapId = 0;
    uint32 InstanceId = 0;
    time_t Until = 0;  // when the bot gives up

    void Clear() { *this = LockpickTarget(); }
};

class LockpickTargetValue : public ManualSetValue<LockpickTarget&>
{
public:
    LockpickTargetValue(PlayerbotAI* botAI) : ManualSetValue<LockpickTarget&>(botAI, _data, "lockpick target") {}

private:
    LockpickTarget _data = LockpickTarget();
};

#endif
