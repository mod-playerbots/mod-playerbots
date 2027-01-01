/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTANKS_H
#define PLAYERBOTS_YOGGSARONTANKS_H

#include "YoggSaronWalk.h"
#include <vector>

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

std::vector<Player*> LivingTanks(Player* bot);
bool IsYoggSaronHoldableGuardian(Unit* unit);
bool YoggSaronTankLeavesDraggedMark(Player* bot, Unit* target);
bool YoggSaronHoldableGuardianWithin(Player* bot, float radius);
bool YoggSaronGuardianLoose(Player* bot);
bool YoggSaronGuardianThreatAllows(Player* bot, Unit* guardian, bool holding);

uint32 YoggSaronGuardiansOn(Player* tank);
uint32 YoggSaronPileWeight(Player* tank);
uint32 YoggSaronPileHealedOn(Player* tank);
Position const& YoggSaronPileSpot(Player* tank);
std::vector<float> YoggSaronPileBearings(Player* bot);

bool YoggSaronTankSwapLive(Player* bot, YoggSaronEncounterState const& state);
void ReleaseYoggSaronTankSwap(YoggSaronEncounterState& state, Player* bot);
bool YoggSaronTankShedding(Player* bot);
bool YoggSaronTankWrathHeld(Player* bot);
bool YoggSaronTankRebirthOver(Player* bot);
bool CastYoggSaronTaunt(Player* bot, Unit* guardian);

bool GuardianControlDue(Player* bot);
bool ControlGuardians(YoggSaronFighter& hands, Player* bot);
bool TankStrategiesOff(Player* bot);
bool SetTankStrategies(Player* bot);
bool PileTurnDue(Player* bot);
bool FacePile(Player* bot);
bool VigilanceDue(Player* bot);
bool CastVigilance(Player* bot);
bool TankLayOnHandsDue(Player* bot);
bool CastTankLayOnHands(Player* bot);
bool TankRebirthDue(Player* bot);
bool CastTankRebirth(Player* bot);
}

#endif
