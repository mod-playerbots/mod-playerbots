/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTENTACLES_H
#define PLAYERBOTS_YOGGSARONTENTACLES_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

bool YoggSaronConstrictorHolding(Unit* unit);
bool YoggSaronCrusherStunHolds(Player* bot, Unit* crusher);

std::vector<Position> GetYoggSaronCrushWedges(Player* bot, float searchRadius);
bool InYoggSaronCrushWedge(std::vector<Position> const& wedges, float x, float y, float arcDegrees);
std::vector<Position> GetYoggSaronCrusherReaches(Player* bot, float searchRadius);
bool YoggSaronInCrusherReach(Player* bot, float radius);
bool YoggSaronInSwingingCrusherReach(Player* bot, float slack);

bool JudgementDue(Player* bot);
bool JudgeCrusher(Player* bot);
void UpdateYoggSaronPowerBreak(YoggSaronEncounterState& state, Player* bot);
bool PowerBreakDue(Player* bot);
bool BreakPower(YoggSaronFighter& legs, Player* bot);
bool SqueezeEscapeDue(Player* bot);
bool EscapeSqueeze(Player* bot);
bool SqueezeRescueDue(Player* bot);
bool RescueSqueezed(Player* bot);
}

#endif
