/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTANKSAVES_H
#define PLAYERBOTS_YOGGSARONTANKSAVES_H

#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickTankSaves(YoggSaronEncounterState& state, Player* bot);
uint32 YoggSaronTankCutMs(Player* tank);
bool YoggSaronSavesOwned(Player* bot);
bool YoggSaronDraggerSaveOpen(Player* member);
bool YoggSaronTankButtonsHeld(Player* bot);
bool YoggSaronHoldsTankButton(Player* bot, Player* tank, uint32 spellId);
bool YoggSaronSaveManaShort(Player* bot);
bool YoggSaronOverdrawsSave(Player* bot, uint32 spellId);
std::vector<std::string> YoggSaronTankButtonNames();
bool YoggSaronRaidSaveNode(std::string const& name);
uint32 YoggSaronHumanSaveButton(Player* bot, Player* human);

bool TankSaveDue(Player* bot);
bool PressTankSave(Player* bot);
bool RaidSaveDue(Player* bot);
bool CastRaidSave(Player* bot);
}

#endif
