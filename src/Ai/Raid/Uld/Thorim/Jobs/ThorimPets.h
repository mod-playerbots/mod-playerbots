/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMPETS_H
#define PLAYERBOTS_ULDTHORIMPETS_H

#include <vector>

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
bool ThorimStrayPets(PlayerbotAI* botAI, Player* bot, std::vector<Unit*>& out);

void ThorimRecallPet(Player* bot, Unit* pet);

Unit* ThorimPetUnreachableBy(Unit* pet);

bool ThorimUnreachablePets(PlayerbotAI* botAI, Player* bot, std::vector<Unit*>& out);

void ThorimRecallUnreachablePet(Player* bot, Unit* pet);

bool ThorimPetsOffRingSlot(PlayerbotAI* botAI, Player* bot, std::vector<Unit*>& out);

void ThorimSendPetToRingSlot(PlayerbotAI* botAI, Player* bot, Unit* pet);
}

#endif
