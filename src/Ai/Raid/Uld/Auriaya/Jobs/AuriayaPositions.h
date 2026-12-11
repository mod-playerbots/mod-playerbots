/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYAPOSITIONS_H
#define PLAYERBOTS_ULDAURIAYAPOSITIONS_H

#include "AuriayaCommon.h"

namespace UldAuriaya
{
int GetAuriayaStationIndex(std::vector<Unit*> const& roomPools);

bool GetAuriayaAnchor(PlayerbotAI* botAI, Player* bot, Unit* boss, std::vector<Unit*> const& roomPools,
                      Position& out, float& tolerance);

bool IsAuriayaRaidPositionDue(PlayerbotAI* botAI, Player* bot);
}

#endif
