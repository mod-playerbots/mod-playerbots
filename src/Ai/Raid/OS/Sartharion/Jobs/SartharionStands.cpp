/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionStands.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "Random.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionWaves.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace OsSartharion
{
namespace
{
constexpr uint32 RIGHT_WAVE_TURN_MS = 14000;
constexpr float OFFTANK_PILE_BACK = 1.0f;

constexpr float EXIT_RING_STEP = 4.0f;
constexpr float EXIT_MAX_WALK = 24.0f;
constexpr int32 EXIT_BEARINGS = 16;
constexpr uint32 PULL_FRONT_FROM_MS = 5000;

constexpr int32 WAVE_STAND_BEARINGS = 24;
constexpr float WAVE_STAND_GAP_Y = 12.0f;
constexpr float WAVE_STAND_FLANK_COST = 6.0f;
constexpr float WAVE_STAND_TOLERANCE = 1.0f;

constexpr float DRAKE_REAR_DRAW_DEGREES = 30.0f;
constexpr std::array<float, 4> DRAKE_SIDE_DEGREES = {60.0f, -60.0f, 90.0f, -90.0f};

constexpr float LANDING_EAST_OFFSET = 4.0f;

void AddRing(std::vector<Point>& stands, Point around, float yards, int32 bearings)
{
    for (int32 i = 0; i < bearings; ++i)
    {
        Point const stand = Ahead(around, 2.0f * RAID_PI * i / bearings, yards);
        if (StandsOnPlatform(stand))
            stands.push_back(Clamped(stand));
    }
}

template <class InFront>
std::optional<Point> NearestStandOutside(Player* bot, InFront const& inFront)
{
    std::vector<Point> stands;
    for (float walk = EXIT_RING_STEP; walk <= EXIT_MAX_WALK; walk += EXIT_RING_STEP)
        AddRing(stands, At(bot), walk, EXIT_BEARINGS);

    Wave const wave = ViewOf(bot).wave;
    return FirstStand(stands, [&](Point stand)
                      { return WaveClears(stand.y, wave) && !inFront(stand) && !FissureBlocks(bot, stand); });
}

bool TurnedByRightWave(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    return state.drakesGone && state.waveSummonedMs && state.waveSide == Wave::Right &&
           getMSTimeDiff(state.waveSummonedMs, getMSTime()) < RIGHT_WAVE_TURN_MS;
}

bool InFlankCone(Player* bot, Unit* boss, Point at)
{
    return TurnedByRightWave(bot) ? InFlameBreath(boss, at) || InTailLash(AtRest(boss), at)
                                  : InSartharionCone(boss, at);
}

std::optional<Point> FlankStand(Player* bot, Unit* boss, float back)
{
    Point const center = At(boss);
    float const facing = TurnedByRightWave(bot) ? AtRest(boss).facing : boss->GetOrientation();
    Point const left = Ahead(center, facing + RAID_PI / 2.0f, MeleeStandReach(bot, boss) + back);
    Point const right = {2.0f * center.x - left.x, 2.0f * center.y - left.y};
    std::array<Point, 2> stands = {Settled(bot, left), Settled(bot, right)};
    if (right.y > left.y)
        std::swap(stands[0], stands[1]);

    return FirstStand(stands, [=](Point stand) { return !InFlankCone(bot, boss, stand); });
}

bool InPullFront(Player* bot, Point at)
{
    uint32 const elapsed = EncounterElapsedMs(bot);
    Unit* boss = ViewOf(bot).boss;
    if (!boss || elapsed < PULL_FRONT_FROM_MS || elapsed >= PULL_FALLBACK_MS)
        return false;

    if (InFrontArc(StanceOf(boss), at))
        return true;

    Player* tank = MainTankOf(bot);
    return tank && tank->IsAlive() && boss->GetVictim() != tank && !HumanTankOn(boss) &&
           InFrontArc({At(boss), Bearing(At(boss), At(tank))}, at);
}

std::optional<Point> NearestWaveStand(Player* bot, Unit* drake)
{
    Point const own = At(bot);
    Stance const stance = StanceOf(drake);
    Wave const wave = ViewOf(bot).wave;
    bool const clearNow = WaveClears(own.y, wave);
    std::vector<Point> stands;
    AddRing(stands, stance.at, MeleeStandReach(bot, drake), WAVE_STAND_BEARINGS);

    auto const cost = [&](Point stand)
    { return Distance(own, stand) + (BehindDrake(stance, stand) ? 0.0f : WAVE_STAND_FLANK_COST); };
    return CheapestStand(stands, cost,
                         [&](Point stand)
                         {
                             return WaveClears(stand.y, wave) &&
                                    (!clearNow || std::abs(stand.y - own.y) <= WAVE_STAND_GAP_Y) &&
                                    !InArc(stance, stand, 180.0f) && !InFlameBreath(ViewOf(bot).boss, stand) &&
                                    !InDrakesBreath(bot, stand) && !FissureBlocks(bot, stand);
                         });
}
}

bool InDrakesBreath(Player* bot, Point at)
{
    std::vector<Unit*> const& drakes = ViewOf(bot).landed;
    return std::any_of(drakes.begin(), drakes.end(), [at](Unit* drake) { return InDrakeBreath(StanceOf(drake), at); });
}

WaveStand MeleeWaveStand(Player* bot)
{
    WaveStand found;
    FightView const& view = ViewOf(bot);
    Unit* drake = bot->GetVictim();
    bool const fights = OnThePlatform(bot) && IsRaidDpsBot(bot) && PlayerbotAI::IsMelee(bot) && IsDrake(drake);
    if (std::optional<Point> const stand =
            fights && view.wave != Wave::None ? NearestWaveStand(bot, drake) : std::nullopt)
    {
        Point const own = At(bot);
        bool const held = bot->IsWithinMeleeRange(drake) && WaveClears(own.y, view.wave) &&
                          !InArc(StanceOf(drake), own, 180.0f) && !InFlameBreath(view.boss, own) &&
                          !InDrakesBreath(bot, own);
        found = {held ? WaveStand::Held : WaveStand::Walk, *stand};
    }

    return found;
}

bool MeleeRearDue(Player* bot)
{
    return IsFreeMelee(bot) && !OffTankAtPile(bot) && ViewOf(bot).active && bot->IsInCombat();
}

std::optional<Stand> FlankWalk(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!IsFreeMelee(bot) || !Fighting(bot) || bot->GetVictim() != boss ||
        (!InFlankCone(bot, boss, At(bot)) && bot->GetPositionY() >= boss->GetPositionY()))
        return std::nullopt;

    std::optional<Point> const stand = FlankStand(bot, boss, 0.0f);
    return stand ? std::optional<Stand>(Walk(*stand)) : std::nullopt;
}

std::optional<Point> OffTankPileStand(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    std::optional<Point> const stand = boss ? FlankStand(bot, boss, OFFTANK_PILE_BACK) : std::nullopt;
    if (!stand)
        return std::nullopt;

    Point const center = At(boss);
    float const reach = MeleeStandReach(bot, boss) + OFFTANK_PILE_BACK;
    float const dy = stand->y - center.y;
    if (Distance(center, *stand) >= reach || std::abs(dy) >= reach)
        return stand;

    float const side = stand->x >= center.x ? 1.0f : -1.0f;
    Point const pushed = Clamped({center.x + side * std::sqrt(reach * reach - dy * dy), stand->y});
    return InFlankCone(bot, boss, pushed) ? stand : pushed;
}

std::optional<Stand> DrakeRear(Player* bot)
{
    Unit* drake = bot->GetVictim();
    if (!IsFreeMelee(bot) || !Fighting(bot) || !IsDrake(drake))
        return std::nullopt;

    WaveStand const waveStand = MeleeWaveStand(bot);
    if (waveStand.kind == WaveStand::Walk)
        return Walk(waveStand.at, WAVE_STAND_TOLERANCE);

    Point const own = At(bot);
    Stance const stance = StanceOf(drake);
    Unit* boss = ViewOf(bot).boss;
    if (waveStand.kind == WaveStand::Held || (BehindDrake(stance, own) && !InFlameBreath(boss, own)))
        return std::nullopt;

    float const reach = MeleeStandReach(bot, drake);
    float const rear = stance.facing + RAID_PI;
    float const spread =
        Once(ViewOf(bot).rearSpread, [] { return Radians(frand(0.0f, DRAKE_REAR_DRAW_DEGREES)); });
    auto const standAt = [&](float bearing) { return Settled(bot, Ahead(stance.at, bearing, reach)); };

    bool rearBreathed = false;
    for (float const bearing : {rear + spread, rear - spread})
    {
        Point const stand = standAt(bearing);
        if (Distance(stance.at, stand) <= DRAKE_BREATH_RANGE && !BehindDrake(stance, stand))
            continue;

        if (!InFlameBreath(boss, stand))
            return Walk(stand);

        rearBreathed = true;
    }

    if (!rearBreathed)
        return std::nullopt;

    for (float const degrees : DRAKE_SIDE_DEGREES)
    {
        Point const stand = standAt(rear + Radians(degrees));
        if (!InDrakeBreath(stance, stand) && !InFlameBreath(boss, stand))
            return Walk(stand);
    }

    if (!InFlameBreath(boss, own, SARTHARION_FRONT_MARGIN_DEGREES))
        return std::nullopt;

    std::optional<Point> const exit =
        NearestStandOutside(bot, [boss](Point stand) { return InFlameBreath(boss, stand); });
    return exit ? std::optional<Stand>(Walk(*exit, 0.0f)) : std::nullopt;
}

std::optional<Stand> DrakeLanding(Player* bot)
{
    FightView const& view = ViewOf(bot);
    if (!Fighting(bot) || !view.inbound || view.landsInSeconds > LANDING_WALK_SECONDS)
        return std::nullopt;

    if (IsOffTank(bot))
        return Walk(OffTankSpot(bot, view.inbound, true));

    bool const drakeDown = SartharionStateOf(bot).loneOffTank && !view.landed.empty();
    if (drakeDown || !PlayerbotAI::IsMelee(bot) || !PlayerbotAI::IsDps(bot))
        return std::nullopt;

    return Walk(Settled(bot, {view.landsAt.x + LANDING_EAST_OFFSET, view.landsAt.y}));
}

bool DrakeLeadsIntoHisFront(Player* bot)
{
    Unit* drake = bot->GetVictim();
    if (!IsRaidDpsBot(bot) || !PlayerbotAI::IsMelee(bot) || !OnThePlatform(bot) || !IsDrake(drake))
        return false;

    Point at = At(bot);
    if (!bot->IsWithinMeleeRange(drake))
        at = Ahead(At(drake), Bearing(At(drake), at), MeleeStandReach(bot, drake));

    return InFlameBreath(ViewOf(bot).boss, at, SARTHARION_FRONT_MARGIN_DEGREES);
}

bool WalksToStand(Player* bot)
{
    if (!bot->isMoving())
        return false;

    for (auto const find : {&RaidHold, &DrakeLanding, &DrakeRear, &FlankWalk})
        if (std::optional<Stand> const stand = find(bot))
            return Distance(At(bot), stand->at) > stand->tolerance;

    return false;
}

bool StandsInPullFront(Player* bot)
{
    return !PlayerbotAI::IsMainTank(bot) && Fighting(bot) && ViewOf(bot).boss->GetVictim() != bot &&
           InPullFront(bot, At(bot));
}

bool PullFrontKeepsOffLine(Player* bot) { return InPullFront(bot, At(bot)) || InPullFront(bot, RaidLine(bot).at); }

std::optional<Stand> PullFrontExit(Player* bot)
{
    std::optional<Point> const exit = NearestStandOutside(bot, [bot](Point stand) { return InPullFront(bot, stand); });
    return exit ? std::optional<Stand>(Dash(*exit)) : std::nullopt;
}
}
