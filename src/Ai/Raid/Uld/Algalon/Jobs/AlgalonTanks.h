/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONTANKS_H
#define PLAYERBOTS_ULDALGALONTANKS_H

#include "AlgalonState.h"

namespace UldAlgalon
{
std::vector<Player*> OrderedTanks(Player* bot);
void EnsureSwapPair(Player* bot, Creature* boss, AlgalonEncounterState& state, std::vector<Player*> const& tanks);
bool SwapDue(AlgalonEncounterState const& state, Player* holder, Player* taker, uint32 now);
void CallHumanTank(Player* bot, Creature* boss, AlgalonEncounterState& state, uint32 now);
bool HolderStepsOut(AlgalonEncounterState const& state, uint32 now);
void TrackUnreachable(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now);

bool IsAlgalonThreatRedirectDue(Player* bot);
Player* RedirectTank(Player* bot);
Unit* RedirectBoss(Player* bot);
bool IsAlgalonTankPickupDue(Player* bot);
bool AlgalonShouldSwap(Player* bot);
bool TakeBoss(RaidTankAction& self, Player* bot);
bool IsAlgalonYieldBossDue(Player* bot);
bool YieldBoss(Player* bot);

Player* GetAlgalonPickupTank(Player* bot);
bool AlgalonTakesBossNow(Player* bot);
bool AlgalonYieldsBoss(Player* bot);
Player* AlgalonLoneHolder(Player* bot);
bool AlgalonOffTankWorking(Player* bot);
}

#endif
