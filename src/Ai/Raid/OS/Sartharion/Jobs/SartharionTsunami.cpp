/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTsunami.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Group.h"
#include "GroupReference.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "Timer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <utility>
#include <vector>

namespace OsSartharion
{
namespace
{
std::array<int32, 9> const LEFT_WAVE_Y = {476, 484, 492, 524, 532, 540, 572, 580, 588};
std::array<int32, 6> const RIGHT_WAVE_Y = {500, 508, 516, 548, 556, 564};

constexpr float TSUNAMI_LETHAL_HALF_WIDTH = 8.5f;
constexpr float TSUNAMI_SPENT_SCALE = 0.5f;
constexpr uint32 TSUNAMI_LIFE_MS = 11000;
constexpr uint32 TSUNAMI_REARM_MS = 15000;
constexpr uint32 TSUNAMI_FIRST_MS = 20000;
constexpr uint32 TSUNAMI_PERIOD_MS = 25000;
constexpr uint32 TSUNAMI_LATE_MS = 3000;
constexpr int32 LEAP_WAVE_LEAD_MS = 3000;

constexpr float LEFT_WAVE_SPAWN_X = 3211.0f;
constexpr float WAVE_MOVES_SECONDS = 3.4f;
constexpr float WAVE_SPEED = 14.5f;
constexpr float RUN_SPEED = 7.0f;
constexpr float OUTRUN_SLACK_SECONDS = 0.6f;
constexpr float EXIT_REACH_INSET = 1.0f;

constexpr std::size_t TANK_GAP_HEALERS = 2;
constexpr std::array<float, 3> TANK_GAP_YS = {508.0f, 512.0f, 504.0f};
constexpr std::array<float, 3> TANK_GAP_XS = {3245.0f, 3240.0f, 3250.0f};
constexpr float TANK_GAP_MIN_X = 3240.0f;
constexpr float TANK_GAP_MAX_X = 3250.0f;
constexpr float TANK_GAP_MIN_Y = 504.0f;
constexpr float TANK_GAP_MAX_Y = 512.0f;
constexpr float TANK_GAP_TURN_MAX_Y = RAID_CORRIDOR_RIGHT_Y + CORRIDOR_ARRIVAL_TOLERANCE;
constexpr float TANK_GAP_COMMIT_MAX_Y = 532.0f;

constexpr float HEALER_LINE_X = 3244.0f;
constexpr float HEALER_LINE_TOLERANCE_X = 3.5f;

struct TankGap
{
    bool taken = false;
    float x = 0.0f;
    float y = 0.0f;
};

template <size_t N>
float NearestWaveLine(float y, std::array<int32, N> const& lines)
{
    float best = std::fabs(y - static_cast<float>(lines[0]));
    for (int32 const line : lines)
        best = std::min(best, std::fabs(y - static_cast<float>(line)));

    return best;
}

TsunamiWave WaveSideOf(Creature const* tsunami)
{
    int32 const y = int32(tsunami->GetPositionY());
    if (std::find(LEFT_WAVE_Y.begin(), LEFT_WAVE_Y.end(), y) != LEFT_WAVE_Y.end())
        return TsunamiWave::Left;
    if (std::find(RIGHT_WAVE_Y.begin(), RIGHT_WAVE_Y.end(), y) != RIGHT_WAVE_Y.end())
        return TsunamiWave::Right;

    return TsunamiWave::None;
}

Player* PlatformEyes(Player* bot)
{
    if (!bot)
        return nullptr;

    if (!HasTwilightShift(bot))
        return bot;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* fallback = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != OS_MAP_ID || HasTwilightShift(member) ||
            !InsideRoom(member))
        {
            continue;
        }

        if (PlayerbotAI::IsMainTank(member) || IsOffTank(member))
            return member;

        if (!fallback)
            fallback = member;
    }
    return fallback;
}

void CollectTsunamis(Player* bot, std::list<Creature*>& out)
{
    if (Player* eyes = PlatformEyes(bot))
        eyes->GetCreatureListWithEntryInGrid(out, NpcId::FlameTsunami, ROOM_SEARCH_RADIUS);
}

TsunamiWave ComputeTsunamiWave(Player* bot)
{
    std::list<Creature*> tsunamis;
    CollectTsunamis(bot, tsunamis);

    for (Creature* tsunami : tsunamis)
    {
        if (!tsunami || !tsunami->IsAlive() || tsunami->GetObjectScale() < TSUNAMI_SPENT_SCALE)
            continue;

        switch (WaveSideOf(tsunami))
        {
            case TsunamiWave::Left:
                if (tsunami->GetPositionX() <= bot->GetPositionX() + TSUNAMI_LETHAL_HALF_WIDTH)
                    return TsunamiWave::Left;
                break;
            case TsunamiWave::Right:
                if (tsunami->GetPositionX() >= bot->GetPositionX() - TSUNAMI_LETHAL_HALF_WIDTH)
                    return TsunamiWave::Right;
                break;
            default:
                break;
        }
    }

    return TsunamiWave::None;
}

float MeleeLeftHoldY(Player* bot)
{
    bool const nearRaid = bot->GetPositionY() > (TANK_CORRIDOR_LEFT_Y + RAID_CORRIDOR_LEFT_Y) / 2.0f;
    return nearRaid && DrakesGone(bot) && ClassifyTsunamiWave(bot) == TsunamiWave::Left ? RAID_CORRIDOR_LEFT_Y
                                                                                       : TANK_CORRIDOR_LEFT_Y;
}

bool LoneOffTankHealer(Player* bot) { return PlayerbotAI::IsHeal(bot) && LoneOffTankRaid(bot); }

bool InTankGapBand(Player* player)
{
    float const y = player->GetPositionY();
    return y <= TANK_GAP_TURN_MAX_Y && WaveClearsY(y, TsunamiWave::Left);
}

std::vector<Player*> TankGapHealers(Player* bot)
{
    std::vector<Player*> gap;
    Group* group = bot ? bot->GetGroup() : nullptr;
    Player* tank = bot ? EncounterHelpers::GetGroupMainTank(bot) : nullptr;
    if (!group || !tank || !OnThePlatform(tank))
        return gap;

    std::vector<std::pair<bool, Player*>> bots;
    std::size_t healers = 0;
    std::size_t playersInGap = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!PlatformHealer(member))
            continue;

        ++healers;
        if (IsOsDutyBot(member))
            bots.emplace_back(PortalSquadMember(member), member);
        else if (InTankGapBand(member))
            ++playersInGap;
    }

    std::sort(bots.begin(), bots.end(),
              [](std::pair<bool, Player*> const& lhs, std::pair<bool, Player*> const& rhs)
              {
                  return std::make_pair(lhs.first, lhs.second->GetGUID()) <
                         std::make_pair(rhs.first, rhs.second->GetGUID());
              });

    std::size_t const slots = std::min(TANK_GAP_HEALERS, healers ? healers - 1 : 0);
    std::size_t const count = std::min(bots.size(), slots - std::min(slots, playersInGap));
    for (std::size_t i = 0; i < count; ++i)
        gap.push_back(bots[i].second);

    return gap;
}

bool TankGapSpot(Player* bot, Unit* boss, float& x, float& y)
{
    float const ownX = bot->GetPositionX();
    float const ownY = bot->GetPositionY();
    if (ownX >= TANK_GAP_MIN_X && ownX <= TANK_GAP_MAX_X && ownY >= TANK_GAP_MIN_Y && ownY <= TANK_GAP_MAX_Y &&
        !InSartharionCone(boss, *bot))
    {
        x = ownX;
        y = ownY;
        return true;
    }

    for (float const gapY : TANK_GAP_YS)
    {
        for (float const gapX : TANK_GAP_XS)
        {
            if (InSartharionCone(boss, Position(gapX, gapY, bot->GetPositionZ(), 0.0f)))
                continue;

            x = gapX;
            y = gapY;
            return true;
        }
    }
    return false;
}

TankGap ComputeTankGap(Player* bot)
{
    TankGap gap;
    if (!PlayerbotAI::IsHeal(bot) || HasTwilightShift(bot) || ClassifyTsunamiWave(bot) != TsunamiWave::Left)
        return gap;

    Unit* boss = GetSartharion(bot);
    float const ownY = bot->GetPositionY();
    if (!boss || ownY > TANK_GAP_TURN_MAX_Y)
        return gap;

    bool const committed = ownY < TANK_GAP_COMMIT_MAX_Y;
    if (!committed)
    {
        std::vector<Player*> const healers = TankGapHealers(bot);
        if (std::find(healers.begin(), healers.end(), bot) == healers.end())
            return gap;
    }

    gap.taken = TankGapSpot(bot, boss, gap.x, gap.y);
    if (!gap.taken && committed)
    {
        bool const inGap = WaveClearsY(ownY, TsunamiWave::Left);
        gap.taken = true;
        gap.x = inGap ? bot->GetPositionX() : std::clamp(bot->GetPositionX(), TANK_GAP_MIN_X, TANK_GAP_MAX_X);
        gap.y = inGap ? ownY : TANK_GAP_YS[0];
    }
    return gap;
}

TankGap TankGapFor(Player* bot)
{
    thread_local ObjectGuid cachedFor;
    thread_local uint32 cachedAtMs = 0;
    thread_local TankGap cached;

    uint32 const now = getMSTime();
    if (cachedAtMs != now || !cachedAtMs || cachedFor != bot->GetGUID())
    {
        cachedFor = bot->GetGUID();
        cachedAtMs = now;
        cached = ComputeTankGap(bot);
    }
    return cached;
}
}

TsunamiWave ClassifyTsunamiWave(Player* bot)
{
    thread_local ObjectGuid cachedFor;
    thread_local uint32 cachedAtMs = 0;
    thread_local TsunamiWave cached = TsunamiWave::None;

    uint32 const now = getMSTime();
    if (cachedAtMs != now || !cachedAtMs || cachedFor != bot->GetGUID())
    {
        cachedFor = bot->GetGUID();
        cachedAtMs = now;
        cached = ComputeTsunamiWave(bot);
    }

    return cached;
}

void UpdateTsunamiClock(SartharionEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (state.waveSummonedMs && getMSTimeDiff(state.waveSummonedMs, now) < TSUNAMI_REARM_MS)
        return;

    TsunamiWave const side = ClassifyTsunamiWave(bot);
    if (side == TsunamiWave::None)
        return;

    state.waveSummonedMs = now;
    state.waveSide = side;
}

TsunamiForecast TsunamiForecastFor(Player* bot)
{
    TsunamiForecast forecast;
    SartharionEncounterState const* state = SartharionStateOf(bot);
    if (!state)
        return forecast;

    uint32 const now = getMSTime();
    if (state->waveSummonedMs)
    {
        uint32 const age = getMSTimeDiff(state->waveSummonedMs, now);
        if (age < TSUNAMI_LIFE_MS)
        {
            forecast.side = state->waveSide;
            forecast.dueMs = -static_cast<int32>(age);
            return forecast;
        }
    }

    uint32 const anchor = state->waveSummonedMs ? state->waveSummonedMs : state->fightStartMs;
    uint32 const period = state->waveSummonedMs ? TSUNAMI_PERIOD_MS : TSUNAMI_FIRST_MS;
    uint32 const elapsed = getMSTimeDiff(anchor, now);
    if (elapsed <= period + TSUNAMI_LATE_MS)
        forecast.dueMs = elapsed < period ? static_cast<int32>(period - elapsed) : 0;

    return forecast;
}

bool LeapHeldByWave(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!DrakesGone(bot))
        return false;

    TsunamiForecast const forecast = TsunamiForecastFor(bot);
    return forecast.side != TsunamiWave::None || forecast.dueMs <= LEAP_WAVE_LEAD_MS;
}

bool WaveClearsY(float y, TsunamiWave wave)
{
    float const margin = TSUNAMI_LETHAL_HALF_WIDTH + CORRIDOR_ARRIVAL_TOLERANCE;

    switch (wave)
    {
        case TsunamiWave::Left:
            return NearestWaveLine(y, LEFT_WAVE_Y) >= margin;
        case TsunamiWave::Right:
            return NearestWaveLine(y, RIGHT_WAVE_Y) >= margin;
        default:
            return true;
    }
}

bool OutrunsLeftWave(Player* bot, GameObject* portal)
{
    TsunamiForecast const wave = TsunamiForecastFor(bot);
    if (wave.side != TsunamiWave::Left || !LoneOffTankRaid(bot))
        return false;

    float const reach = std::max(PortalUseReach(bot, portal) - EXIT_REACH_INSET, 0.0f);
    float const distance = bot->GetExactDist2d(portal);
    float const walk = std::max(distance - reach, 0.0f);
    float const share = distance > reach ? reach / distance : 1.0f;
    float const x = portal->GetPositionX() + (bot->GetPositionX() - portal->GetPositionX()) * share;
    float const y = portal->GetPositionY() + (bot->GetPositionY() - portal->GetPositionY()) * share;
    float const dodge = std::max(RAID_CORRIDOR_LEFT_Y - y, 0.0f);

    float const ageSeconds = -wave.dueMs / 1000.0f;
    float const frontSeconds = WAVE_MOVES_SECONDS + (x - TSUNAMI_LETHAL_HALF_WIDTH - LEFT_WAVE_SPAWN_X) / WAVE_SPEED;
    return ageSeconds + (walk + dodge) / RUN_SPEED + OUTRUN_SLACK_SECONDS < frontSeconds;
}

CorridorGroup CorridorGroupFor(Player* bot)
{
    if (!bot)
        return CorridorGroup::Raid;

    if (HasTwilightShift(bot))
        return CorridorGroup::Raid;

    if (PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsRanged(bot))
        return CorridorGroup::Raid;

    Unit* boss = GetSartharion(bot);
    if (!boss)
        return CorridorGroup::Raid;

    if (PlayerbotAI::IsMainTank(bot))
        return CorridorGroup::Tank;

    bool const onBoss =
        bot->GetVictim() == boss || (DrakesGone(bot) && (IsRaidDpsBot(bot) || PlayerbotAI::IsAssistTank(bot)));
    return onBoss ? CorridorGroup::Melee : CorridorGroup::Raid;
}

float SafeCorridorY(Player* bot)
{
    CorridorGroup const group = CorridorGroupFor(bot);
    TsunamiWave const wave = ClassifyTsunamiWave(bot);

    float y;
    TankGap const gap = TankGapFor(bot);

    if (group == CorridorGroup::Melee)
        y = wave == TsunamiWave::Right ? RAID_CORRIDOR_RIGHT_Y : MeleeLeftHoldY(bot);
    else if (group == CorridorGroup::Tank)
        y = wave == TsunamiWave::Right ? TANK_CORRIDOR_RIGHT_Y : TANK_CORRIDOR_LEFT_Y;
    else if (gap.taken)
        y = gap.y;
    else
        y = wave == TsunamiWave::Left ? RAID_CORRIDOR_LEFT_Y : RAID_CORRIDOR_RIGHT_Y;

    return y;
}

float CorridorHoldX(Player* bot)
{
    if (PlayerbotAI::IsMainTank(bot))
        return TankHoldX(bot);

    TankGap const gap = TankGapFor(bot);
    return gap.taken ? gap.x : bot->GetPositionX();
}

float TankHoldX(Player* bot)
{
    return ClassifyTsunamiWave(bot) == TsunamiWave::Right ? TANK_HOLD_RIGHT_X : TANK_HOLD_LEFT_X;
}

float CorridorToleranceFor(Player* bot)
{
    return bot && PlayerbotAI::IsMainTank(bot) ? TANK_ARRIVAL_TOLERANCE : CORRIDOR_ARRIVAL_TOLERANCE;
}

float RaidLineX(Player* bot)
{
    float x = LoneOffTankHealer(bot) ? HEALER_LINE_X : RAID_ENTRY_ANCHOR_X + RAID_LINE_OFFSET_X;
    float y = SafeCorridorY(bot);
    ClampDestination(x, y);
    return x;
}

float RaidLineToleranceX(Player* bot)
{
    return LoneOffTankHealer(bot) ? HEALER_LINE_TOLERANCE_X : RAID_LINE_TOLERANCE_X;
}
}
