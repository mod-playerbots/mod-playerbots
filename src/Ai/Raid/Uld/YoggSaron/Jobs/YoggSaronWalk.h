/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONWALK_H
#define PLAYERBOTS_YOGGSARONWALK_H

#include "YoggSaronCommon.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
bool YoggSaronWalkMakingProgress(PlayerbotAI* botAI, char const* node, Position const& destination);
bool YoggSaronWalkGaveUp(Player* bot, char const* node, Position const& destination);

void YoggSaronReleaseStalledWalk(PlayerbotAI* botAI);
}

#endif
