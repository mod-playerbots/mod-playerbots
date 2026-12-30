/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONREALM_H
#define _PLAYERBOT_SARTHARIONREALM_H

#include "SartharionFight.h"

namespace OsSartharion
{
struct SartharionEncounterState;

bool RealmWorthEntering(Player* bot);
Unit* NearestDeathInRealm(Player* bot);
bool PortalSquadMember(Player* bot);
bool PlatformDealer(Player* bot);
bool PlatformHealer(Player* member);

GameObject* TwilightPortalFor(Player* bot);
GameObject* DryEntryPortal(Player* bot);
GameObject* DryExitPortal(Player* bot);
float PortalUseReach(Player* bot, GameObject* portal);
bool LeavesRealm(Player* bot);
bool RealmWaveWait(Player* bot);
bool LeftRealmRecently(Player* bot);

void UpdateTenebronWait(SartharionEncounterState& state, Player* bot);
void UpdateShadronTrip(SartharionEncounterState& state, Player* bot);
void UpdateVesperonTrip(SartharionEncounterState& state, Player* bot);
void UpdateRealmRetreat(SartharionEncounterState& state, Player* bot);
void ElectPortalSquad(SartharionEncounterState& state, Player* bot);
}

#endif
