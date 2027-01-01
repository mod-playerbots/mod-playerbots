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
bool TrioSuppressed(FreyaWave const& wave, Unit* target);
Unit* LocalLasher(Player* bot, Unit* current, float range);

bool PicksTargets(Player* bot);
bool AttackPriority(RaidTankAction& act, Player* bot);
}

#endif
