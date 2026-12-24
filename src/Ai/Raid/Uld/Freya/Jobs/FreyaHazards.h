/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAHAZARDS_H
#define PLAYERBOTS_ULDFREYAHAZARDS_H

#include "FreyaCommon.h"

namespace UldFreya
{
std::vector<Position> GetFreyaNatureBombPositions(Player* bot, float searchRadius);

bool FreyaWalkCrossesNatureBomb(Position const& from, Position const& to, std::vector<Position> const& bombs,
                                float clearance);

std::vector<Position> GetFreyaSunBeamPositions(PlayerbotAI* botAI, float searchRadius);

std::vector<EncounterHelpers::HazardCircle> GetFreyaEscapeHazards(PlayerbotAI* botAI, float searchRadius);

std::vector<EncounterHelpers::HazardCircle> BuildFreyaEscapeHazards(std::vector<Position> const& bombs,
                                                                    std::vector<Position> const& beams,
                                                                    std::vector<Position> const& lashers = {});

std::vector<Position> GetFreyaEscapeLasherPositions(PlayerbotAI* botAI, float searchRadius);

Position FindFreyaStaticFloorSpot(Player* bot, std::vector<EncounterHelpers::HazardCircle> const& hazards,
                                  float maxRadius, Position const* preferNear,
                                  std::function<bool(float, float)> const& accept);

Unit* GetFreyaSunbeamTarget(Unit* boss);

Position const* GetFreyaBeamEscapeBias(PlayerbotAI* botAI);

Position StepOffNatureBombs(Player* bot, std::vector<Position> const& bombs);

bool IsFreyaNearNatureBombDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaTankNatureBombDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaUnstableSunBeamDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaSunbeamStepDue(PlayerbotAI* botAI, Player* bot);
}

#endif
