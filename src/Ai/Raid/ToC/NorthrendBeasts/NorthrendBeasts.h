/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCNORTHRENDBEASTS_H
#define PLAYERBOTS_TOCNORTHRENDBEASTS_H

#include "GormokCommon.h"
#include "IcehowlBreath.h"
#include "JormungarsCommon.h"
#include "JormungarsPools.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"

namespace TrialOfTheCrusaderHelpers
{
using ToCNorthrendBeasts::BEASTS_STAGE_GORMOK;
using ToCNorthrendBeasts::BEASTS_STAGE_ICEHOWL;
using ToCNorthrendBeasts::BEASTS_STAGE_WORMS;
using ToCNorthrendBeasts::GetBeastsStageMask;
using ToCNorthrendBeasts::GetBeastsTankRoster;
using ToCNorthrendBeasts::GORMOK_COMBAT_REACH;
using ToCNorthrendBeasts::ICEHOWL_COMBAT_REACH;
using ToCNorthrendBeasts::ICEHOWL_SPREAD_HALF_ARC_DEG;
using ToCNorthrendBeasts::ICEHOWL_SPREAD_HEALER_BEARING_DEG;
using ToCNorthrendBeasts::ICEHOWL_SPREAD_MELEE_ARC_DEG;
using ToCNorthrendBeasts::ICEHOWL_SPREAD_RANGED_MAX;
using ToCNorthrendBeasts::ICEHOWL_SPREAD_RANGED_MIN;
using ToCNorthrendBeasts::IcehowlBreathStepDeg;
using ToCNorthrendBeasts::PushOutOfSlimePools;
using ToCNorthrendBeasts::WORM_MELEE_STACK_CLEARANCE;
using ToCNorthrendBeasts::WORM_MOBILE_COMBAT_REACH;
using ToCNorthrendBeasts::WORM_SPEW_CLEAR_PAD;
using ToCNorthrendBeasts::WORM_SPOT_FLOOR_RADIUS;
using ToCNorthrendBeasts::WORM_STATIONARY_COMBAT_REACH;
using ToCNorthrendBeasts::WORM_SWEEP_CLEARANCE;
using ToCNorthrendBeasts::WormSpewHalfArc;
}

#endif
