/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONKITING_H
#define PLAYERBOTS_ULDALGALONKITING_H

#include <vector>

#include "AlgalonState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldAlgalon
{
enum class AlgalonTauntLine : uint8
{
    Clear,
    Side,
    Blocked,
};

AlgalonTauntLine TauntLine(AlgalonEncounterState const& state, Player* bot, Unit const* constellation, uint32 now,
                           Position& spot);
Player* ElectHandler(Player* bot, AlgalonEncounterState const& state, std::vector<Player*> const& tanks);
void ReleaseKiteHoles(AlgalonEncounterState& state, Player* handler, uint32 now);
bool IsAlgalonConstellationTauntDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonOffTankTauntDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonDarkMatterTankDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonConstellationKiteDue(PlayerbotAI* botAI, Player* bot);

Player* GetAlgalonHandler(PlayerbotAI* botAI);
bool IsAlgalonHandler(Player* bot);
Unit* GetAlgalonHandlerConstellation(Player* bot);
Unit* GetAlgalonOffTankConstellation(Player* bot);
bool GetAlgalonKiteSpot(Player* bot, Unit* constellation, Position& spot);
bool AlgalonKiteBehind(Player* bot, Unit* constellation, Position& spot);
bool AlgalonKitingBehind(Player* bot, Unit* constellation);
AlgalonTauntLine GetAlgalonTauntLine(Player* bot, Unit* constellation, Position& spot);
bool GetAlgalonKeepSpot(Player* bot, Position& spot);
Unit* GetAlgalonLooseDarkMatter(Player* bot);
}

#endif
