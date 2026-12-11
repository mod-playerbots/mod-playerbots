/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONSTARS_H
#define PLAYERBOTS_ULDALGALONSTARS_H

#include <string>

#include "AlgalonState.h"

class Group;
class Player;
class PlayerbotAI;
class Unit;

namespace UldAlgalon
{
void ElectStarTeam(Player* bot, AlgalonEncounterState& state);
float TeamSpeed(AlgalonEncounterState const& state, float measured, uint32 measuredTeam);
int32 FinishFromMs(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star);
char const* StarWindow(Player* bot, Unit* boss, AlgalonEncounterState const& state, uint32 now,
                       AlgalonScanUnit const*& star);
void HoldPetSplash(Group* group, AlgalonEncounterState& state, bool active);
bool IsAlgalonStarTeamDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonStarMarkDue(PlayerbotAI* botAI, Player* bot);

bool IsAlgalonStarTeam(Player* bot);
bool IsAlgalonFinishing(Player* bot, Unit* star);
Unit* GetAlgalonFocusStar(PlayerbotAI* botAI);
Unit* GetAlgalonStarTarget(PlayerbotAI* botAI);
uint8 AlgalonAliveStarCount(PlayerbotAI* botAI);
bool AlgalonStarWithin(PlayerbotAI* botAI, Position const& spot, float radius, ObjectGuid const& except);
}

#endif
