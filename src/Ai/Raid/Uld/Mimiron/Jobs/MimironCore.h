/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONCORE_H
#define PLAYERBOTS_ULDMIMIRONCORE_H

#include "MimironCommon.h"

namespace UldMimiron
{
struct MimironFightState;

Creature* GetMimironCoreCorpse(Player* bot);

bool IsMimironCoreFetchDue(PlayerbotAI* botAI, Player* bot);

bool TakeMimironCore(Player* bot, Creature* corpse);

bool IsMimironCoreUseReady(PlayerbotAI* botAI, Player* bot);

Player* GetMimironCoreCarrier(PlayerbotAI* botAI);
void LatchMimironCoreCarrier(MimironFightState& state, Player* bot);

bool IsMimironCoreRunDue(PlayerbotAI* botAI, Player* bot);
}

#endif
