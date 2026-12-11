/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONSPREAD_H
#define PLAYERBOTS_ULDMIMIRONSPREAD_H

#include "MimironCommon.h"

namespace UldMimiron
{
struct MimironFightState;

float GetMimironPhase1DisperseDistance(PlayerbotAI* botAI);

bool GetMimironSpreadSlot(PlayerbotAI* botAI, Player* bot, Position& out);
bool GetMimironSpreadSlot(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance);
void UpdateMimironSpread(MimironFightState& state, PlayerbotAI* botAI, Player* bot);

bool IsMimironDisperseResetDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironPhase1DisperseDue(PlayerbotAI* botAI, Player* bot);
bool IsMimironSpreadWalkDue(PlayerbotAI* botAI, Player* bot);
}

#endif
