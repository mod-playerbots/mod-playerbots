/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WORLDPACKETTRIGGERCONTEXT_H
#define PLAYERBOTS_WORLDPACKETTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "RangeTriggers.h"
#include "WithinAreaTrigger.h"
#include "WorldPacketTrigger.h"

class WorldPacketTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WorldPacketTriggerContext()
    {
        RegisterNamed<WorldPacketTrigger>("gossip hello");
        RegisterNamed<WorldPacketTrigger>("group invite");
        RegisterNamed<WorldPacketTrigger>("group set leader");
        RegisterNamed<WorldPacketTrigger>("not enough money");
        RegisterNamed<WorldPacketTrigger>("not enough reputation");
        RegisterNamed<WorldPacketTrigger>("cannot equip");
        RegisterNamed<WorldPacketTrigger>("use game object");
        RegisterNamed<WorldPacketTrigger>("loot roll");
        RegisterNamed<WorldPacketTrigger>("resurrect request");
        RegisterNamed<WorldPacketTrigger>("area trigger");
        Register<WithinAreaTrigger>("within area trigger");
        RegisterNamed<WorldPacketTrigger>("check mount state");
        RegisterNamed<WorldPacketTrigger>("activate taxi");
        RegisterNamed<WorldPacketTrigger>("trade status");
        RegisterNamed<WorldPacketTrigger>("trade status extended");
        RegisterNamed<WorldPacketTrigger>("loot response");
        Register<OutOfReactRangeTrigger>("out of react range");

        // quest
        RegisterNamed<WorldPacketTrigger>("complete quest");
        RegisterNamed<WorldPacketTrigger>("accept quest");
        RegisterNamed<WorldPacketTrigger>("confirm quest");
        RegisterNamed<WorldPacketTrigger>("quest share");
        RegisterNamed<WorldPacketTrigger>("quest update add kill");
        RegisterNamed<WorldPacketTrigger>("quest update add item");
        RegisterNamed<WorldPacketTrigger>("quest update failed");
        RegisterNamed<WorldPacketTrigger>("quest update failed timer");
        RegisterNamed<WorldPacketTrigger>("quest update complete");
        RegisterNamed<WorldPacketTrigger>("questgiver quest details");

        RegisterNamed<WorldPacketTrigger>("item push result");
        RegisterNamed<WorldPacketTrigger>("loot roll won");
        RegisterNamed<WorldPacketTrigger>("party command");
        RegisterNamed<WorldPacketTrigger>("taxi done");
        RegisterNamed<WorldPacketTrigger>("cast failed");
        RegisterNamed<WorldPacketTrigger>("duel requested");
        RegisterNamed<WorldPacketTrigger>("ready check");
        RegisterNamed<WorldPacketTrigger>("ready check finished");
        RegisterNamed<WorldPacketTrigger>("uninvite");
        RegisterNamed<WorldPacketTrigger>("uninvite guid");
        RegisterNamed<WorldPacketTrigger>("lfg join");
        RegisterNamed<WorldPacketTrigger>("lfg proposal");
        RegisterNamed<WorldPacketTrigger>("lfg role check");
        RegisterNamed<WorldPacketTrigger>("lfg leave");
        RegisterNamed<WorldPacketTrigger>("guild invite");
        RegisterNamed<WorldPacketTrigger>("petition offer");
        RegisterNamed<WorldPacketTrigger>("lfg teleport");
        RegisterNamed<WorldPacketTrigger>("inventory change failure");
        RegisterNamed<WorldPacketTrigger>("bg status");
        RegisterNamed<WorldPacketTrigger>("levelup");
        RegisterNamed<WorldPacketTrigger>("xpgain");
        RegisterNamed<WorldPacketTrigger>("see spell");
        RegisterNamed<WorldPacketTrigger>("release spirit");
        RegisterNamed<WorldPacketTrigger>("revive from corpse");
        RegisterNamed<WorldPacketTrigger>("receive emote");
        RegisterNamed<WorldPacketTrigger>("receive text emote");
        RegisterNamed<WorldPacketTrigger>("arena team invite");
        RegisterNamed<WorldPacketTrigger>("group destroyed");
        RegisterNamed<WorldPacketTrigger>("group list");
    }
};

#endif
