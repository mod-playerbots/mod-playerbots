/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSARA_H
#define PLAYERBOTS_YOGGSARONSARA_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

struct YoggSaronHandover
{
    bool active = false;
    bool clearing = false;
};

YoggSaronHandover YoggSaronHandoverState(Player* bot);
bool YoggSaronHandoverChased(Player* bot);
bool YoggSaronHandoverBackLine(Player* bot);
bool YoggSaronCloudsCanWake(Player* bot);
void YoggSaronTickHandover(YoggSaronEncounterState& state, Player* bot);

std::vector<Creature*> GuardiansAround(Player* bot, float radius);
bool YoggSaronPhase1GuardianKillable(Player* bot, Unit* guardian);
bool YoggSaronLeftoverGuardianKillable(Player* bot, Unit* guardian);
bool YoggSaronLowGuardianTakesOver(Unit* candidate, Unit* current);
Unit* YoggSaronPhase1Focus(Player* bot);
void ElectYoggSaronPhase1Focus(YoggSaronEncounterState& state, Player* bot);
bool YoggSaronPhase1AoeHold(Player* bot);
bool YoggSaronLeftoverAoeHold(Player* bot);

Unit* YoggSaronPhase1TauntTarget(Player* bot);
Unit* YoggSaronPhase1StackTarget(Player* bot);
Unit* YoggSaronPhase1TankHeldTarget(Player* bot);
bool YoggSaronBotTankAlive(Player* bot);

Position YoggSaronCloudLead(Creature* cloud, uint32 leadMs = ULDUAR_YOGG_SARON_CLOUD_LEAD_MS);
bool YoggSaronRouteClearOfClouds(Player* bot, std::vector<Position> const& clouds, float x, float y,
                                 bool mayLeaveOne);
bool YoggSaronWalkCrossesCloud(Player* bot, Position const& to, Position const* exempt = nullptr,
                               float exemptRadius = 0.0f);

bool YoggSaronTankHoldsSpot(Player* bot);
bool OffTheStack(Player* bot);
bool WalkToTheStack(YoggSaronWalker& legs, Player* bot);
bool OffPhase1Station(Player* bot);
bool WalkToPhase1Station(YoggSaronWalker& legs, Player* bot);
}

#endif
