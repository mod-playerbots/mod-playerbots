/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSHARE_H
#define PLAYERBOTS_YOGGSARONSHARE_H

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

namespace UldYoggSaron
{
bool YoggSaronIllusionTentacleAllowed(Player* bot, Unit* tentacle);
bool YoggSaronIllusionStaged(Player* bot);
Position const* YoggSaronIllusionStageSpot(Player* bot);
void YoggSaronTickIllusionShare(YoggSaronEncounterState& state, Player* bot);
}

#endif
