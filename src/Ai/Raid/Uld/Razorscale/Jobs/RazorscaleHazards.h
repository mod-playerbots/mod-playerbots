/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALEHAZARDS_H
#define PLAYERBOTS_ULDRAZORSCALEHAZARDS_H

#include "RazorscaleCommon.h"

namespace UldRazorscale
{
bool NearFlame(Player* bot, Point spot);
bool FlameOnTheWay(Player* bot, Point to);
Creature* FlameToLeave(Player* bot);
bool LeaveFlame(RazorscaleMove& act, Player* bot);

bool FlameNearby(Player* bot);
bool FlameBeforeTarget(Player* bot);
bool FlameBeforePatient(Player* bot);
bool RoundFlamesDue(Player* bot);
bool GoRoundFlames(RazorscaleMove& act, Player* bot);

bool SentinelTooClose(Player* bot);
bool LeaveSentinels(RazorscaleMove& act, Player* bot);
Unit* WhirlwindToLeave(Player* bot);
bool LeaveWhirlwind(RazorscaleMove& act, Player* bot);

bool InFlameBreath(Player* bot);
bool LeaveFlameBreath(RazorscaleMove& act, Player* bot);
}

#endif
