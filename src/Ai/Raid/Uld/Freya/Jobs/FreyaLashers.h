/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYALASHERS_H
#define PLAYERBOTS_ULDFREYALASHERS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool Submerged(Unit* lasher);
Unit* WeakestLasher(Player* bot, std::vector<Unit*> const& lashers);
Unit* RangedLasherAim(Player* bot);
bool FinishingPackNear(Player* bot);

bool LasherAboutToBlow(Player* bot);
bool LeaveLasherBlast(RaidWalkAction& walk, Player* bot);
bool OffRangedCamp(Player* bot);
bool GatherAtCamp(RaidWalkAction& walk, Player* bot);
Unit* HeldPackOutOfReach(Player* bot);
bool WalkToHeldPack(RaidWalkAction& walk, Player* bot);
Unit* GiftPastLashers(Player* bot);
bool WalkToGift(RaidWalkAction& walk, Player* bot);
Unit* LashersToNova(Player* bot);
Unit* LashersToTrap(Player* bot);
}

#endif
