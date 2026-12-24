/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRESSENCE_H
#define PLAYERBOTS_TOCTWINVALKYRESSENCE_H

#include "Position.h"
#include "TwinValkyrCommon.h"

class Creature;

namespace ToCTwinValkyr
{
struct TwinValkyrState;

TwinColour BaseColourOf(Player* bot);
TwinEssenceWant BaseWant(PlayerbotAI* botAI, TwinValkyrState const& state);
TwinEssenceWant WantedEssence(PlayerbotAI* botAI);
bool MustSwap(Player* bot, TwinEssenceWant const& want, bool urgentOnly);
Creature* NextPortal(PlayerbotAI* botAI, TwinValkyrState const& state, Position& spot, TwinEssenceReason& reason);

TwinEssenceWant GetWantedEssence(PlayerbotAI* botAI);
bool TwinValkyrMustSwapEssence(PlayerbotAI* botAI, bool urgentOnly);
bool TwinEssenceClickDue(Player* bot, TwinEssenceWant const& want);
Creature* GetEssencePortal(Player* bot, TwinColour colour, bool fastest = false);
bool TwinValkyrArrived(PlayerbotAI* botAI);
bool TwinValkyrBoostEssenceWalk(PlayerbotAI* botAI, TwinEssenceReason reason, Creature* portal);
bool TwinValkyrNextPortalDue(PlayerbotAI* botAI, Position& spot, Creature*& portal, TwinEssenceReason& reason);
}

#endif
