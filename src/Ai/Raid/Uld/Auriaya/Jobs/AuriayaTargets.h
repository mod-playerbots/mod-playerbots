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
bool MayOpenFire(Player* bot);
bool AttackFocus(RaidTankAction& act, Player* bot);

char const* SentryCooldown(Player* bot);
bool BurstSentry(Player* bot);
}

#endif
