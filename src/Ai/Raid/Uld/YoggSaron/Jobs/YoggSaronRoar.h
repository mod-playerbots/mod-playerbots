/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONROAR_H
#define PLAYERBOTS_YOGGSARONROAR_H

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
bool YoggSaronRoarExpected(PlayerbotAI* botAI);
bool YoggSaronRoarCasting(PlayerbotAI* botAI);

Player* YoggSaronRoarPaladin(PlayerbotAI* botAI);

bool YoggSaronRoarAuraHeld(PlayerbotAI* botAI);

void YoggSaronTickRoar(YoggSaronEncounterState& state, PlayerbotAI* botAI);
}

#endif
