/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESSTATE_H
#define _PLAYERBOT_DRAKESSTATE_H

#include "DrakesCommon.h"
#include "ObjectGuid.h"

class Player;
class PlayerbotAI;

namespace OsDrakes
{
struct DrakesEncounterState
{
    uint32 fightStartMs = 0;
    uint32 refreshedMs = 0;

    bool shadronSquadElected = false;
    bool vesperonSquadElected = false;
    GuidUnorderedSet shadronSquad;
    GuidUnorderedSet vesperonSquad;

    bool offTankWarned = false;
};

DrakesEncounterState const* DrakesStateOf(Player* bot, SoloDrake drake);

void TickTenebron(PlayerbotAI* botAI);
void TickShadron(PlayerbotAI* botAI);
void TickVesperon(PlayerbotAI* botAI);

void ResetDrakesEncounter(PlayerbotAI* botAI);
}

#endif
