/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONDRAKES_H
#define _PLAYERBOT_SARTHARIONDRAKES_H

#include "SartharionCommon.h"

#include <vector>

namespace OsSartharion
{
struct SartharionEncounterState;

Position const* LandingPositionFor(uint32 entry);

Unit* FindInboundDrake(Player* bot);
Unit* LandingDrake(Player* bot);
float SecondsUntilLanding(Unit* drake);
std::vector<Unit*> LandedDrakes(Player* bot);
Unit* NewestLandedDrake(Player* bot);
Unit* LandedTenebron(Player* bot);
Unit* LandedShadron(Player* bot);
bool TenebronGone(Player* bot);
bool ShadronGone(Player* bot);
bool VesperonGone(Player* bot);
bool EveryDrakeGone(Player* bot);
bool HoldsDrakeBesides(Player* tank, Unit const* except);

Unit* OffTankChargeFor(Player* bot);
Unit* OffTankTauntTarget(Player* bot);
Unit* OffTankAddTauntTarget(Player* bot);
bool OffTankStand(Player* bot, Unit* drake, bool inbound, Position& stand);
Position OffTankAnchor(Player* bot);
void UpdateOffTankChase(SartharionEncounterState& state, Player* bot);

bool BehindDrake(Unit* drake, Position const& point);
bool InDrakeBreath(Unit* drake, Position const& point);

enum class WaveStand : uint8
{
    None,
    Held,
    Walk
};

WaveStand MeleeWaveStand(Player* bot, Position& stand);
}

#endif
