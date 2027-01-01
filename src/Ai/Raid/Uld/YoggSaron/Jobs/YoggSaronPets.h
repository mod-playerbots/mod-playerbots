/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPETS_H
#define PLAYERBOTS_YOGGSARONPETS_H

#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
bool PetGuardDue(Player* bot);
bool GuardPets(Player* bot);
bool PetSummonDue(Player* bot);
bool SummonPet(Player* bot);
bool PetAutocastOff(Player* bot);
}

#endif
