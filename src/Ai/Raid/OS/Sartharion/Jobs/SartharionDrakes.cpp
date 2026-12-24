/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionDrakes.h"

#include "Creature.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MoveSpline.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "SartharionDodges.h"
#include "SartharionFlank.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTsunami.h"
#include "Timer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <string>

namespace OsSartharion
{
namespace
{
constexpr float LANDING_PATH_END_YARDS = 2.5f;
constexpr float LANDING_WALK_SECONDS = 3.0f;

constexpr float TAUNT_SEARCH_RANGE = 40.0f;

constexpr int32 WAVE_STAND_BEARINGS = 24;
constexpr float WAVE_STAND_GAP_Y = 12.0f;
constexpr float WAVE_STAND_CLAMP_SLACK = 0.5f;
constexpr float WAVE_STAND_FLANK_COST = 6.0f;

std::array<uint32, 3> const DRAKES_NEWEST_FIRST = {OS_DATA_VESPERON, OS_DATA_SHADRON, OS_DATA_TENEBRON};

Creature* DrakeOf(Player* bot, uint32 dataId)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return nullptr;

    Creature* drake = bot->GetMap()->GetCreature(instance->GetGuidData(dataId));
    if (!drake || !drake->IsAlive() || !bot->InSamePhase(drake) || !bot->IsWithinDist(drake, ROOM_SEARCH_RADIUS))
        return nullptr;

    return drake;
}

bool Landed(Creature const* drake) { return !drake->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && InsideRoom(drake); }

bool DrakeGone(Player* bot, uint32 dataId)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return false;

    Creature* drake = bot->GetMap()->GetCreature(instance->GetGuidData(dataId));
    return !drake || !drake->IsAlive();
}

Position const* DrakeTankSpotFor(Player* bot, uint32 entry)
{
    switch (entry)
    {
        case NpcId::Tenebron:
            return &TENEBRON_TANK_SPOT;
        case NpcId::Shadron:
            return LoneOffTankRaid(bot) ? &VESPERON_TANK_SPOT : &SHADRON_TANK_SPOT;
        case NpcId::Vesperon:
            return &VESPERON_TANK_SPOT;
        default:
            return &OFFTANK_IDLE_SPOT;
    }
}

bool PicksUpShadron(Player* bot, Unit* drake, bool inbound)
{
    return drake && drake->GetEntry() == NpcId::Shadron && LoneOffTankRaid(bot) &&
           (inbound || drake->GetVictim() != bot);
}

bool InTauntRange(Player* bot, Unit* unit)
{
    return LoneOffTankRaid(bot) ? bot->IsWithinCombatRange(unit, LAVA_BLAZE_TAUNT_RANGE)
                                : bot->GetExactDist2d(unit) <= LAVA_BLAZE_TAUNT_RANGE;
}

bool HoldsEveryDrake(Player* bot)
{
    std::vector<Unit*> const drakes = LandedDrakes(bot);
    return !drakes.empty() && std::all_of(drakes.begin(), drakes.end(),
                                          [bot](Unit const* drake) { return drake->GetVictim() == bot; });
}

bool ChaseStand(Player* bot, Unit* drake, Position& stand)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    if (!state || !state->offTankChase || state->offTankDrake != drake->GetGUID() || HoldsDrakeBesides(bot, drake))
        return false;

    float x = bot->GetPositionX();
    float y = bot->GetPositionY();
    if (!bot->IsWithinMeleeRange(drake))
    {
        float const bearing = drake->GetAngle(&stand);
        float const reach = std::max(bot->GetMeleeRange(drake) - FLANK_STAND_BACK, 1.0f);
        x = drake->GetPositionX() + reach * std::cos(bearing);
        y = drake->GetPositionY() + reach * std::sin(bearing);
        if (!WaveClearsY(y, ClassifyTsunamiWave(bot)))
            y = SafeCorridorY(bot);
    }
    ClampDestination(x, y);

    Position const point(x, y, bot->GetPositionZ(), 0.0f);
    if (InSartharionCone(GetSartharion(bot), point))
        return false;

    stand = point;
    return true;
}

bool InBreath(Unit* boss, std::vector<Unit*> const& drakes, Position const& point)
{
    return InFlameBreath(boss, point) ||
           std::any_of(drakes.begin(), drakes.end(), [&point](Unit* drake) { return InDrakeBreath(drake, point); });
}

bool InParryArc(Unit* drake, Position const& point) { return drake->HasInArc(static_cast<float>(M_PI), &point); }

bool NearestWaveStand(Player* bot, Unit* drake, TsunamiWave wave, Position& stand)
{
    Unit* boss = GetSartharion(bot);
    std::vector<Unit*> const drakes = LandedDrakes(bot);
    bool const clearNow = WaveClearsY(bot->GetPositionY(), wave);
    float const reach = std::max(bot->GetMeleeRange(drake) - FLANK_STAND_BACK, 1.0f);

    float best = 0.0f;
    bool found = false;
    for (int32 i = 0; i < WAVE_STAND_BEARINGS; ++i)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * i / WAVE_STAND_BEARINGS;
        float x = drake->GetPositionX() + reach * std::cos(bearing);
        float y = drake->GetPositionY() + reach * std::sin(bearing);
        if (!WaveClearsY(y, wave) || (clearNow && std::abs(y - bot->GetPositionY()) > WAVE_STAND_GAP_Y))
            continue;

        float const rawX = x;
        float const rawY = y;
        ClampDestination(x, y);
        if (std::abs(x - rawX) + std::abs(y - rawY) > WAVE_STAND_CLAMP_SLACK)
            continue;

        Position const point(x, y, bot->GetPositionZ(), 0.0f);
        if (InParryArc(drake, point))
            continue;

        float const cost = bot->GetExactDist2d(x, y) + (BehindDrake(drake, point) ? 0.0f : WAVE_STAND_FLANK_COST);
        if (found && cost >= best)
            continue;

        if (InBreath(boss, drakes, point) || FissureBlocks(bot, x, y))
            continue;

        stand = point;
        best = cost;
        found = true;
    }
    return found;
}

WaveStand ComputeMeleeWaveStand(Player* bot, Position& stand)
{
    if (!OnThePlatform(bot) || !IsRaidDpsBot(bot) || !PlayerbotAI::IsMelee(bot))
        return WaveStand::None;

    Unit* drake = bot->GetVictim();
    TsunamiWave const wave = ClassifyTsunamiWave(bot);
    if (wave == TsunamiWave::None || !drake || !IsDrakeEntry(drake->GetEntry()) ||
        !NearestWaveStand(bot, drake, wave, stand))
    {
        return WaveStand::None;
    }

    bool const held = bot->IsWithinMeleeRange(drake) && WaveClearsY(bot->GetPositionY(), wave) &&
                      !InParryArc(drake, *bot) && !InBreath(GetSartharion(bot), LandedDrakes(bot), *bot);
    return held ? WaveStand::Held : WaveStand::Walk;
}
}

Position const* LandingPositionFor(uint32 entry)
{
    switch (entry)
    {
        case NpcId::Tenebron:
            return &TENEBRON_LANDING;
        case NpcId::Shadron:
            return &SHADRON_LANDING;
        case NpcId::Vesperon:
            return &VESPERON_LANDING;
        default:
            return nullptr;
    }
}

Unit* FindInboundDrake(Player* bot)
{
    Unit* soonest = nullptr;
    float bestEta = 0.0f;
    for (uint32 const dataId : DRAKES_NEWEST_FIRST)
    {
        Creature* drake = DrakeOf(bot, dataId);
        if (!drake || !drake->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        float const eta = SecondsUntilLanding(drake);
        if (eta < 0.0f)
            continue;

        if (!soonest || eta < bestEta)
        {
            soonest = drake;
            bestEta = eta;
        }
    }
    return soonest;
}

Unit* LandingDrake(Player* bot)
{
    Unit* drake = FindInboundDrake(bot);
    return drake && SecondsUntilLanding(drake) <= LANDING_WALK_SECONDS ? drake : nullptr;
}

float SecondsUntilLanding(Unit* drake)
{
    if (!drake)
        return -1.0f;

    Position const* landing = LandingPositionFor(drake->GetEntry());
    if (!landing || !drake->movespline->Initialized() || drake->movespline->Finalized())
        return -1.0f;

    G3D::Vector3 const end = drake->movespline->FinalDestination();
    if (landing->GetExactDist(end.x, end.y, end.z) > LANDING_PATH_END_YARDS)
        return -1.0f;

    return drake->movespline->timeElapsed() / 1000.0f;
}

std::vector<Unit*> LandedDrakes(Player* bot)
{
    std::vector<Unit*> landed;
    for (uint32 const dataId : DRAKES_NEWEST_FIRST)
    {
        Creature* drake = DrakeOf(bot, dataId);
        if (drake && Landed(drake))
            landed.push_back(drake);
    }
    return landed;
}

Unit* NewestLandedDrake(Player* bot)
{
    std::vector<Unit*> const landed = LandedDrakes(bot);
    return landed.empty() ? nullptr : landed.front();
}

Unit* LandedTenebron(Player* bot)
{
    Creature* tenebron = DrakeOf(bot, OS_DATA_TENEBRON);
    return tenebron && Landed(tenebron) ? tenebron : nullptr;
}

Unit* LandedShadron(Player* bot)
{
    Creature* shadron = DrakeOf(bot, OS_DATA_SHADRON);
    return shadron && Landed(shadron) ? shadron : nullptr;
}

bool TenebronGone(Player* bot) { return DrakeGone(bot, OS_DATA_TENEBRON); }

bool ShadronGone(Player* bot) { return DrakeGone(bot, OS_DATA_SHADRON); }

bool VesperonGone(Player* bot) { return DrakeGone(bot, OS_DATA_VESPERON); }

bool EveryDrakeGone(Player* bot) { return TenebronGone(bot) && ShadronGone(bot) && VesperonGone(bot); }

bool HoldsDrakeBesides(Player* tank, Unit const* except)
{
    for (Unit* drake : LandedDrakes(tank))
        if (drake != except && drake->GetVictim() == tank)
            return true;

    return false;
}

Unit* OffTankChargeFor(Player* bot)
{
    if (Unit* drake = NewestLandedDrake(bot))
        return drake;

    if (OffTankAtPile(bot))
        return PileAddFor(bot);

    return FindUnitByEntries(bot, OFFTANK_PICKUP_ENTRIES, LAVA_BLAZE_TAUNT_RANGE);
}

Unit* OffTankTauntTarget(Player* bot)
{
    if (!bot)
        return nullptr;

    Unit* nearest = nullptr;
    float best = 0.0f;
    for (Unit* drake : LandedDrakes(bot))
    {
        if (drake->GetVictim() == bot)
            continue;

        if (!InTauntRange(bot, drake))
            continue;

        float const distance = bot->GetExactDist2d(drake);
        if (!nearest || distance < best)
        {
            nearest = drake;
            best = distance;
        }
    }
    return nearest;
}

Unit* OffTankAddTauntTarget(Player* bot)
{
    if (!bot || FindInboundDrake(bot) || !HoldsEveryDrake(bot) || !LoneOffTankRaid(bot))
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, OFFTANK_PICKUP_ENTRIES, TAUNT_SEARCH_RANGE);

    Unit* nearest = nullptr;
    bool onHealer = false;
    float best = 0.0f;
    for (Creature* add : found)
    {
        if (!add || !add->IsAlive() || add->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || !InsideRoom(add) ||
            !InTauntRange(bot, add))
        {
            continue;
        }

        Player* victim = add->GetVictim() ? add->GetVictim()->ToPlayer() : nullptr;
        if (!victim)
            continue;

        bool const healer = PlayerbotAI::IsHeal(victim);
        if (!healer && !PlatformDealer(victim))
            continue;

        float const distance = bot->GetExactDist2d(add);
        if (!nearest || (healer != onHealer ? healer : distance < best))
        {
            nearest = add;
            onHealer = healer;
            best = distance;
        }
    }
    return nearest;
}

bool OffTankStand(Player* bot, Unit* drake, bool inbound, Position& stand)
{
    bool const pickup = PicksUpShadron(bot, drake, inbound);
    Position const* spot = &OFFTANK_IDLE_SPOT;
    if (pickup)
        spot = &SHADRON_PICKUP_SPOT;
    else if (drake)
        spot = DrakeTankSpotFor(bot, drake->GetEntry());

    bool const onSpot = WaveClearsY(spot->GetPositionY(), ClassifyTsunamiWave(bot));
    float const x = pickup && !onSpot ? SHADRON_PICKUP_RIGHT_X : spot->GetPositionX();
    float const y = onSpot ? spot->GetPositionY() : SafeCorridorY(bot);
    stand = Position(x, y, bot->GetPositionZ(), 0.0f);
    return onSpot;
}

Position OffTankAnchor(Player* bot)
{
    if (!bot)
        return Position();

    if (OffTankAtPile(bot))
    {
        Position pile;
        return OffTankPileStand(bot, pile) ? pile : bot->GetPosition();
    }

    Unit* inbound = LandingDrake(bot);
    Unit* drake = inbound ? inbound : NewestLandedDrake(bot);
    Position anchor;
    OffTankStand(bot, drake, inbound != nullptr, anchor);
    if (drake && !inbound)
        ChaseStand(bot, drake, anchor);

    return anchor;
}

void UpdateOffTankChase(SartharionEncounterState& state, Player* bot)
{
    if (!IsOffTank(bot))
        return;

    Unit* drake = OnThePlatform(bot) ? NewestLandedDrake(bot) : nullptr;
    ObjectGuid const guid = drake ? drake->GetGUID() : ObjectGuid::Empty;
    if (guid != state.offTankDrake)
    {
        state.offTankDrake = guid;
        state.offTankChaseFlipMs = 0;
        state.offTankChase = false;
    }

    Unit* victim = drake ? drake->GetVictim() : nullptr;
    bool const loose = victim && victim != bot;
    if (loose == state.offTankChase)
    {
        state.offTankChaseFlipMs = 0;
        state.offTankChase = loose;
        return;
    }

    uint32 const now = getMSTime();
    if (!state.offTankChaseFlipMs)
        state.offTankChaseFlipMs = now;

    if (getMSTimeDiff(state.offTankChaseFlipMs, now) < (loose ? LOOSE_DRAKE_MS : REGAINED_DRAKE_MS))
        return;

    state.offTankChaseFlipMs = 0;
    state.offTankChase = loose;
}

bool BehindDrake(Unit* drake, Position const& point)
{
    if (!drake)
        return false;

    float const front = 2.0f * DRAKE_REAR_GATE_DEGREES * static_cast<float>(M_PI) / 180.0f;
    return !drake->HasInArc(front, &point);
}

bool InDrakeBreath(Unit* drake, Position const& point)
{
    if (!drake || drake->GetExactDist2d(point.GetPositionX(), point.GetPositionY()) > DRAKE_BREATH_RANGE)
        return false;

    return drake->HasInArc((DRAKE_BREATH_DEGREES + DRAKE_BREATH_MARGIN_DEGREES) * static_cast<float>(M_PI) / 180.0f,
                           &point);
}

WaveStand MeleeWaveStand(Player* bot, Position& stand)
{
    return ComputeMeleeWaveStand(bot, stand);
}
}
