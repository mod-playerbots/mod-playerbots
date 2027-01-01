/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONARMY_H
#define PLAYERBOTS_YOGGSARONARMY_H

#include "YoggSaronArmyTurn.h"
#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronElectArmy(YoggSaronEncounterState& state, std::vector<Player*> const& members,
                        YoggSaronArmyTurn::Moment moment);

bool YoggSaronArmyElected(Player* bot);
bool YoggSaronArmyAhead(Player* bot);
bool YoggSaronSpendsRunes(uint32 spellId);
bool YoggSaronArmyHolds(Unit* guardian);

bool ArmyDue(Player* bot);
bool RaiseArmy(Player* bot);
}

#endif
