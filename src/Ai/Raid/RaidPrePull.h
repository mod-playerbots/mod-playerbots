/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDPREPULL_H
#define PLAYERBOTS_RAIDPREPULL_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "RaidPrePullSchedule.h"
#include <optional>
#include <string>
#include <unordered_map>

class Group;
class Player;
class PlayerbotAI;
class Unit;

struct RaidPrePullArrival
{
    uint32 id = 0;
    bool scriptStarts = false;
    std::optional<uint32> scriptZeroMs;
};

struct RaidPrePullJob
{
    bool ready = false;
    bool takesBoss = false;
    bool runsAlong = false;
    bool leavesAtZero = false;
    bool waitsAtBoss = false;
    bool pullsFromPlace = false;
    float noticedAheadYd = 0.0f;
    std::optional<Position> bossAtZero;
    char const* tankWalkHeld = nullptr;
    uint8 stepsOff = 0;
    ObjectGuid boss;
    ObjectGuid tank;
};

struct RaidPrePullConfig
{
    uint32 mapId;
    RaidPrePullArrival (*arrival)(PlayerbotAI* botAI);
    RaidPrePullJob (*job)(PlayerbotAI* botAI, uint32 arrival, ObjectGuid selected);
    std::string (*missing)(PlayerbotAI* botAI, uint32 arrival, Unit* selected) = nullptr;
    std::optional<uint32> (*walksOff)(Player* leader, uint32 seconds) = nullptr;
    std::optional<uint32> (*zeroInMs)(Player* player, uint32 atLeastMs) = nullptr;
};

enum class RaidPrePullPhase : uint8
{
    Idle,
    Counting,
    Engaged
};

struct RaidPrePullBot
{
    RaidPrePullJob job;
    uint32 stepsDone = 0;
    uint32 longCast = 0;
    uint32 launchMs = 0;
    bool taunted = false;
    bool threatSpellDone = false;
    bool running = false;
};

struct RaidPrePullState
{
    bool memoValid = false;
    uint32 memoMs = 0;

    RaidPrePullPhase phase = RaidPrePullPhase::Idle;
    bool scripted = false;
    uint32 arrival = 0;
    uint32 zeroMs = 0;
    uint32 engagedMs = 0;
    uint32 said = 0;
    uint32 refusedMs = 0;
    bool restEnded = false;
    ObjectGuid selected;
    ObjectGuid tank;
    std::unordered_map<ObjectGuid, RaidPrePullBot> bots;

    int32 UntilZeroMs() const { return RaidPrePullSchedule::UntilZeroMs(memoMs, zeroMs); }
};

struct RaidPrePullClock
{
    int32 untilZeroMs;
    ObjectGuid selected;
};

bool IsRaidPrePullOn(uint32 instanceId);
// call it only while the scripts load, the map threads read the configs without a lock
void RegisterRaidPrePull(RaidPrePullConfig const& config);
RaidPrePullConfig const* RaidPrePullConfigFor(uint32 mapId);

RaidPrePullState* TickRaidPrePull(PlayerbotAI* botAI);
RaidPrePullState* FindRaidPrePull(Player* bot);
std::optional<RaidPrePullClock> GetRaidPrePullClock(Player* bot);
bool IsRaidPrePullPotionDue(PlayerbotAI* botAI);
bool IsRaidPrePullRestDue(PlayerbotAI* botAI);

std::string RaidPrePullStart(Player* leader, uint32 seconds, bool force);
std::string RaidPrePullCancel(Player* leader);
bool HandleRaidPrePullChat(Player* sender, Group* group, std::string const& text);

#endif
