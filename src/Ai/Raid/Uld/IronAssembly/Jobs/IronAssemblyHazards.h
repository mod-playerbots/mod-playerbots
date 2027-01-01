/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYHAZARDS_H
#define PLAYERBOTS_ULDIRONASSEMBLYHAZARDS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
bool MustMove(Player* bot, Player* member);

bool InTendrils(Player* bot);
bool InOverload(Player* bot);
bool NearRuneOfDeath(Player* bot);

bool EscapeTendrils(RaidWalkAction& walker, Player* bot);
bool EscapeOverload(RaidWalkAction& walker, Player* bot);
bool EscapeRunes(RaidWalkAction& walker, Player* bot);
}

#endif
