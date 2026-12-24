/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPORTALS_H
#define PLAYERBOTS_YOGGSARONPORTALS_H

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
struct YoggSaronPortalWave
{
    bool active = false;
    uint32 ordinal = 0;
    uint32 msToNextWave = 0;
    bool portalsUp = false;
};

YoggSaronPortalWave YoggSaronPortalWaveState(PlayerbotAI* botAI);

std::vector<Player*> GetYoggSaronBrainTeam(PlayerbotAI* botAI);

enum YoggSaronPortalIntent : uint32
{
    YOGG_SARON_PORTAL_NOT_TEAM = 0,
    YOGG_SARON_PORTAL_WAITING = 1,
    YOGG_SARON_PORTAL_SPREADING = 2,
    YOGG_SARON_PORTAL_HOLDING = 3,
    YOGG_SARON_PORTAL_LATE = 4,
};

YoggSaronPortalIntent YoggSaronPortalPlan(PlayerbotAI* botAI, Position& spot);
void UpdateYoggSaronPortals(YoggSaronEncounterState& state, PlayerbotAI* botAI);

Creature* YoggSaronPlannedPortal(PlayerbotAI* botAI);

bool YoggSaronPortalWalkSpot(PlayerbotAI* botAI, Position& spot);
bool YoggSaronPortalWalkPending(PlayerbotAI* botAI);

bool YoggSaronPortalDash(PlayerbotAI* botAI);
bool YoggSaronPortalSideLeg(PlayerbotAI* botAI, Position const& destination, Position& leg);

Player* YoggSaronHealerOnTheWayDown(PlayerbotAI* botAI);

bool YoggSaronHoldingPortalSpot(PlayerbotAI* botAI);
bool YoggSaronOwnsPortalWalk(PlayerbotAI* botAI);
}

#endif
