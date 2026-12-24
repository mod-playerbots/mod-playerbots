/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYASPORES_H
#define PLAYERBOTS_ULDFREYASPORES_H

#include "FreyaCommon.h"

namespace UldFreya
{
Unit* GetFreyaConservatorSpore(Unit* conservator);

Unit* GetFreyaTargetSpore(PlayerbotAI* botAI);

std::vector<Unit*> GetFreyaSpores(PlayerbotAI* botAI);

Unit* GetFreyaNaturesFuryShelter(PlayerbotAI* botAI);

std::vector<Position> GetFreyaAlliesNear(PlayerbotAI* botAI, float radius);

bool IsFreyaHealingSporeDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaNaturesFuryBailDue(PlayerbotAI* botAI, Player* bot);
}

#endif
