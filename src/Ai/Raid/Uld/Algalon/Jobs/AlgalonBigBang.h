/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBIGBANG_H
#define PLAYERBOTS_ULDALGALONBIGBANG_H

#include "AlgalonState.h"

namespace UldAlgalon
{
void CallBigBang(Group* group, Creature* boss, AlgalonEncounterState& state, bool castStarted);
Player* ElectDisperser(Group* group, int32 castByMs, Player* except);
void ElectBigBangSoakers(Player* bot, Creature* boss, AlgalonEncounterState& state);
void KeepBigBangSoaker(Group* group, AlgalonEncounterState& state);
void CallHumanSoak(Group* group, Creature* boss, AlgalonEncounterState& state);

bool AlgalonDispersionSoak(Player* bot);
bool AlgalonStaysOut(Player* bot);
Player* GetAlgalonBigBangSoaker(Player* bot);

bool IsAlgalonBigBangSoakDue(Player* bot);
bool SoakBigBang(Player* bot);
bool IsAlgalonBigBangExternalDue(Player* bot);
bool CastSoakerExternal(Player* bot);
bool IsAlgalonSoakerPrepDue(Player* bot);
bool CastSoakerPrep(Player* bot);
bool IsAlgalonSoakerRescueDue(Player* bot);
bool CastSoakerRescue(Player* bot);
}

#endif
