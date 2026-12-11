/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMTARGETS_H
#define PLAYERBOTS_ULDTHORIMTARGETS_H

#include <vector>

#include "ThorimCommon.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
struct ThorimEncounterTargets
{
    std::vector<Unit*> acolytes;
    std::vector<Unit*> evokers;
    std::vector<Unit*> champions;
    std::vector<Unit*> warbringers;
    std::vector<Unit*> commoners;
    std::vector<Unit*> guards;
    std::vector<Unit*> trash;
    Unit* colossus = nullptr;
    Unit* runeGiant = nullptr;
};

void GatherThorimEncounterTargets(PlayerbotAI* botAI, ThorimEncounterTargets& out);

bool ThorimDpsTargetAllowed(PlayerbotAI* botAI, Unit* target);

Unit* GetThorimDpsTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget);

bool ThorimHasDpsTarget(PlayerbotAI* botAI, Player* bot);

void ThorimClearStaleMarks(PlayerbotAI* botAI, Player* bot);

bool IsThorimDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
}

#endif
