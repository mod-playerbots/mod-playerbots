/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONRAIDCOVER_H
#define PLAYERBOTS_ULDMIMIRONRAIDCOVER_H

#include "MimironState.h"

namespace UldMimiron
{
uint8 SacrificeDue(Player* bot);
bool CastSacrifice(Player* bot);

bool RaidDropping(Player* bot);
bool SacrificeHeld(Player* bot);
}

#endif
