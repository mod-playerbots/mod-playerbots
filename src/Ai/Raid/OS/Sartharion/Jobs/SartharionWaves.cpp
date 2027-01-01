/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionWaves.h"
#include "Creature.h"
#include "GameObject.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "SartharionRealm.h"
#include "SartharionStands.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "TemporarySummon.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace OsSartharion
{
namespace
{
constexpr uint32 WAVE_LIFE_MS = 11000;
constexpr uint32 WAVE_REARM_MS = 15000;
constexpr uint32 WAVE_FIRST_MS = 20000;
constexpr uint32 WAVE_PERIOD_MS = 25000;
constexpr uint32 WAVE_LATE_MS = 3000;
constexpr int32 LEAP_WAVE_LEAD_MS = 3000;

constexpr float LEFT_WAVE_SPAWN_X = 3211.0f;
constexpr float WAVE_MOVES_SECONDS = 3.4f;
constexpr float WAVE_SPEED = 14.5f;
constexpr float RUN_SPEED = 7.0f;
constexpr float OUTRUN_SLACK_SECONDS = 0.6f;
constexpr float EXIT_REACH_INSET = 1.0f;

constexpr std::size_t TANK_GAP_HEALERS = 2;
constexpr float TANK_GAP_MIN_X = 3240.0f;
constexpr float TANK_GAP_MAX_X = 3250.0f;
constexpr float TANK_GAP_MIN_Y = 504.0f;
constexpr float TANK_GAP_MAX_Y = 512.0f;
constexpr float TANK_GAP_FIRST_Y = 508.0f;
constexpr std::array<Point, 9> TANK_GAP_STANDS = {{
    {3245.0f, TANK_GAP_FIRST_Y}, {TANK_GAP_MIN_X, TANK_GAP_FIRST_Y}, {TANK_GAP_MAX_X, TANK_GAP_FIRST_Y},
    {3245.0f, TANK_GAP_MAX_Y},   {TANK_GAP_MIN_X, TANK_GAP_MAX_Y},   {TANK_GAP_MAX_X, TANK_GAP_MAX_Y},
    {3245.0f, TANK_GAP_MIN_Y},   {TANK_GAP_MIN_X, TANK_GAP_MIN_Y},   {TANK_GAP_MAX_X, TANK_GAP_MIN_Y},
}};
constexpr float TANK_GAP_TURN_MAX_Y = RAID_RIGHT_Y + CORRIDOR_ARRIVAL_TOLERANCE;
constexpr float TANK_GAP_COMMIT_MAX_Y = 532.0f;

constexpr float TANK_ARRIVAL_TOLERANCE = 1.0f;
constexpr float DRY_CORRIDOR_RELEASE = 3.5f;
constexpr float WAVE_STAND_MAX_WALK = 12.0f;

constexpr float FISSURE_CLEAR_RADIUS = 8.0f;
constexpr float FISSURE_STEP = FISSURE_CLEAR_RADIUS + 2.0f;
constexpr uint32 FISSURE_BLAST_LEFT_MS = 4900;
constexpr uint32 FISSURE_SPENT_LEFT_MS = 4500;
constexpr uint32 PORTAL_RUN_SLACK_MS = 1500;

bool InTankGapBand(Player* player)
{
    float const y = player->GetPositionY();
    return y <= TANK_GAP_TURN_MAX_Y && WaveClears(y, Wave::Left);
}

bool ChosenForTankGap(Player* bot)
{
    Player* tank = MainTankOf(bot);
    if (!tank || !OnThePlatform(tank))
        return false;

    std::vector<Player*> healers = LivingRaiders(bot);
    std::erase_if(healers, [](Player* member) { return !PlatformHealer(member); });
    std::size_t const slots = std::min(TANK_GAP_HEALERS, healers.empty() ? 0 : healers.size() - 1);
    std::size_t const humans = std::count_if(healers.begin(), healers.end(), [](Player* healer)
                                             { return !IsDutyBot(healer) && InTankGapBand(healer); });

    std::erase_if(healers, [](Player* healer) { return !IsDutyBot(healer); });
    auto const order = [](Player* healer) { return std::make_pair(PortalSquadMember(healer), healer->GetGUID()); };
    std::sort(healers.begin(), healers.end(), [&](Player* a, Player* b) { return order(a) < order(b); });
    healers.resize(std::min(healers.size(), slots - std::min(slots, humans)));
    return std::find(healers.begin(), healers.end(), bot) != healers.end();
}

std::optional<Point> TankGapStand(Player* bot)
{
    Point const own = At(bot);
    Unit* boss = ViewOf(bot).boss;
    if (!PlayerbotAI::IsHeal(bot) || HasTwilightShift(bot) || ViewOf(bot).wave != Wave::Left || !boss ||
        own.y > TANK_GAP_TURN_MAX_Y)
        return std::nullopt;

    bool const committed = own.y < TANK_GAP_COMMIT_MAX_Y;
    if (!committed && !ChosenForTankGap(bot))
        return std::nullopt;

    bool const inside = own.x >= TANK_GAP_MIN_X && own.x <= TANK_GAP_MAX_X && own.y >= TANK_GAP_MIN_Y &&
                        own.y <= TANK_GAP_MAX_Y;
    if (inside && !InSartharionCone(boss, own))
        return own;

    std::optional<Point> const stand =
        FirstStand(TANK_GAP_STANDS, [boss](Point point) { return !InSartharionCone(boss, point); });
    if (stand || !committed)
        return stand;

    return WaveClears(own.y, Wave::Left)
               ? own
               : Point{std::clamp(own.x, TANK_GAP_MIN_X, TANK_GAP_MAX_X), TANK_GAP_FIRST_Y};
}

float MeleeLeftY(Player* bot)
{
    bool const nearRaid = bot->GetPositionY() > (TANK_LEFT_Y + RAID_LEFT_Y) / 2.0f;
    return nearRaid && SartharionStateOf(bot).drakesGone && ViewOf(bot).wave == Wave::Left ? RAID_LEFT_Y : TANK_LEFT_Y;
}

Point FindCorridor(Player* bot)
{
    FightView const& view = ViewOf(bot);
    bool const right = view.wave == Wave::Right;
    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    float const tankX = right ? TANK_RIGHT_X : TANK_LEFT_X;

    Point hold{mainTank ? tankX : bot->GetPositionX(), view.wave == Wave::Left ? RAID_LEFT_Y : RAID_RIGHT_Y};
    if (std::optional<Point> const gap = TankGapStand(bot))
        return *gap;

    if (view.boss && !HasTwilightShift(bot) && !PlayerbotAI::IsHeal(bot) && !PlayerbotAI::IsRanged(bot))
    {
        bool const dealsOnBoss = SartharionStateOf(bot).drakesGone &&
                                 (IsRaidDpsBot(bot) || PlayerbotAI::IsAssistTank(bot));
        if (mainTank)
            hold.y = right ? TANK_RIGHT_Y : TANK_LEFT_Y;
        else if (bot->GetVictim() == view.boss || dealsOnBoss)
            hold.y = right ? RAID_RIGHT_Y : MeleeLeftY(bot);
    }

    return hold;
}

bool PortalRunBeatsBlast(Player* bot, uint32 fissureLeftMs)
{
    GameObject* portal = TwilightPortalFor(bot);
    if (!portal || !WaveClears(portal->GetPositionY(), ViewOf(bot).wave))
        return false;

    float const run = std::max(bot->GetExactDist2d(portal) - portal->GetInteractionDistance(), 0.0f);
    uint32 const runMs = static_cast<uint32>(run / std::max(bot->GetSpeed(MOVE_RUN), 1.0f) * 1000.0f);
    return fissureLeftMs > FISSURE_BLAST_LEFT_MS + PORTAL_RUN_SLACK_MS + runMs;
}

bool Harmless(Player* bot, Creature* fissure)
{
    TempSummon* summon = fissure->ToTempSummon();
    return summon && summon->GetSummonType() == TEMPSUMMON_TIMED_DESPAWN &&
           (summon->GetTimer() <= FISSURE_SPENT_LEFT_MS || PortalRunBeatsBlast(bot, summon->GetTimer()));
}

std::vector<Creature*> const& FissuresFor(Player* bot)
{
    return Once(ViewOf(bot).fissures,
                [bot]
                {
                    std::vector<Creature*> fissures =
                        OsCreaturesNear(bot, {NpcId::TwilightFissure}, ROOM_SEARCH_RADIUS);
                    std::erase_if(fissures, [](Creature* fissure) { return !InsideRoom(fissure); });
                    return fissures;
                });
}

Creature* FissureUnderfoot(Player* bot)
{
    return NearestTo(bot, FissuresFor(bot), [bot](Creature* fissure)
                     { return bot->IsWithinDist(fissure, FISSURE_CLEAR_RADIUS, false) && !Harmless(bot, fissure); });
}

bool LeftPlatform(Player* bot)
{
    if (!ViewOf(bot).active)
        return false;

    if (!InsideRoom(bot))
        return true;

    bool const atCorner = PlayerbotAI::IsMainTank(bot) &&
                          (!SartharionStateOf(bot).mainTankDragged || MainTankAwaitsBoss(bot));
    return !atCorner && OffThePlatform(At(bot));
}

bool InWavePath(Player* bot)
{
    Wave const wave = ViewOf(bot).wave;
    bool const threatened = HasTwilightShift(bot) ? RealmWaveWait(bot) : wave != Wave::None && Fighting(bot);
    float const y = bot->GetPositionY();
    return threatened && !WaveClears(y, wave) && std::abs(y - CorridorFor(bot).y) > CorridorTolerance(bot);
}
}

void UpdateWaveClock(SartharionEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    Wave const side = ViewOf(bot).wave;
    if (side == Wave::None || (state.waveSummonedMs && getMSTimeDiff(state.waveSummonedMs, now) < WAVE_REARM_MS))
        return;

    state.waveSummonedMs = now;
    state.waveSide = side;
}

WaveForecast ForecastFor(Player* bot)
{
    WaveForecast forecast;
    SartharionEncounterState const& state = SartharionStateOf(bot);
    if (!state.fightStartMs)
        return forecast;

    uint32 const elapsed = getMSTimeDiff(state.waveSummonedMs ? state.waveSummonedMs : state.fightStartMs, getMSTime());
    if (state.waveSummonedMs && elapsed < WAVE_LIFE_MS)
        return {state.waveSide, -static_cast<int32>(elapsed)};

    uint32 const period = state.waveSummonedMs ? WAVE_PERIOD_MS : WAVE_FIRST_MS;
    if (elapsed <= period + WAVE_LATE_MS)
        forecast.dueMs = elapsed < period ? static_cast<int32>(period - elapsed) : 0;

    return forecast;
}

bool LeapHeldByWave(Player* bot)
{
    WaveForecast const forecast = ForecastFor(bot);
    return SartharionStateOf(bot).drakesGone && (forecast.side != Wave::None || forecast.dueMs <= LEAP_WAVE_LEAD_MS);
}

bool OutrunsLeftWave(Player* bot, GameObject* portal)
{
    WaveForecast const wave = ForecastFor(bot);
    if (wave.side != Wave::Left || !SartharionStateOf(bot).loneOffTank)
        return false;

    float const reach = std::max(PortalUseReach(bot, portal) - EXIT_REACH_INSET, 0.0f);
    float const distance = bot->GetExactDist2d(portal);
    float const walk = std::max(distance - reach, 0.0f);
    Point const exit = Ahead(At(portal), Bearing(At(portal), At(bot)), std::min(reach, distance));
    float const dodge = std::max(RAID_LEFT_Y - exit.y, 0.0f);

    float const ageSeconds = -wave.dueMs / 1000.0f;
    float const frontSeconds = WAVE_MOVES_SECONDS + (exit.x - WAVE_HALF_WIDTH - LEFT_WAVE_SPAWN_X) / WAVE_SPEED;
    return ageSeconds + (walk + dodge) / RUN_SPEED + OUTRUN_SLACK_SECONDS < frontSeconds;
}

Stand Walk(Point at, float tolerance) { return {Clamped(at), tolerance, false, std::nullopt}; }

Stand Dash(Point at, float tolerance) { return {Clamped(at), tolerance, true, std::nullopt}; }

Point Settled(Player* bot, Point at)
{
    if (!WaveClears(at.y, ViewOf(bot).wave))
        at.y = CorridorFor(bot).y;

    return Clamped(at);
}

Point CorridorFor(Player* bot)
{
    return Once(ViewOf(bot).corridor, [bot] { return FindCorridor(bot); });
}

float CorridorTolerance(Player* bot)
{
    return PlayerbotAI::IsMainTank(bot) ? TANK_ARRIVAL_TOLERANCE : CORRIDOR_ARRIVAL_TOLERANCE;
}

Stand RaidLine(Player* bot)
{
    SartharionTactics const& tactics = SartharionTacticsOf(SartharionStateOf(bot));
    bool const healer = PlayerbotAI::IsHeal(bot);
    return Walk({healer ? tactics.healerLineX : RAID_LINE_X, CorridorFor(bot).y},
                healer ? tactics.healerLineTolerance : RAID_LINE_TOLERANCE);
}

bool FissureBlocks(Player* bot, Point at)
{
    std::vector<Creature*> const& fissures = FissuresFor(bot);
    return std::any_of(fissures.begin(), fissures.end(), [bot, at](Creature* fissure)
                       { return Distance(At(fissure), at) < FISSURE_CLEAR_RADIUS && !Harmless(bot, fissure); });
}

SartharionMechanic MechanicOf(Player* bot)
{
    return Once(ViewOf(bot).mechanic,
                [bot]
                {
                    if (LeftPlatform(bot))
                        return SartharionMechanic::OffPlatform;
                    if (InWavePath(bot))
                        return SartharionMechanic::Tsunami;
                    return Fighting(bot) && FissureUnderfoot(bot) ? SartharionMechanic::Fissure
                                                                  : SartharionMechanic::None;
                });
}

bool DodgeLive(Player* bot)
{
    FightView const& view = ViewOf(bot);
    return view.active && (view.wave != Wave::None || FissureUnderfoot(bot));
}

std::optional<Stand> PlatformReturn(Player* bot)
{
    if (IsOffTank(bot))
        return Dash(OffTankAnchor(bot));

    return Dash({PlayerbotAI::IsMainTank(bot) ? CorridorFor(bot).x : RaidLine(bot).at.x, CorridorFor(bot).y});
}

std::optional<Stand> WaveDodge(Player* bot)
{
    WaveStand const stand = MeleeWaveStand(bot);
    if (stand.kind == WaveStand::Walk && Distance(At(bot), stand.at) <= WAVE_STAND_MAX_WALK)
        return Dash(stand.at);

    return Dash(CorridorFor(bot), CorridorTolerance(bot));
}

std::optional<Stand> FissureStep(Player* bot)
{
    Unit* fissure = FissureUnderfoot(bot);
    FightView const& view = ViewOf(bot);
    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    if (!fissure || (mainTank && view.wave != Wave::None))
        return std::nullopt;

    Point const own = At(bot);
    Point const from = At(fissure);
    float const stepX = mainTank ? CorridorFor(bot).x : own.x;
    float const stepY = WaveClears(own.y, view.wave) ? own.y : CorridorFor(bot).y;
    Point const south = Clamped({stepX, from.y - FISSURE_STEP});
    Point const north = Clamped({stepX, from.y + FISSURE_STEP});
    Point const east = Clamped({from.x + FISSURE_STEP, stepY});
    Point const west = Clamped({from.x - FISSURE_STEP, stepY});

    bool const tank = mainTank || IsOffTank(bot);
    std::array<Point, 4> const steps =
        tank ? std::array<Point, 4>{south, north, east, west} : std::array<Point, 4>{east, west, north, south};

    auto const cost = [&](Point step)
    {
        float const clearance = Distance(step, from);
        if (clearance < FISSURE_CLEAR_RADIUS)
            return 1000.0f - clearance;

        return tank ? 0.0f : Distance(step, own);
    };
    auto const dry = [&](Point step) { return WaveClears(step.y, view.wave); };
    auto const safe = [&](Point step)
    {
        bool const crosses = (own.x - from.x) * (step.x - own.x) + (own.y - from.y) * (step.y - own.y) < 0.0f;
        return dry(step) && !crosses && !InSartharionCone(view.boss, step) && !InFlameBreath(view.boss, step) &&
               !InDrakesBreath(bot, step);
    };

    std::optional<Point> step = tank ? std::nullopt : CheapestStand(steps, cost, safe);
    if (!step)
        step = CheapestStand(steps, cost, dry);

    return step ? std::optional<Stand>(Dash(*step)) : std::nullopt;
}

std::optional<Stand> RaidHold(Player* bot)
{
    if ((!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot)) || !Fighting(bot) || PullFrontKeepsOffLine(bot))
        return std::nullopt;

    Point const corridor = CorridorFor(bot);
    bool const dry = ViewOf(bot).wave == Wave::None;
    float const release = dry ? DRY_CORRIDOR_RELEASE : CORRIDOR_ARRIVAL_TOLERANCE;
    bool const inCorridor = std::abs(bot->GetPositionY() - corridor.y) <= release;
    Stand const hold = inCorridor ? RaidLine(bot) : Walk(corridor);
    bool const onLine = inCorridor && std::abs(bot->GetPositionX() - hold.at.x) <= hold.tolerance;
    if (onLine || (inCorridor && !dry) || FissureBlocks(bot, inCorridor ? hold.at : corridor))
        return std::nullopt;

    return hold;
}
}
