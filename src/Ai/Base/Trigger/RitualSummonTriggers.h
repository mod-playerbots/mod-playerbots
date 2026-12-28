/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSUMMONTRIGGERS_H
#define PLAYERBOTS_RITUALSUMMONTRIGGERS_H

#include "Trigger.h"

class PlayerbotAI;

class RitualChannelTrigger : public Trigger
{
public:
    RitualChannelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ritual channel") {}

    bool IsActive() override;
};

class RitualStoneTrigger : public Trigger
{
public:
    RitualStoneTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ritual stone") {}

    bool IsActive() override;
};

class RitualPortalTrigger : public Trigger
{
public:
    RitualPortalTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ritual portal") {}

    bool IsActive() override;

private:
    time_t _nextSearch = 0;
    bool _found = false;
};

#endif
