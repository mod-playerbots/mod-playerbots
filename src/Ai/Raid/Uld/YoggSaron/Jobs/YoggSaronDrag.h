/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONDRAG_H
#define PLAYERBOTS_YOGGSARONDRAG_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
bool YoggSaronDraggerWrathHeld(Player* bot);
bool YoggSaronBeaconImmunityHeld(Player* bot);
bool YoggSaronBeaconHunterHold(Player* bot);
bool YoggSaronBeaconBearHeld(Player* bot);

bool BeaconDragDue(Player* bot);
bool DragMark(YoggSaronFighter& legs, Player* bot);
bool BeaconStageDue(Player* bot);
bool WalkToBeaconStage(YoggSaronWalker& legs, Player* bot);
bool BearFormDue(Player* bot);
bool TakeBearForm(Player* bot);
bool BeaconButtonDue(Player* bot);
bool PressBeaconButton(Player* bot);
bool BeaconExternalDue(Player* bot);
bool CastBeaconExternal(Player* bot);
}

#endif
