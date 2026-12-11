/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONILLUSIONS_H
#define PLAYERBOTS_YOGGSARONILLUSIONS_H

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

YoggSaronRoomState YoggSaronRoomStateOf(PlayerbotAI* botAI);

bool YoggSaronBrainRoomApproachable(PlayerbotAI* botAI);

std::vector<Unit*> GetYoggSaronSkullsInArc(PlayerbotAI* botAI);

std::vector<Position> GetYoggSaronSkullsInRange(PlayerbotAI* botAI);

uint32 YoggSaronSkullsAhead(std::vector<Position> const& skulls, float x, float y, float heading);

uint32 YoggSaronAngledSkullHeading(std::vector<Position> const& skulls, float x, float y, float targetBearing,
                                   float& heading);

bool YoggSaronFacingClearOfSkulls(std::vector<Position> const& skulls, float x, float y, float targetX,
                                  float targetY);

bool YoggSaronReprisalHold(PlayerbotAI* botAI);

Player* YoggSaronRoomHealer(PlayerbotAI* botAI);

Player* YoggSaronReprisalHealTarget(PlayerbotAI* botAI);

char const* YoggSaronReprisalHealSpell(PlayerbotAI* botAI, Player* target);

Unit* YoggSaronLiveIllusionMob(PlayerbotAI* botAI, float radius, Position const* centre = nullptr);

std::vector<Unit*> GetYoggSaronRoomIllusionMobs(PlayerbotAI* botAI);

bool YoggSaronIllusionTentacleAllowed(PlayerbotAI* botAI, Unit* tentacle);

bool YoggSaronIllusionStaged(PlayerbotAI* botAI);

bool YoggSaronIllusionStageSpot(Player* bot, Position& spot);

bool YoggSaronIllusionHealerStation(PlayerbotAI* botAI, Position& station);

bool YoggSaronInfluenceTentaclesCleared(PlayerbotAI* botAI);

void YoggSaronTickReprisal(YoggSaronEncounterState& state, PlayerbotAI* botAI);
void YoggSaronTickIllusionShare(YoggSaronEncounterState& state, PlayerbotAI* botAI);
}

#endif
