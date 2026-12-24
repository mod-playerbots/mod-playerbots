/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHARDMODE_H
#define PLAYERBOTS_ULDHARDMODE_H

#include "Define.h"

#include <vector>

class Player;
class PlayerbotAI;
class Unit;

bool IsVezaxHardModeActive(PlayerbotAI* botAI);

bool IsIronAssemblyHardModeActive(PlayerbotAI* botAI);

bool IsSteelbreakerEmpowered(PlayerbotAI* botAI);
bool IsSteelbreakerEmpowered(PlayerbotAI* botAI, Unit* steelbreaker, Unit* molgeim, Unit* brundir);

Unit* GetIronAssemblyNextKillTarget(PlayerbotAI* botAI);

bool IsMimironHardModeActive(PlayerbotAI* botAI);

bool IsXT002HardModeActive(PlayerbotAI* botAI);

bool IsXT002HeartbreakActive(Player* bot, Unit* xt002);

bool YoggThorimKeeperActive(PlayerbotAI* botAI);

uint32 YoggKeepersFreedCount(PlayerbotAI* botAI);

#endif
