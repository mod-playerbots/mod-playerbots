/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002THREAT_H
#define PLAYERBOTS_ULDXT002THREAT_H

#include "XT002Common.h"

namespace UldXT002
{
bool IsXT002ThreatBraked(Player* bot, Unit* xt002);

Player* GetXT002RedirectTank(PlayerbotAI* botAI, Player* bot, Unit* xt002);

bool IsXT002RedirectDue(PlayerbotAI* botAI, Player* bot);
}

#endif
