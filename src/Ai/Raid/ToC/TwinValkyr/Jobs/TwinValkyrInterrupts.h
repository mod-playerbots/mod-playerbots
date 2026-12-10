/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRINTERRUPTS_H
#define PLAYERBOTS_TOCTWINVALKYRINTERRUPTS_H

class Player;
class PlayerbotAI;
class Unit;

namespace ToCTwinValkyr
{
char const* TwinReadyInterrupt(Player* bot, Unit* twin);
bool IsTwinPactInterrupter(PlayerbotAI* botAI, Unit* twin);
}

#endif
