/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONKITING_H
#define PLAYERBOTS_ULDALGALONKITING_H

#include "AlgalonState.h"

namespace UldAlgalon
{
enum class AlgalonTauntLine : uint8
{
    Clear,
    Side,
    Blocked,
};
AlgalonTauntLine TauntLine(AlgalonEncounterState const& state, Player* bot, Unit const* constellation, uint32 now,
                           Position* side = nullptr);

Player* ElectHandler(Player* bot, AlgalonEncounterState const& state, std::vector<Player*> const& tanks);
void ReleaseKiteHoles(AlgalonEncounterState& state, Player* handler, uint32 now);
Creature* GetAlgalonHandlerConstellation(Player* bot);
bool AlgalonHandlerKites(Player* bot);

bool IsAlgalonConstellationTauntDue(Player* bot);
bool TauntConstellation(RaidTankAction& self, Player* bot);
bool IsAlgalonOffTankTauntDue(Player* bot);
bool TauntOffHealer(Player* bot);
bool IsAlgalonDarkMatterTankDue(Player* bot);
bool TankDarkMatter(RaidTankAction& self, Player* bot);
bool IsAlgalonConstellationKiteDue(Player* bot);
bool KiteConstellation(RaidWalkAction& self, Player* bot, Position& walk);
}

#endif
