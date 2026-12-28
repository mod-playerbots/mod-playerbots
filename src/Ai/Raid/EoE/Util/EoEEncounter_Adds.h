/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEENCOUNTER_ADDS_H
#define PLAYERBOTS_EOEENCOUNTER_ADDS_H

#include "EoEEncounter_Malygos.h"

namespace EyeOfEternity
{
bool IsSafelySheltered(Player* bot);
std::vector<Unit*> OpenBubbles(Player* bot);
bool OwesBubble(Player* bot);
bool SeekBubble(RaidWalkAction& act, Player* bot);

bool SurgeUp(Player* bot);
RowAction AvoidSurge();

bool OwesDisk(Player* bot);
RowAction BoardDisk();
bool RideDisk(RaidTankAction& act, Player* bot);

bool FightAdds(RaidTankAction& act, Player* bot);
bool AimsAtScion(Player* bot, Action* action, RaidSplashCache& splash);
bool OwesSteal(Player* bot);
bool StealHaste(Player* bot);

bool HoldsSummons(Player* bot);
char const* SummonForLord(Player* bot);
bool SummonOnLord(Player* bot);
}

#endif
