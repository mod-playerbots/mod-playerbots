/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSFLAMES_H
#define PLAYERBOTS_TOCJARAXXUSFLAMES_H

#include <vector>

#include "EncounterHelpers.h"
#include "JaraxxusState.h"

namespace ToCJaraxxus
{
void AddFlameHazards(Player* bot, JaraxxusScan const& scan, std::vector<EncounterHelpers::HazardCircle>& hazards);
JaraxxusFlameRole GetJaraxxusFlameRole(Player* bot);
float GetLegionFlameCarrierHeading(Player* bot);
bool DeriveLegionFlameSpot(Player* bot, JaraxxusFlameRole role, float heading, Position& spot);
bool IsLegionFlameSpotClear(PlayerbotAI* botAI, Position const& spot);
bool LegionFlameCrossesPath(Player* bot, Position const& to);
bool DeriveLegionFlameDetour(Player* bot, Position const& anchor, float maxStep, Position& spot);
bool JaraxxusAnyLegionFlame(PlayerbotAI* botAI);
bool JaraxxusFlameNear(PlayerbotAI* botAI);
}

#endif
