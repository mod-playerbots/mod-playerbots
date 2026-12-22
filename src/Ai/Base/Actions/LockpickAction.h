/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LOCKPICKACTION_H
#define PLAYERBOTS_LOCKPICKACTION_H

#include "MovementActions.h"

class GameObject;
class Player;
class PlayerbotAI;
struct LockpickTarget;

static constexpr float LOCKPICK_RANGE = 30.0f;
// The bot drops its target farther away than this, for example after a summon.
static constexpr float LOCKPICK_DROP_RANGE = 35.0f;

// "lockpick": a rogue picks the nearest locked door or chest within 30 yards. The walk and the cast take
// several AI ticks, so the command only stores the target and "pick lock target" does the rest.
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
};

// A spawned, closed door or unopened chest with a Pick Lock slot in its lock, and the skill that slot needs.
bool IsClosedPickLock(GameObject const* go, Player* bot, uint32& requiredSkill);

// The object of the target while the bot may still pick it, else nullptr.
GameObject* FindLockpickTarget(PlayerbotAI* botAI, LockpickTarget const& target);

// Clears the bot's lockpick target and its claim on the object.
void DropLockpickTarget(Player* bot, LockpickTarget& target);

#endif
