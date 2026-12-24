/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONTANKS_H
#define PLAYERBOTS_ULDALGALONTANKS_H

#include <vector>

#include "AlgalonState.h"

class Creature;
class Group;
class Player;
class PlayerbotAI;

namespace UldAlgalon
{
std::vector<Player*> OrderedTanks(Player* bot);
void EnsureSwapPair(Player* bot, Creature* boss, AlgalonEncounterState& state, std::vector<Player*> const& tanks);
bool SwapDue(AlgalonEncounterState const& state, Player* holder, Player* taker, uint32 now);
void CallHumanTank(Group* group, PlayerbotAI* botAI, Creature* boss, AlgalonEncounterState& state, uint32 now);
bool HolderStepsOut(AlgalonEncounterState const& state, uint32 now);
void TrackUnreachable(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now);
bool IsAlgalonThreatRedirectDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonTankPickupDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonYieldBossDue(PlayerbotAI* botAI, Player* bot);

bool AlgalonInOpener(PlayerbotAI* botAI);
Player* GetAlgalonOpenerTank(PlayerbotAI* botAI);
char const* AlgalonThreatRedirectSpell(Player* bot);
Player* GetAlgalonPickupTank(PlayerbotAI* botAI);
bool AlgalonShouldPickUp(Player* bot);
bool AlgalonShouldSwap(Player* bot);
bool AlgalonTakesBossNow(Player* bot);
bool AlgalonYieldsBoss(Player* bot);
Player* AlgalonLoneHolder(PlayerbotAI* botAI);
bool AlgalonOffTankWorking(Player* bot);
}

#endif
