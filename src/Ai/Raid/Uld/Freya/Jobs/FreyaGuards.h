/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAGUARDS_H
#define PLAYERBOTS_ULDFREYAGUARDS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool FreyaUp(Player* bot);
bool OwnsTargets(Player* bot);
bool TargetsLasher(Player* bot);
bool TargetsGift(Player* bot);
bool TargetOnOtherTank(Player* bot);
bool MeleeNearBomb(Player* bot);
bool ReachEndsInBlast(Player* bot);
bool BehindEndsInBlast(Player* bot);
bool ReachEndsInKite(Player* bot);
bool BehindEndsInKite(Player* bot);

bool VetoTrioFinisher(Player* bot, Action* action, RaidSplashCache& cache);
bool VetoAoeOnFinishingPack(Player* bot, Action* action, RaidSplashCache& cache);
bool VetoExplosiveTrap(Player* bot, Action* action, RaidSplashCache& cache);
bool VetoArmyRunes(Player* bot, Action* action, RaidSplashCache& cache);
bool VetoHeldExternal(Player* bot, Action* action, RaidSplashCache& cache);
bool VetoCastIntoTremor(Player* bot, Action* action, RaidSplashCache& cache);
}

#endif
