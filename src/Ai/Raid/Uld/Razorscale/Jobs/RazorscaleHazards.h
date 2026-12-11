/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALEHAZARDS_H
#define PLAYERBOTS_ULDRAZORSCALEHAZARDS_H

class Player;
class PlayerbotAI;

namespace UldRazorscale
{
bool IsRazorscaleDevouringFlameUp(PlayerbotAI* botAI);

bool IsRazorscaleSentinelUp(PlayerbotAI* botAI);

bool IsRazorscaleSentinelWhirling(PlayerbotAI* botAI);

bool IsRazorscaleInFlameBreath(PlayerbotAI* botAI, Player* bot);

bool IsRazorscaleSentinelTooClose(PlayerbotAI* botAI, Player* bot);

bool IsRazorscaleWhirlwindTooClose(PlayerbotAI* botAI, Player* bot);
}

#endif
