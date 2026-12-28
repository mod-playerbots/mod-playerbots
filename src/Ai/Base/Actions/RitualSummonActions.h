/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSUMMONACTIONS_H
#define PLAYERBOTS_RITUALSUMMONACTIONS_H

#include "MovementActions.h"

class GameObject;
class PlayerbotAI;

// "ritual [name]" summons the sender, or a named group member, at a meeting stone or with the warlock's
// Ritual of Summoning. Other bots of the group click the portal.
class RitualSummonAction : public Action
{
public:
    RitualSummonAction(PlayerbotAI* botAI) : Action(botAI, "ritual") {}

    bool Execute(Event event) override;
};

class RitualWalkAction : public MovementAction
{
public:
    RitualWalkAction(PlayerbotAI* botAI, std::string const name) : MovementAction(botAI, name) {}

protected:
    bool WalkTo(GameObject* go);
};

class UseRitualStoneAction : public RitualWalkAction
{
public:
    UseRitualStoneAction(PlayerbotAI* botAI) : RitualWalkAction(botAI, "use ritual stone") {}

    bool Execute(Event event) override;
};

class UseRitualPortalAction : public RitualWalkAction
{
public:
    UseRitualPortalAction(PlayerbotAI* botAI) : RitualWalkAction(botAI, "use ritual portal") {}

    bool Execute(Event event) override;
};

// Stops all other non-combat actions, so that they do not move the bot and break the channel.
class HoldRitualChannelAction : public Action
{
public:
    HoldRitualChannelAction(PlayerbotAI* botAI) : Action(botAI, "hold ritual channel") {}

    bool Execute(Event event) override;
};

// Removes the bot from its ritual and releases the player that it claimed.
void AbandonRitual(PlayerbotAI* botAI);

// Returns a portal of a summon that the bot's group has not filled yet, or nullptr.
GameObject* FindRitualPortalToJoin(PlayerbotAI* botAI);

#endif
