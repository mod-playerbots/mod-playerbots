/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYHAZARDS_H
#define PLAYERBOTS_ULDIRONASSEMBLYHAZARDS_H

#include <vector>

#include "EncounterHelpers.h"
#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
bool IronAssemblyMemberMustMove(PlayerbotAI* botAI, Player* member);

bool TryGetIronAssemblyEscapeSpot(PlayerbotAI* botAI, Player* bot,
                                  std::vector<EncounterHelpers::HazardCircle> const& hazards, Position& spot);
void AddIronAssemblyHazards(std::vector<Position> const& centres, float clearance,
                            std::vector<EncounterHelpers::HazardCircle>& hazards);

bool IsIronAssemblyTendrilsEscapeDue(PlayerbotAI* botAI, Player* bot);
bool IsIronAssemblyOverloadEscapeDue(PlayerbotAI* botAI, Player* bot);
bool IsIronAssemblyRuneOfDeathEscapeDue(PlayerbotAI* botAI, Player* bot);
}

#endif
