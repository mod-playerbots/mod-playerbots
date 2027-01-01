/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONTARGETS_H
#define PLAYERBOTS_ULDALGALONTARGETS_H

#include "ObjectGuid.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldAlgalon
{
void AppendAlgalonTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions);
bool AlgalonMayDamage(Player* bot, Unit* target);
}

#endif
