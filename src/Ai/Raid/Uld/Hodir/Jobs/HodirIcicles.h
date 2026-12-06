/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRICICLES_H
#define PLAYERBOTS_ULDHODIRICICLES_H

#include <vector>

#include "EncounterHelpers.h"
#include "Position.h"

class Creature;
class Player;
class PlayerbotAI;

namespace UldHodir
{
Creature* GetHodirShelter(PlayerbotAI* botAI, Player* bot);

float GetHodirShelterPark(Creature* shelter);
float GetHodirShelterRelease(Creature* shelter);

bool IsHodirInLandedShelter(PlayerbotAI* botAI, Player* bot);

bool IsHodirShelterWalkDue(PlayerbotAI* botAI, Player* bot);
bool IsHodirIcicleDodgeDue(PlayerbotAI* botAI, Player* bot);
Position FindHodirDodgeSpot(PlayerbotAI* botAI, Player* bot,
                            std::vector<EncounterHelpers::HazardCircle> const& hazards);
}

#endif
