/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALETARGETS_H
#define PLAYERBOTS_ULDRAZORSCALETARGETS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldRazorscale
{
Unit* GetRazorscaleAddKillTarget(PlayerbotAI* botAI);

Unit* GetRazorscaleKillTarget(PlayerbotAI* botAI);

bool IsRazorscaleKillTargetDue(PlayerbotAI* botAI, Player* bot);

bool IsRazorscalePetControlDue(PlayerbotAI* botAI, Player* bot);
}

#endif
