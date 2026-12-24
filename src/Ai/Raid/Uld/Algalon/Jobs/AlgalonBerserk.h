/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBERSERK_H
#define PLAYERBOTS_ULDALGALONBERSERK_H

#include "AlgalonState.h"

class Creature;
class Group;
class Player;
class PlayerbotAI;
class Unit;

namespace UldAlgalon
{
struct AlgalonBerserkTurn
{
    Player* paladin = nullptr;
    Unit* target = nullptr;
    uint32 tauntId = 0;
    int32 untilMs = 0;
    bool shielded = false;
    bool waitsForPunch = false;

    bool ShieldDue() const;
    bool StandsBy() const;
    bool TauntDue() const;
};

void TrackBerserk(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now);

AlgalonBerserkTurn GetAlgalonBerserkTurn(Player* bot);
bool IsAlgalonBerserkHoldDue(Player* bot);
bool AlgalonTauntsHeld(Player* bot);
bool AlgalonKeepsFromWrath(Player* bot);
bool AlgalonKeepsFromForbearance(Player* bot);
}

#endif
