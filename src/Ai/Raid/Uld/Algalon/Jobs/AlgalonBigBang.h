/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBIGBANG_H
#define PLAYERBOTS_ULDALGALONBIGBANG_H

#include "AlgalonState.h"

class Creature;
class Group;
class Player;
class PlayerbotAI;

namespace UldAlgalon
{
void CallBigBang(Group* group, Creature* boss, AlgalonEncounterState& state, bool castStarted);
Player* ElectDisperser(Group* group, int32 castByMs, Player* except);
void ElectBigBangSoakers(Player* bot, Creature* boss, AlgalonEncounterState& state);
void KeepBigBangSoaker(Player* bot, AlgalonEncounterState& state);
void CallHumanSoak(Group* group, Creature* boss, AlgalonEncounterState& state);
bool IsAlgalonBigBangSoakDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonBigBangExternalDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonSoakerPrepDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonSoakerRescueDue(PlayerbotAI* botAI, Player* bot);

Player* GetAlgalonRescueTarget(PlayerbotAI* botAI);
char const* GetAlgalonSoakerExternal(PlayerbotAI* botAI, Player* soaker);
char const* GetAlgalonSoakerPrep(PlayerbotAI* botAI, Player* soaker);
char const* GetAlgalonRescueSpell(PlayerbotAI* botAI, Player* soaker);
bool AlgalonDispersionSoak(Player* bot);
bool AlgalonStaysOut(Player* bot);
bool AlgalonTankCaughtOut(Player* bot);
bool AlgalonCanDisperse(Player* bot);
Player* GetAlgalonBigBangSoaker(PlayerbotAI* botAI);
Player* GetAlgalonBigBangBackup(PlayerbotAI* botAI);
}

#endif
