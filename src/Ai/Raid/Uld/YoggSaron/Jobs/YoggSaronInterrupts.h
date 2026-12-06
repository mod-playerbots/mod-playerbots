/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONINTERRUPTS_H
#define PLAYERBOTS_YOGGSARONINTERRUPTS_H

#include <vector>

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
std::vector<Unit*> GetYoggSaronInterruptCasters(PlayerbotAI* botAI);

std::vector<char const*> YoggSaronInterruptSpells(Player* bot);
bool YoggSaronCanInterrupt(Player* bot);

std::vector<char const*> YoggSaronInterruptSpellsFor(Player* bot, Unit* caster);

bool YoggSaronInterruptReady(PlayerbotAI* botAI, char const* spell, Unit* caster);

bool YoggSaronInterruptClaimedByOther(Player* bot, Unit* caster);

void YoggSaronNudgeDrainLifeKicker(YoggSaronEncounterState& state, PlayerbotAI* botAI);
}

#endif
