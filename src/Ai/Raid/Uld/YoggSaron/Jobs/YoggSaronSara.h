/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSARA_H
#define PLAYERBOTS_YOGGSARONSARA_H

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
struct YoggSaronHandover
{
    bool active = false;
    bool clearing = false;
};

YoggSaronHandover YoggSaronHandoverState(PlayerbotAI* botAI);
bool YoggSaronHandoverChased(Player* bot);
bool YoggSaronHandoverBackLine(PlayerbotAI* botAI);
Position const& YoggSaronHandoverSpot(Player* bot);

bool YoggSaronCloudsCanWake(PlayerbotAI* botAI);

void YoggSaronTickHandover(YoggSaronEncounterState& state, PlayerbotAI* botAI);

bool YoggSaronPhase1GuardianPreferred(Unit* candidate, Unit* incumbent);

bool YoggSaronPhase1TankPullSpot(PlayerbotAI* botAI, Position& spot);

bool YoggSaronPhase1GuardianKillable(PlayerbotAI* botAI, Unit* guardian);

Unit* YoggSaronPhase1Focus(PlayerbotAI* botAI);
void ElectYoggSaronPhase1Focus(YoggSaronEncounterState& state, PlayerbotAI* botAI);

bool YoggSaronPhase1AoeHold(PlayerbotAI* botAI);

bool YoggSaronLeftoverGuardianKillable(PlayerbotAI* botAI, Unit* guardian);

bool YoggSaronLowGuardianTakesOver(Unit* candidate, Unit* current);

bool YoggSaronLeftoverAoeHold(PlayerbotAI* botAI);

Unit* YoggSaronPhase1TauntTarget(PlayerbotAI* botAI);

Unit* YoggSaronPhase1StackTarget(PlayerbotAI* botAI);

Unit* YoggSaronPhase1TankHeldTarget(PlayerbotAI* botAI);

bool YoggSaronBotTankAlive(PlayerbotAI* botAI);

Position YoggSaronCloudLead(Creature* cloud, uint32 leadMs = ULDUAR_YOGG_SARON_CLOUD_LEAD_MS);

bool YoggSaronRouteClearOfClouds(Player* bot, std::vector<Position> const& clouds, float x, float y);

bool YoggSaronWalkCrossesCloud(Player* bot, Position const& to, Position const* exempt = nullptr,
                               float exemptRadius = 0.0f);
}

#endif
