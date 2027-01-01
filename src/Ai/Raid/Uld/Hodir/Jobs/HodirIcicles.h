/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRICICLES_H
#define PLAYERBOTS_ULDHODIRICICLES_H

#include "HodirWalk.h"

namespace UldHodir
{
std::vector<HazardCircle> IcicleHazards(Player* bot, IcicleBerth berth);
bool ClearOf(Position const& spot, std::vector<HazardCircle> const& hazards);
bool WalkCrossesIcicle(Player* bot, Position const& dest, IcicleBerth berth);
bool TargetBehindIcicle(Player* bot);
bool BehindIsInIcicle(Player* bot);

Creature* ShelterOf(Player* bot);
bool InLandedShelter(Player* bot);
bool ShelterWalkDue(Player* bot);
bool RunToShelter(RaidWalkAction& act, Player* bot);

bool IcicleDodgeDue(Player* bot);
bool DodgeIcicle(RaidWalkAction& act, Player* bot);
}

#endif
