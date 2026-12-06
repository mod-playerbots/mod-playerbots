/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTENTACLES_H
#define PLAYERBOTS_YOGGSARONTENTACLES_H

#include <vector>

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
std::vector<Unit*> GetYoggSaronChannellingCrushers(PlayerbotAI* botAI);

std::vector<char const*> YoggSaronJudgementSpells(Player* bot);

enum YoggSaronPowerBreakStep : uint32
{
    YOGG_SARON_POWER_BREAK_NONE = 0,
    YOGG_SARON_POWER_BREAK_WALK = 1,
    YOGG_SARON_POWER_BREAK_HIT = 2,
    YOGG_SARON_POWER_BREAK_OUT = 3,
};

YoggSaronPowerBreakStep YoggSaronPowerBreakPlan(PlayerbotAI* botAI, Unit*& crusher, Position& spot);
void UpdateYoggSaronPowerBreak(YoggSaronEncounterState& state, PlayerbotAI* botAI);

std::vector<char const*> YoggSaronPowerBreakStrikes(Player* bot);

bool YoggSaronConstrictorHolding(Unit* unit);

std::vector<Position> GetYoggSaronCrushWedges(PlayerbotAI* botAI, float searchRadius);
bool InYoggSaronCrushWedge(std::vector<Position> const& wedges, float x, float y, float arcDegrees);

std::vector<Position> GetYoggSaronCrusherReaches(PlayerbotAI* botAI, float searchRadius);
bool YoggSaronInCrusherReach(PlayerbotAI* botAI, float radius);

bool YoggSaronCrusherStunHolds(PlayerbotAI* botAI, Unit* crusher);

bool YoggSaronInSwingingCrusherReach(PlayerbotAI* botAI, float slack);

Player* YoggSaronSqueezeVictim(PlayerbotAI* botAI);
}

#endif
