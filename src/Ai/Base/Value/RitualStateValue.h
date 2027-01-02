/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSTATEVALUE_H
#define PLAYERBOTS_RITUALSTATEVALUE_H

#include "ObjectGuid.h"
#include "Value.h"
#include <utility>

class PlayerbotAI;

// The summon that a bot leads or helps with.
struct RitualState
{
    ObjectGuid Target;         // player to summon, empty when the bot helps at the portal of another
    ObjectGuid Stone;          // meeting stone that the bot must still reach and use
    ObjectGuid Portal;         // ritual portal that the bot walks to or helps at
    uint32 ChannelSpell = 0;   // channel that keeps the bot in the ritual
    bool ChannelSeen = false;  // the channel did start
    time_t Since = 0;          // start time of the channel
    time_t Until = 0;          // end of the walk to the meeting stone
    GuidSet AbandonedPortals;  // portals the bot was told to leave, forgotten when they are not on its map

    void Clear()
    {
        GuidSet abandoned = std::move(AbandonedPortals);
        *this = RitualState();
        AbandonedPortals = std::move(abandoned);
    }
};

class RitualStateValue : public ManualSetValue<RitualState&>
{
public:
    RitualStateValue(PlayerbotAI* botAI) : ManualSetValue<RitualState&>(botAI, _data, "ritual state") {}

private:
    RitualState _data;
};

#endif
