/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYATARGETS_H
#define PLAYERBOTS_ULDAURIAYATARGETS_H

#include "AuriayaCommon.h"

namespace UldAuriaya
{
bool AuriayaSentriesUnengaged(PlayerbotAI* botAI);

Unit* GetAuriayaFocusTarget(PlayerbotAI* botAI);

bool IsAuriayaSetDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
}

#endif
