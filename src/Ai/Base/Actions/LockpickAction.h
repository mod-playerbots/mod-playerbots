/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LOCKPICKACTION_H
#define PLAYERBOTS_LOCKPICKACTION_H

#include "MovementActions.h"

class PlayerbotAI;
struct LockpickTarget;

// "lockpick": a rogue picks the locked door or chest nearest to the player who gave the command. The walk and
// the cast take several AI ticks, so the command only stores the target and "pick lock target" does the rest.
class LockpickAction : public Action
{
public:
    LockpickAction(PlayerbotAI* botAI) : Action(botAI, "lockpick") {}

    bool Execute(Event event) override;
};

class PickLockTargetAction : public MovementAction
{
public:
    PickLockTargetAction(PlayerbotAI* botAI) : MovementAction(botAI, "pick lock target") {}

    bool Execute(Event event) override;

private:
    // Clears the target and tells the player. Always returns false, for Execute().
    bool GiveUp(LockpickTarget& target);
};

#endif
