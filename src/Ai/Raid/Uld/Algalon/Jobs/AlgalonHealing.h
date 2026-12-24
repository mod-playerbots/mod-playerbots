/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONHEALING_H
#define PLAYERBOTS_ULDALGALONHEALING_H

#include "AlgalonState.h"

class Creature;
class Player;
class PlayerbotAI;

namespace UldAlgalon
{
void EnsureTankHealers(Player* bot, Creature* boss, AlgalonEncounterState& state);
bool IsAlgalonTankHealCriticalDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonTankHealDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonTankBeaconDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonHealerFirstDue(PlayerbotAI* botAI, Player* bot);

bool IsAlgalonTankHealer(Player* bot);
struct AlgalonHealPick
{
    Player* target = nullptr;
    bool critical = false;
    bool raid = false;
    bool splash = false;
};
AlgalonHealPick GetAlgalonTankHealPick(PlayerbotAI* botAI);
AlgalonHealPick GetAlgalonHealerFirstPick(PlayerbotAI* botAI);
char const* GetAlgalonHealSpell(PlayerbotAI* botAI, AlgalonHealPick const& pick);
Player* GetAlgalonBeaconTarget(PlayerbotAI* botAI);
}

#endif
