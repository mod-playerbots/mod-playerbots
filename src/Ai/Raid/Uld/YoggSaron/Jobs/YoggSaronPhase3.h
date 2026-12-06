/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPHASE3_H
#define PLAYERBOTS_YOGGSARONPHASE3_H

#include "YoggSaronCommon.h"

class Creature;
class GameObject;
class Pet;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
Position const& YoggSaronPhaseThreeSpot(Player* bot);

bool YoggSaronPhaseThreeStationReaches(Player* bot, Unit* target);

Unit* YoggSaronPetFallbackTarget(PlayerbotAI* botAI, Creature* pet);

Unit* YoggSaronPhase3PetLeftover(PlayerbotAI* botAI);
Unit* YoggSaronPhase3PetYogg(PlayerbotAI* botAI, Creature* pet);
bool YoggSaronPetLeftoverSpent(PlayerbotAI* botAI, Unit* tentacle);

Unit* YoggSaronMortalStrikeTarget(PlayerbotAI* botAI, char const*& reason);

char const* YoggSaronWarlockSummon(PlayerbotAI* botAI);
char const* YoggSaronPetAutocastOff(Pet* pet);

char const* YoggSaronPhase3YoggDot(PlayerbotAI* botAI, Unit*& yogg);

bool YoggSaronPhase3UnderBurnLine(PlayerbotAI* botAI);
bool YoggSaronPhase3Burn(PlayerbotAI* botAI);

bool YoggSaronGazeActive(PlayerbotAI* botAI);
bool YoggSaronOutsideGaze(Player* bot, Unit* yogg, Unit* target);

bool YoggSaronPhase3LustWanted(PlayerbotAI* botAI);
bool YoggSaronPhase3LustReady(PlayerbotAI* botAI);
}

#endif
