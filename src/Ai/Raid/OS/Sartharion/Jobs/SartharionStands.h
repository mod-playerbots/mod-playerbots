/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONSTANDS_H
#define _PLAYERBOT_SARTHARIONSTANDS_H

#include "RaidRows.h"
#include "SartharionFight.h"

namespace OsSartharion
{
inline constexpr float LANDING_WALK_SECONDS = 3.0f;

struct WaveStand
{
    enum Kind : uint8
    {
        None,
        Held,
        Walk
    };

    Kind kind = None;
    Point at;
};

WaveStand MeleeWaveStand(Player* bot);
bool InDrakesBreath(Player* bot, Point at);

bool MeleeRearDue(Player* bot);
std::optional<Stand> FlankWalk(Player* bot);
std::optional<Point> OffTankPileStand(Player* bot);
std::optional<Stand> DrakeRear(Player* bot);
std::optional<Stand> DrakeLanding(Player* bot);
bool DrakeLeadsIntoHisFront(Player* bot);
bool WalksToStand(Player* bot);

bool StandsInPullFront(Player* bot);
bool PullFrontKeepsOffLine(Player* bot);
std::optional<Stand> PullFrontExit(Player* bot);
}

#endif
