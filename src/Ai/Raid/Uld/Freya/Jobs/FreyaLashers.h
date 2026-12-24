/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYALASHERS_H
#define PLAYERBOTS_ULDFREYALASHERS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool IsFreyaLowLasherChasing(Player* bot, Unit* lasher);

Position GetFreyaLasherCampSpot(PlayerbotAI* botAI);

std::vector<Position> GetFreyaLowLasherPositions(PlayerbotAI* botAI, FreyaWaveState const& state, float maxPct,
                                                 float radius, bool spareChasers = false);

bool IsFreyaLasherSubmerged(Unit* lasher);

std::vector<Position> GetFreyaSubmergedLasherPositions(PlayerbotAI* botAI, FreyaWaveState const& state, float radius);

bool IsFreyaLasherHeldByGhoul(PlayerbotAI* botAI, Unit* lasher);

uint32 CountFreyaLashersNear(Position const& centre, FreyaWaveState const& state, float radius);

bool IsFreyaLasherBlowDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaRangedCampDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaHeldPackReachDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaGiftReachDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaFrostNovaDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaLasherTrapDue(PlayerbotAI* botAI, Player* bot);
}

#endif
