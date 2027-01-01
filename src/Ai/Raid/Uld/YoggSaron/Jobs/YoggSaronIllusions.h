/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONILLUSIONS_H
#define PLAYERBOTS_YOGGSARONILLUSIONS_H

#include "YoggSaronState.h"
#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
enum YoggSaronRoomState : uint32
{
    YOGG_SARON_ROOM_STATE_NONE = 0,
    YOGG_SARON_ROOM_STATE_WALKING_IN = 1,
    YOGG_SARON_ROOM_STATE_FIGHTING = 2,
    YOGG_SARON_ROOM_STATE_DOOR_SHUT = 3,
    YOGG_SARON_ROOM_STATE_TO_BRAIN = 4,
    YOGG_SARON_ROOM_STATE_AT_BRAIN = 5,
    YOGG_SARON_ROOM_STATE_REPRISAL = 6,
    YOGG_SARON_ROOM_STATE_STAGED = 7,
};

YoggSaronRoomState YoggSaronRoomStateOf(Player* bot);
bool YoggSaronBrainRoomApproachable(Player* bot);

bool IsIllusionMob(Unit const* unit);
std::vector<Unit*> YoggSaronMobsWithin(Player* bot, Position const& around, float radius);
std::vector<Unit*> YoggSaronRoomMobs(Player* bot);
bool YoggSaronTentaclesCleared(Player* bot);

bool YoggSaronReprisalHold(Player* bot);
void YoggSaronTickReprisal(YoggSaronEncounterState& state, Player* bot);

bool IllusionRoomDue(Player* bot);
bool WorkIllusionRoom(YoggSaronWalker& legs, Player* bot);
bool HealerStationDue(Player* bot);
bool WalkToHealerStation(YoggSaronWalker& legs, Player* bot);
bool RegroupDue(Player* bot);
bool RegroupOnHealer(YoggSaronWalker& legs, Player* bot);
bool ReprisalHealDue(Player* bot);
bool HealHeldRaider(Player* bot);
}

#endif
