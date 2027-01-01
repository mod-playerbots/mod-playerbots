/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONDODGES_H
#define PLAYERBOTS_ULDMIMIRONDODGES_H

#include "MimironActions.h"

namespace UldMimiron
{
bool ShockWaits(Player* bot);
bool ShockDue(Player* bot);
bool DodgeShock(MimironMover& mover, Player* bot);
bool RocketDue(Player* bot);
bool DodgeRocket(MimironMover& mover, Player* bot);
bool MineDue(Player* bot);
bool StepOffMine(MimironMover& mover, Player* bot);
bool FlamesDodgeDue(Player* bot);
bool DodgeFlames(MimironMover& mover, Player* bot);
bool FireBotDue(Player* bot);
bool DodgeFireBot(MimironMover& mover, Player* bot);
bool FrostBombDue(Player* bot);
bool DodgeFrostBomb(MimironMover& mover, Player* bot);
bool BombBotDue(Player* bot);
bool DodgeBombBot(MimironMover& mover, Player* bot);
bool UnreachableDue(Player* bot);
bool StepToUnreachable(MimironMover& mover, Player* bot);

Unit* Phase4MkII(Player* bot);

bool LethalWindow(Player* bot);
bool NearFire(Player* bot);
bool NearFrostBomb(Player* bot);
bool ChargesIntoFrostBomb(Player* bot);
bool NearRocket(Player* bot);
bool NearBombBotBlast(Player* bot);
bool HeldByFire(Player* bot);
}

#endif
