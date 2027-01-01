/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONCORE_H
#define PLAYERBOTS_ULDMIMIRONCORE_H

#include "MimironActions.h"
#include "MimironState.h"

namespace UldMimiron
{
Player* CoreCarrier(Player* bot);
void LatchCoreCarrier(MimironFightState& state, Player* bot);
bool CoreFetchDue(Player* bot);
bool CoreRunDue(Player* bot);
bool CoreLanding(Player* bot);
bool RunCore(MimironMover& mover, Player* bot);
}

#endif
