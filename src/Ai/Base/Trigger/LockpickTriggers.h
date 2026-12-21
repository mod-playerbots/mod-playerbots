/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LOCKPICKTRIGGERS_H
#define PLAYERBOTS_LOCKPICKTRIGGERS_H

#include "Trigger.h"

class PlayerbotAI;

// Active while the bot has a "lockpick" target it may still pick; drops the target otherwise.
class LockpickTargetTrigger : public Trigger
{
public:
    LockpickTargetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "lockpick target") {}

    bool IsActive() override;
};

#endif
