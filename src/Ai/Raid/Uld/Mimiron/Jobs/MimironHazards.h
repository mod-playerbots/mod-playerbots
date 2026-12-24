/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONHAZARDS_H
#define PLAYERBOTS_ULDMIMIRONHAZARDS_H

#include <vector>

#include "MimironCommon.h"

namespace UldMimiron
{
struct MimironBombBotMarker
{
    ObjectGuid victim;
    MimironBombBotBlast blast;
};

struct MimironMarkers
{
    std::vector<Position> mines;
    std::vector<Position> rockets;
    std::vector<MimironBombBotMarker> bombBots;
    bool shock = false;
    Position shockCentre;
};

struct MimironLegBurn
{
    float yards = 0.0f;
    uint32 overlap = 0;
};

bool IsMimironSpotMineSafe(Player* bot, Position const& dest,
                           float clearance = ULDUAR_MIMIRON_MINE_CLEARANCE);

MimironFirefighterHazards GetMimironFirefighterHazards(PlayerbotAI* botAI);

bool IsMimironSpotFireSafe(MimironFirefighterHazards const& hazards, Position const& dest);
bool IsMimironSpotBombSafe(MimironFirefighterHazards const& hazards, Position const& dest);

bool IsMimironSpotBurning(MimironFirefighterHazards const& hazards, Position const& pos);

bool IsMimironSpotFireBotSafe(Player* bot, MimironFirefighterHazards const& hazards, Position const& dest,
                              float sirenRadius, float sprayHalfWidth);
bool IsMimironSpotInFireBotSpray(MimironFirefighterHazards const& hazards, Position const& dest,
                                 float halfWidth);

bool IsMimironSpotShockSafe(PlayerbotAI* botAI, Position const& dest);
bool IsMimironLegShockSafe(Position const& from, Unit* leviathanMkII, Position const& dest);

float GetMimironHolderRadius(PlayerbotAI* botAI, Player* bot);
bool IsMimironSpotHolderSafe(float holderRadius, Position const& dest);

bool IsMimironSpotOnFloor(Position const& dest);

Unit* GetMimironUnreachableMech(PlayerbotAI* botAI, Player* bot);

bool IsMimironSpotRocketSafe(PlayerbotAI* botAI, Position const& dest);

MimironBombBotBlast GetMimironBombBotBlast(PlayerbotAI* botAI, Player* bot, float within);
std::vector<MimironBombBotBlast> GetMimironBombBotBlasts(PlayerbotAI* botAI, Player* bot);
Position GetMimironBombBotBlastNearest(MimironBombBotBlast const& blast, Position const& at);
bool IsMimironSpotBombBotSafe(std::vector<MimironBombBotBlast> const& blasts, Position const& dest);

bool IsMimironSpotSafe(Player* bot, Position const& dest);

bool IsMimironWalkFireSafe(Player* bot, MimironFirefighterHazards const& hazards, Position const& dest);

std::vector<Position> GetMimironMines(PlayerbotAI* botAI);

bool GetMimironCloseMine(PlayerbotAI* botAI, Player* bot, Position& mine);

bool IsMimironLegMineSafe(Position const& from, std::vector<Position> const& mines, Position const& dest);

bool IsMimironLegBombSafe(Position const& from, MimironFirefighterHazards const& hazards, Position const& dest);

bool IsMimironLegRocketSafe(Position const& from, std::vector<Position> const& rockets, Position const& dest);

bool IsMimironWalkMineSafe(Player* bot, std::vector<Position> const& mines, Position const& dest);

bool IsMimironPathMineSafe(Player* bot, std::vector<Position> const& mines, Position const& dest);

MimironBarrageWindow GetMimironBarrageWindow(Player* bot, Unit* vx001);

bool IsMimironSpotBarrageSafe(Unit* vx001, MimironBarrageWindow const& window, Position const& dest,
                              float travelSeconds);

MimironRapidBurstWindow GetMimironRapidBurstWindow(PlayerbotAI* botAI, Player* bot, Unit* vx001);

bool IsMimironSpotRapidBurstSafe(Unit* vx001, MimironRapidBurstWindow const& window,
                                 Position const& dest);

MimironMarkers GetMimironMarkers(PlayerbotAI* botAI);

bool IsMimironSpotStandable(Player* bot, Position const& dest, MimironMarkers const& markers,
                            MimironFirefighterHazards const& hazards);

uint32 CountMimironLegHazards(Position const& from, std::vector<Position> const& nodes, float radius,
                              Position const& dest);

bool IsMimironLegFireSafe(Position const& from, MimironFirefighterHazards const& hazards,
                          Position const& dest);

MimironLegBurn MeasureMimironLegBurn(Position const& from, MimironFirefighterHazards const& hazards,
                                     Position const& dest);
}

#endif
