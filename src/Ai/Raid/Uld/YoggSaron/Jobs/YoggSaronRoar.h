/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONROAR_H
#define PLAYERBOTS_YOGGSARONROAR_H

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

namespace UldYoggSaron
{
bool YoggSaronRoarExpected(Player* bot);
bool YoggSaronRoarCasting(Player* bot);
Player* YoggSaronRoarPaladin(Player* bot);
bool YoggSaronRoarAuraHeld(Player* bot);
void YoggSaronTickRoar(YoggSaronEncounterState& state, Player* bot);

bool RoarAuraDue(Player* bot);
bool CastRoarAura(Player* bot);
bool RoarMasteryDue(Player* bot);
bool PressRoarMastery(Player* bot);
}

#endif
