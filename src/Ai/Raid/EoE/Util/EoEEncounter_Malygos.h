/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEENCOUNTER_MALYGOS_H
#define PLAYERBOTS_EOEENCOUNTER_MALYGOS_H
#include "EoEData.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include <array>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace EyeOfEternity
{
using namespace RaidRows;

struct SpeedKill;

enum class MalygosPhase : uint8
{
    None,
    P1,
    P2,
    P3,
    Transition,
};

enum class MalygosP1Job : uint8
{
    Tank,
    Breath,
    Aggro,
    Flank,
    Grip,
    Hunter,
    Pool,
    Stack,
    Forward,
};

struct MalygosP1Hold
{
    Point at;
    float tolerance = MALYGOS_P1_POSITION_TOLERANCE;
    MalygosP1Job job = MalygosP1Job::Stack;
};

struct MalygosP1Layout
{
    Point tank;
    Point stack;
    Point hunter;
    Point grip;
    Point flank;
};

struct MalygosAggro
{
    bool mainTank = false;
    bool victim = false;
    bool victimIsTank = false;
    bool unheld = false;
};

struct MalygosView
{
    std::optional<Unit*> boss;
    MalygosPhase phase = MalygosPhase::None;
    SpeedKill* speedKill = nullptr;
    SpeedKill* burned = nullptr;
    bool braked = false;
    std::optional<MalygosAggro> aggro;
    std::map<uint32, std::vector<Unit*>> creatures;
    std::optional<std::vector<Unit*>> sparks;
    std::optional<Unit*> sparkToKill;
    std::optional<Unit*> sparkToGrip;
    std::optional<Unit*> sparkToSnare;
    std::array<std::optional<MalygosP1Hold>, 2> holds;
    std::optional<std::vector<Unit*>> adds;
    std::optional<bool> shieldsSparks;
};

struct PetStuns
{
    std::size_t known = 0;
    std::vector<uint32> spells;
};

struct MalygosMemory
{
    std::optional<Point> follow;
    ObjectGuid pool;
    ObjectGuid bubble;
    bool diskDescends = false;
    bool petOnLord = false;
    uint32 summonTriedMs = 0;
    std::map<std::string, uint32> burstTriedMs;
    uint32 drakeStackAtMs = 0;
    std::optional<Point> drakeStack;
    std::optional<Point> drakeSentTo;
    std::unordered_map<ObjectGuid, PetStuns> petStuns;
    bool petStunsAllowed = false;
    uint32 petStunsAtMs = 0;
};

MalygosView& ViewOf(Player* bot);
void ForgetView(Player* bot);
MalygosMemory& MemoryOf(Player* bot);

Unit* GetMalygos(Player* bot);
Unit* BossOf(Player* bot);
MalygosPhase GetMalygosPhase(Player* bot);
Unit* MountOf(Player* bot, uint32 entry);
Player* MainTankOf(Player* bot);
MalygosAggro const& AggroOf(Player* bot);
uint32 SpellIdOf(Player* bot, char const* spell);
Unit* AimOf(Player* bot, Action* action);
bool InAreaThreatReach(Player* bot, Unit* boss, Unit* aimed);
bool GoTo(RaidWalkAction& act, Player* bot, Point at, MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);

template <MalygosPhase Phase>
bool InPhase(Player* bot)
{
    return ViewOf(bot).phase == Phase;
}

std::vector<Unit*> FindCreatures(Player* bot, uint32 entry);
std::vector<Unit*> const& CreaturesOf(Player* bot, uint32 entry);
Unit* NearestCreature(Player* bot, uint32 entry, float reach = std::numeric_limits<float>::max());

Point MalygosP1Spot(float angle, float offset, float lateral = 0.0f);
MalygosP1Layout const& P1LayoutOf(Player* bot);
MalygosP1Hold const& P1HoldOf(Player* bot, bool intro);
bool IsBreathCarrier(Player* bot);
bool OwesFlank(Player* bot);
bool HoldMalygosSpot(RaidWalkAction& act, Player* bot);
bool FightMalygos(RaidTankAction& act, Player* bot);

bool IsLivePowerSpark(Unit* spark);
bool SparkInReach(Player* bot, Unit* spark, Unit* current);
bool AnyLiveSpark(Player* bot);
bool OwesSparkPull(Player* bot);
bool PullPowerSpark(Player* bot);
bool OwesSparkKill(Player* bot);
bool KillPowerSpark(RaidTankAction& act, Player* bot);

void UpdateThreatBrake(Player* bot);
void ReleaseThreatBrake(Player* bot);
bool BrakeVetoes(Player* bot, Action* action, RaidSplashCache& splash);
bool TricksVetoes(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
