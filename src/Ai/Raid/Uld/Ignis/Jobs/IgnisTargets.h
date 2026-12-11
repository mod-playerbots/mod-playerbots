/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISTARGETS_H
#define PLAYERBOTS_ULDIGNISTARGETS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldIgnis
{
Unit* GetIgnisBrittleConstruct(PlayerbotAI* botAI);

bool IsIgnisBrittleAttackDue(PlayerbotAI* botAI, Player* bot);

bool IsIgnisBossAttackDue(PlayerbotAI* botAI, Player* bot);
}

#endif
