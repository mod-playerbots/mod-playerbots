/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBERSERK_H
#define PLAYERBOTS_ULDALGALONBERSERK_H

#include "AlgalonState.h"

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

    bool ShieldDue() const { return paladin && !shielded; }
    bool StandsBy() const { return paladin && shielded && untilMs <= ULDUAR_ALGALON_BERSERK_STAND_BY_MS; }
    bool TauntDue() const { return paladin && untilMs <= ULDUAR_ALGALON_BERSERK_TAUNT_LEAD_MS && !waitsForPunch; }
};

void TrackBerserk(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now);

bool IsAlgalonBerserkHoldDue(Player* bot);
bool HoldThroughBerserk(Player* bot);
bool AlgalonTauntsHeld(Player* bot);
bool AlgalonKeepsFromWrath(Player* bot);
bool AlgalonKeepsFromForbearance(Player* bot);
}

#endif
