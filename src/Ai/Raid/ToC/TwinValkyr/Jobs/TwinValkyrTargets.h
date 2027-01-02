/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRTARGETS_H
#define PLAYERBOTS_TOCTWINVALKYRTARGETS_H

class PlayerbotAI;
class Unit;

namespace ToCTwinValkyr
{
Unit* GetTwinDpsTarget(PlayerbotAI* botAI);
}

#endif
