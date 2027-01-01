/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISTARGETS_H
#define PLAYERBOTS_ULDIGNISTARGETS_H

#include "IgnisCommon.h"

namespace UldIgnis
{
Unit* BrittlePick(Player* bot);
bool ShatterBrittle(RaidTankAction& act, Player* bot);

Unit* BossPick(Player* bot);
bool AttackBoss(RaidTankAction& act, Player* bot);

Player* SlagPotPatient(Player* bot);
bool HealSlagPot(Player* bot);
}

#endif
