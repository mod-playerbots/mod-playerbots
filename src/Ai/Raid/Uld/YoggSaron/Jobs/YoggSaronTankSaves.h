/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTANKSAVES_H
#define PLAYERBOTS_YOGGSARONTANKSAVES_H

#include <string>
#include <vector>

#include "Define.h"

class Player;
class PlayerbotAI;

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickTankSaves(YoggSaronEncounterState& state, PlayerbotAI* botAI);

bool YoggSaronSavesOwned(PlayerbotAI* botAI);
bool YoggSaronDraggerSaveOpen(Player* member);
bool YoggSaronTankButtonsHeld(PlayerbotAI* botAI);
bool YoggSaronHoldsTankButton(PlayerbotAI* botAI, Player* tank, uint32 spellId);
bool YoggSaronSaveManaShort(PlayerbotAI* botAI);
bool YoggSaronOverdrawsSave(PlayerbotAI* botAI, uint32 spellId);
std::vector<std::string> YoggSaronTankButtonNames();
bool YoggSaronRaidSaveNode(std::string const& name);

std::vector<uint32> YoggSaronTankSaveButtons(PlayerbotAI* botAI);
bool CastYoggSaronTankSave(PlayerbotAI* botAI, std::vector<uint32> const& spellIds);

Player* YoggSaronRaidSaveTarget(PlayerbotAI* botAI, char const*& spell);
bool CastYoggSaronRaidSave(PlayerbotAI* botAI, Player* tank, char const* spell);

uint32 YoggSaronHumanSaveButton(PlayerbotAI* botAI, Player* human);
}

#endif
