/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSHEALING_H
#define PLAYERBOTS_TOCJARAXXUSHEALING_H

#include "JaraxxusState.h"

namespace ToCJaraxxus
{
uint32 IncinerateAbsorbLeft(Unit* unit);
Unit* IncinerateFleshTargetFor(Player* bot);
Unit* GetIncinerateFleshTarget(PlayerbotAI* botAI);
}

#endif
