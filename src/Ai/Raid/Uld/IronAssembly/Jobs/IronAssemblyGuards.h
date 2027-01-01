/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYGUARDS_H
#define PLAYERBOTS_ULDIRONASSEMBLYGUARDS_H

#include "IronAssemblyCommon.h"
#include <string>
#include <vector>

namespace UldIronAssembly
{
bool OwnsTargets(Player* bot);
bool HazardMove(Player* bot);
bool BrundirHazard(Player* bot);
bool MeltdownCarrierAway(Player* bot);
bool TankDefensiveHeld(Player* bot);
std::vector<std::string> IronAssemblyHeldTankDefensiveNames();
bool TankPinned(Player* bot);
bool HealerStands(Player* bot);
bool AddDotHeld(Player* bot);

bool HoldsDpsCooldown(Player* bot, Action* action, RaidSplashCache& splash);
bool HoldsTaunt(Player* bot, Action* action, RaidSplashCache& splash);
bool HoldsAreaThreat(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
