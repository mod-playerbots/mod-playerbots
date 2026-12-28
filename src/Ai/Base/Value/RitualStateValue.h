/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSTATEVALUE_H
#define PLAYERBOTS_RITUALSTATEVALUE_H

#include "ObjectGuid.h"
#include "Value.h"

class PlayerbotAI;

// The summon that a bot leads or helps with.
struct RitualState
{
    ObjectGuid target;         // player to summon, empty when the bot helps at the portal of another
    ObjectGuid stone;          // meeting stone that the bot must still reach and use
    uint32 channelSpell = 0;   // channel that keeps the bot in the ritual
    bool channelSeen = false;  // the channel did start
    time_t since = 0;          // start time of the channel
    time_t until = 0;          // end of the walk to the meeting stone

    void Clear() { *this = RitualState(); }
};

class RitualStateValue : public ManualSetValue<RitualState&>
{
public:
    RitualStateValue(PlayerbotAI* botAI) : ManualSetValue<RitualState&>(botAI, _data, "ritual state") {}

private:
    RitualState _data;
};

#endif
