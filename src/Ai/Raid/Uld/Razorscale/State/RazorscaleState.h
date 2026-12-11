/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALESTATE_H
#define PLAYERBOTS_ULDRAZORSCALESTATE_H

#include "ObjectGuid.h"

#include <ctime>
#include <unordered_map>

class Player;
class PlayerbotAI;

namespace UldRazorscale
{
struct RazorscaleInstanceState
{
    std::unordered_map<ObjectGuid, std::time_t> lastRoleSwapTime;
};

RazorscaleInstanceState const* RazorscaleStateOf(PlayerbotAI* botAI);

void NoteRazorscaleRoleSwap(Player* bot);

void TickRazorscale(PlayerbotAI* botAI);
}

#endif
