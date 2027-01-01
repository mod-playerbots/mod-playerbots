/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONMULTIPLIERS_H
#define _PLAYERBOT_SARTHARIONMULTIPLIERS_H

#include "RaidSplash.h"

class Action;
class Player;

namespace OsSartharion
{
bool VetoMainTankTarget(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoOffTankTaunts(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoRearFlank(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoBossReach(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoForbearance(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoThreat(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoTormentedHealer(Player* bot, Action* action, RaidSplashCache& splash);
bool VetoWhelpSplash(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
