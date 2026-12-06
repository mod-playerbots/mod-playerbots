/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONREALM_H
#define _PLAYERBOT_SARTHARIONREALM_H

#include "SartharionCommon.h"

#include <vector>

class GameObject;

namespace OsSartharion
{
struct SartharionEncounterState;

bool AcolyteUp(Player* bot);
bool TwilightRealmWorthEntering(Player* bot);
GameObject* TwilightPortalFor(Player* bot);
bool RetreatsFromRealm(Player* bot);
std::vector<uint32> const& RealmAddsWorthKilling(Player* bot);
Unit* NearestDeathInRealm(Player* bot);
bool PortalSquadMember(Player* bot);
bool PlatformDealer(Player* bot);
bool PlatformHealer(Player* member);
bool LastPlatformHealer(Player* bot);
bool TwilightAddsAlive(Player* bot);
bool TwilightRealmWaveWait(Player* bot);
float PortalUseReach(Player* bot, GameObject* portal);

void UpdateTenebronWait(SartharionEncounterState& state, Player* bot);
void UpdateShadronTrip(SartharionEncounterState& state, Player* bot);
void UpdateVesperonTrip(SartharionEncounterState& state, Player* bot);
void UpdateSquadShort(SartharionEncounterState& state, Player* bot);
void UpdateRealmRetreat(SartharionEncounterState& state, Player* bot);
void ElectPortalSquad(SartharionEncounterState& state, Player* bot);
}

#endif
