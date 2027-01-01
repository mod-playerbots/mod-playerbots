/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDWAITINGPLACES_H
#define PLAYERBOTS_RAIDWAITINGPLACES_H

#include "Define.h"
#include "Position.h"
#include "RaidPrePull.h"
#include <functional>
#include <optional>
#include <vector>

class Creature;
class Player;
class PlayerbotAI;

struct RaidWaitingBoss
{
    uint32 entry = 0;
    bool noCountdown = false;
    float leaderRange = 0.0f;
    uint8 stepsOff = 0;
    std::optional<float> facing = std::nullopt;
    std::optional<Position> stop = std::nullopt;
    bool neverStops = false;
    bool zeroAtStop = false;
    float packRadius = 0.0f;
    std::optional<Position> block = std::nullopt;
    bool stepsUp = false;
    bool company = false;
    std::vector<Position> companyStops = {};
    bool openingInSight = true;
    bool tanksStay = false;
    char const* tankWalkHeld = nullptr;
    Player* (*puller)(Player* bot) = nullptr;
    std::optional<Position> (*opening)(PlayerbotAI* botAI, Creature* boss) = nullptr;
    bool (*ownPlaceReady)(PlayerbotAI* botAI) = nullptr;
    bool (*roomReady)(Creature* boss) = nullptr;
    std::optional<uint32> (*scriptZeroMs)(PlayerbotAI* botAI) = nullptr;
    void (*scriptJob)(PlayerbotAI* botAI, RaidPrePullJob& job) = nullptr;
};

using RaidWaitingBosses = std::vector<RaidWaitingBoss>;

// call it only while the scripts load, the map threads read the bosses without a lock
void RegisterRaidWaitingBosses(uint32 mapId, RaidWaitingBosses const& bosses);

extern RaidPrePullConfig const RAID_WAITING_PRE_PULL;

float RaidWaitingClearance(Creature* boss, Player* bot);
float RaidWaitingPathClearance(Creature* boss, Player* bot);
float RaidWaitingArmyClearance(Creature* boss, Player* bot);
bool RaidWaitsWithArmy(Player* player);

using RaidWaitingRank = std::function<std::optional<uint8>(Player*)>;
std::optional<Position> RaidWaitingRowPlace(Player* bot, Creature* boss, float bearing, float firstRow,
                                            RaidWaitingRank const& rank);

bool RaidPrePullGather(Player* leader);
void OpenRaidWaitingForCount(Player* leader);
bool CloseRaidWaiting(Player* leader);

void OnRaidReadyCheck(Player* bot, Player* caller);
bool AnswerRaidReadyCheck(PlayerbotAI* botAI);

void TickRaidWaiting(PlayerbotAI* botAI);
std::optional<Position> GetRaidWaitingWalk(PlayerbotAI* botAI);
bool IsRaidWaitingHeld(PlayerbotAI* botAI);
bool IsRaidWaitingWalking(PlayerbotAI* botAI);

#endif
