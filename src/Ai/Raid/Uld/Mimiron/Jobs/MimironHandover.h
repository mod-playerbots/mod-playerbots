/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONHANDOVER_H
#define PLAYERBOTS_ULDMIMIRONHANDOVER_H

#include "MimironCommon.h"

class Group;

namespace UldMimiron
{
struct MimironHandoverState;

MimironHandoverStep GetMimironHandoverStep(PlayerbotAI* botAI, Player* bot);

MimironHandoverStep CachedMimironHandoverStep(Player* bot);

void UpdateMimironHandover(MimironHandoverState& state, PlayerbotAI* botAI, Player* bot);
void ResetMimironHandover(MimironHandoverState& state);
void UpdateMimironSeedClock(MimironHandoverState& state, PlayerbotAI* botAI, Player* bot);

bool GetMimironHoldSlot(Player* bot, Group* group, Position& out, uint32& index, uint32& count);

bool GetMimironPocketSlot(Player* bot, Group* group, Position& out, uint32& index, uint32& count);

bool GetMimironOpeningPocketSlot(PlayerbotAI* botAI, Player* bot, Position& out);
bool IsMimironOpeningPocketDue(PlayerbotAI* botAI, Player* bot);
}

#endif
