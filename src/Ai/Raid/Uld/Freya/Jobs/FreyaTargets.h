/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYATARGETS_H
#define PLAYERBOTS_ULDFREYATARGETS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool FreyaTrioSyncSuppress(FreyaWaveState const& state, Unit* target);

Unit* GetFreyaTrioAssignment(PlayerbotAI* botAI, FreyaWaveState const& state);

Unit* GetFreyaLocalLasherTarget(PlayerbotAI* botAI, FreyaWaveState const& state, Unit* currentTarget, float range);

Unit* GetFreyaRangedLasherFocus(FreyaWaveState const& state);

Unit* GetFreyaLowLasherOnPlayer(Player* bot, FreyaWaveState const& state, float range, bool backLineOnly = false);

Unit* GetFreyaLowLasherChasing(Player* bot, FreyaWaveState const& state);

bool IsFreyaLasherTail(FreyaWaveState const& state);

bool IsFreyaGiftFiller(PlayerbotAI* botAI, Unit* gift);

uint32 GetFreyaRangedDpsRank(PlayerbotAI* botAI);

bool FreyaShedsSnaplasherThreat(PlayerbotAI* botAI, Unit* snaplasher, uint32 seenForMs, bool shedding);

Unit* GetFreyaLasherPackFocus(FreyaWaveState const& state);

bool IsFreyaLasherPackFinishing(FreyaWaveState const& state, Position const& centre);

Unit* GetFreyaFinishingPackNear(PlayerbotAI* botAI, FreyaWaveState const& state, float radius);

Unit* GetFreyaRangedLasherAim(FreyaWaveState const& state);

bool IsFreyaDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
}

#endif
