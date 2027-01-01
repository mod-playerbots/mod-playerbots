/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONSTARS_H
#define PLAYERBOTS_ULDALGALONSTARS_H

#include "AlgalonState.h"

namespace UldAlgalon
{
enum class StarPick : uint8
{
    Other,
    Deadline,
    Pair,
    Leftover,
    Under
};

void ElectStarTeam(Player* bot, AlgalonEncounterState& state);
float TeamSpeed(AlgalonEncounterState const& state, float measured, uint32 measuredTeam);
int32 FinishFromMs(AlgalonEncounterState const& state, Group* group, AlgalonScanUnit const& star);
StarPick PickStar(Player* bot, Unit* boss, AlgalonEncounterState const& state, uint32 now,
                  AlgalonScanUnit const*& star);
void HoldPetSplash(Group* group, AlgalonEncounterState& state, bool active);

bool IsAlgalonStarTeamDue(Player* bot);
bool AttackStar(RaidTankAction& self, Player* bot);
bool IsAlgalonStarMarkDue(Player* bot);
bool MarkStar(Player* bot);

bool IsAlgalonStarTeam(Player* bot);
bool IsAlgalonFinishing(Player* bot, Unit* star);
bool IsAlgalonUnderStar(Player* bot, Unit* star);
Unit* GetAlgalonStarTarget(Player* bot);
uint8 AlgalonAliveStarCount(Player* bot);
bool AlgalonStarWithin(Player* bot, Position const& spot, float radius, ObjectGuid const& except);
}

#endif
