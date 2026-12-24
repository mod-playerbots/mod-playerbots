/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSTHREAT_H
#define PLAYERBOTS_TOCJORMUNGARSTHREAT_H

#include "JormungarsCommon.h"

namespace ToCNorthrendBeasts
{
Unit* GetWormRedirectTarget(PlayerbotAI* botAI, Player*& holder);

bool IsWormThreatBraked(PlayerbotAI* botAI, Unit* unit);
bool IsWormThreatBraking(PlayerbotAI* botAI);
bool IsWormThreatBrakedNear(PlayerbotAI* botAI, Position const& at, float range);
void UpdateWormBrake(PlayerbotAI* botAI, JormungarsState& state);
}

#endif
