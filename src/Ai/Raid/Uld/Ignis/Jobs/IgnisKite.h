/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISKITE_H
#define PLAYERBOTS_ULDIGNISKITE_H

#include "IgnisCommon.h"
#include "IgnisState.h"

class Player;

namespace UldIgnis
{
void ElectIgnisDrivenConstruct(IgnisState& state, PlayerbotAI* botAI, Player* tank);

Unit* GetIgnisHeldConstruct(PlayerbotAI* botAI, Player* tank);

Unit* GetIgnisAssignedScorchedGround(PlayerbotAI* botAI, WorldObject const* from, int8 tankIndex);

int8 GetIgnisConstructTankIndex(Player* bot);

Position const& GetIgnisAssignedWaterPool(int8 tankIndex);

Position GetIgnisWaterApproach(Player* tank, Position const& pool);

bool IsIgnisConstructTankDue(PlayerbotAI* botAI, Player* bot);
}

#endif
