/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONDEFENSIVES_H
#define PLAYERBOTS_ULDALGALONDEFENSIVES_H

#include "AlgalonState.h"

namespace UldAlgalon
{
struct AlgalonTankCut
{
    Player* target = nullptr;
    uint32 spellId = 0;
    char const* why = nullptr;
};

void CallHumanTankCut(Player* bot, Creature* boss, AlgalonEncounterState const& state, uint32 now);
AlgalonTankCut GetAlgalonTankCut(Player* bot);
bool CastTankCut(Player* bot);
}

#endif
