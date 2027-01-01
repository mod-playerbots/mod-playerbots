/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYSTANDS_H
#define PLAYERBOTS_ULDIRONASSEMBLYSTANDS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

std::optional<Position> MiddleOf(Player* bot, bool healersOnly);
bool FillsRing(Player* bot, Position const& centre);

SoakRune const& SoakRuneOf(Player* bot);
StackSpot const& StackOf(Player* bot);
void EnsureSpreadSlot(IronAssemblyEncounterState& state, Player* bot);

std::optional<CouncilSpot> const& RaidSpotOf(Player* bot);
bool RaidSpotDue(Player* bot);
bool WalkToRaidSpot(RaidWalkAction& walker, Player* bot);
bool OnRuneOfPower(Player* bot);
bool CasterWalking(Player* bot);

bool OnMeleeRune(Player* bot);
bool BehindMeetsRuneOfDeath(Player* bot);
std::optional<Position> MeleeRuneSpot(Player* bot);
bool WalkToMeleeRune(RaidWalkAction& walker, Player* bot);
}

#endif
