/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirShed.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "Creature.h"
#include "MotionMaster.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "HodirCommon.h"
#include "HodirIcicles.h"
#include "HodirStands.h"
#include "HodirState.h"
#include "HodirTanks.h"

using namespace EncounterHelpers;

namespace UldHodir
{
bool GetHodirStarlightZoneAt(PlayerbotAI* /*botAI*/, Player* bot, Position& out)
{
    if (!bot)
        return false;

    std::vector<Position> const zones =
        GetDynamicObjectPositions(bot, ULDUAR_HODIR_STARLIGHT_SEARCH_RADIUS, SPELL_HODIR_STARLIGHT);

    bool found = false;
    float bestDist = 0.0f;
    for (Position const& zone : zones)
    {
        float const dist = bot->GetExactDist2d(&zone);
        if (dist > ULDUAR_HODIR_STARLIGHT_RADIUS)
            continue;

        if (!found || dist < bestDist)
        {
            out = zone;
            bestDist = dist;
            found = true;
        }
    }

    return found;
}

static bool DeriveHodirShuttleLeg(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!bot)
        return false;

    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    if (mainTank || PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
    {
        HodirHoldLatch const* hold = HodirHoldOf(botAI, bot);
        if (!hold)
            return false;

        Position const spot = HodirTankSpot(bot, GetHodir(botAI), *hold, !mainTank);

        float const axis = mainTank ? hold->bearing + static_cast<float>(M_PI) / 2.0f : hold->bearing;
        float const dx = std::cos(axis) * ULDUAR_HODIR_SHUTTLE_HALF_LEG;
        float const dy = std::sin(axis) * ULDUAR_HODIR_SHUTTLE_HALF_LEG;

        Position const legA = ValidateStaticFloorPoint(
            bot, Position(spot.GetPositionX() + dx, spot.GetPositionY() + dy, spot.GetPositionZ()));
        Position const legB = ValidateStaticFloorPoint(
            bot, Position(spot.GetPositionX() - dx, spot.GetPositionY() - dy, spot.GetPositionZ()));

        out = bot->GetExactDist2d(&legA) > bot->GetExactDist2d(&legB) ? legA : legB;
        return true;
    }

    if (IsHodirFlashFreezeIncoming(botAI) && IsHodirInLandedShelter(botAI, bot))
    {
        Creature* shelter = GetHodirShelter(botAI, bot);
        float const bearing = std::atan2(bot->GetPositionY() - shelter->GetPositionY(),
                                         bot->GetPositionX() - shelter->GetPositionX());
        float const dx = std::cos(bearing) * ULDUAR_HODIR_SHELTER_SHED_RADIUS;
        float const dy = std::sin(bearing) * ULDUAR_HODIR_SHELTER_SHED_RADIUS;

        Position const legA = ValidateStaticFloorPoint(
            bot, Position(shelter->GetPositionX() + dx, shelter->GetPositionY() + dy, shelter->GetPositionZ()));
        Position const legB = ValidateStaticFloorPoint(
            bot, Position(shelter->GetPositionX() - dx, shelter->GetPositionY() - dy, shelter->GetPositionZ()));

        out = bot->GetExactDist2d(&legA) > bot->GetExactDist2d(&legB) ? legA : legB;
        return true;
    }

    Position zone;
    if (GetHodirStarlightZoneAt(botAI, bot, zone))
    {
        float const bearing = std::atan2(bot->GetPositionY() - zone.GetPositionY(),
                                         bot->GetPositionX() - zone.GetPositionX());
        float const dx = std::cos(bearing) * ULDUAR_HODIR_STARLIGHT_SHED_RADIUS;
        float const dy = std::sin(bearing) * ULDUAR_HODIR_STARLIGHT_SHED_RADIUS;

        Position const legA = ValidateStaticFloorPoint(
            bot, Position(zone.GetPositionX() + dx, zone.GetPositionY() + dy, zone.GetPositionZ()));
        Position const legB = ValidateStaticFloorPoint(
            bot, Position(zone.GetPositionX() - dx, zone.GetPositionY() - dy, zone.GetPositionZ()));

        out = bot->GetExactDist2d(&legA) > bot->GetExactDist2d(&legB) ? legA : legB;
        return true;
    }

    bool crowded = false;
    auto sweepFor = [&](float declump, float smallClear, float bigClear)
    {
        std::vector<HazardCircle> hazards;

        for (ObjectGuid const& guid :
             botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest friendly players")->Get())
        {
            Unit* ally = botAI->GetUnit(guid);
            if (ally && ally->IsAlive() && ally != bot && bot->GetExactDist2d(ally) <= ULDUAR_HODIR_DODGE_LEASH)
            {
                hazards.emplace_back(ally->GetPosition(), declump);
                crowded = true;
            }
        }

        for (HazardCircle const& icicle :
             CollectHodirIcicleHazards(bot, ULDUAR_HODIR_ROOM_SEARCH_RADIUS, smallClear, bigClear))
            hazards.push_back(icicle);

        if (!PlayerbotAI::IsMelee(bot))
            if (Unit* hodir = GetHodir(botAI))
                hazards.emplace_back(hodir->GetPosition(), ULDUAR_HODIR_RANGED_MIN_BOSS_GAP);

        return hazards;
    };

    Position preference;
    Position const* preferNear = GetHodirDodgePreference(botAI, bot, preference) ? &preference : nullptr;

    auto const goesSomewhere = [bot](float x, float y)
    { return bot->GetExactDist2d(x, y) >= ULDUAR_HODIR_SHUTTLE_HALF_LEG; };

    Position leg = FindNearestPositionClearOfHazards(
        bot, sweepFor(ULDUAR_HODIR_DECLUMP_RADIUS, ULDUAR_HODIR_ICE_SHARDS_CLEAR, ULDUAR_HODIR_BIG_SHARDS_CLEAR),
        ULDUAR_HODIR_DODGE_LEASH, 2.0f * ULDUAR_HODIR_SHUTTLE_HALF_LEG, ULDUAR_HODIR_SWEEP_ANGLE_STEP, preferNear,
        goesSomewhere);

    if (!leg.GetPositionX() && !leg.GetPositionY())
        leg = FindNearestPositionClearOfHazards(
            bot,
            sweepFor(ULDUAR_HODIR_SHUTTLE_HALF_LEG, ULDUAR_HODIR_ICE_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN,
                     ULDUAR_HODIR_BIG_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN),
            2.0f * ULDUAR_HODIR_DODGE_LEASH, 2.0f * ULDUAR_HODIR_SHUTTLE_HALF_LEG, ULDUAR_HODIR_SWEEP_ANGLE_STEP,
            preferNear, goesSomewhere);

    if (!leg.GetPositionX() && !leg.GetPositionY())
        return false;

    out = leg;
    return true;
}

bool GetHodirShuttleLeg(PlayerbotAI* botAI, Player* bot, Position& out)
{
    return DeriveHodirShuttleLeg(botAI, bot, out);
}

static float HodirShedHopAxis(PlayerbotAI* botAI, Player* bot)
{
    auto const bearingFrom = [bot](Position const& from)
    {
        return std::atan2(bot->GetPositionY() - from.GetPositionY(), bot->GetPositionX() - from.GetPositionX());
    };
    float const square = static_cast<float>(M_PI) / 2.0f;

    Unit* hodir = GetHodir(botAI);
    bool const offHodir = hodir && bot->GetExactDist2d(hodir) >= ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL;
    bool const tank = PlayerbotAI::IsTank(bot);
    if (offHodir && PlayerbotAI::IsMelee(bot) && !tank)
        return bearingFrom(hodir->GetPosition());

    Position zone;
    if (!tank && GetHodirStarlightZoneAt(botAI, bot, zone) &&
        bot->GetExactDist2d(&zone) >= ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL)
        return bearingFrom(zone) + square;

    if (offHodir)
        return bearingFrom(hodir->GetPosition()) + square;

    return bot->GetOrientation() + square;
}

bool GetHodirShedHop(PlayerbotAI* botAI, Player* bot, Position& out, uint32& flightMs)
{
    Aura* cold = bot ? bot->GetAura(SPELL_BITING_COLD_PLAYER_AURA) : nullptr;
    if (!cold)
        return false;

    std::optional<HodirShedHopLatch>& latched = Mine(bot).shedHop;
    if (!latched || bot->GetExactDist2d(&latched->home) > ULDUAR_HODIR_SHED_HOP_HOME_SLIP)
    {
        Position const to = latched ? latched->to : Position();
        latched = HodirShedHopLatch{bot->GetPosition(), HodirShedHopAxis(botAI, bot), to};
    }

    Position const& home = latched->home;

    if (PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsTank(bot))
        if (Unit* victim = bot->GetVictim())
            if (victim->GetExactDist2d(&home) > bot->GetMeleeRange(victim))
                return false;

    float const dx = std::cos(latched->axis) * ULDUAR_HODIR_SHED_HOP_HALF;
    float const dy = std::sin(latched->axis) * ULDUAR_HODIR_SHED_HOP_HALF;
    std::array<Position, 2> ends = {
        ValidateStaticFloorPoint(bot,
                                 Position(home.GetPositionX() + dx, home.GetPositionY() + dy, home.GetPositionZ())),
        ValidateStaticFloorPoint(bot,
                                 Position(home.GetPositionX() - dx, home.GetPositionY() - dy, home.GetPositionZ()))};

    if (bot->GetExactDist2d(&ends[1]) > bot->GetExactDist2d(&ends[0]))
        std::swap(ends[0], ends[1]);

    bool picked = false;
    for (Position const& end : ends)
    {
        if (bot->GetExactDist2d(&end) < ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL)
            continue;

        if (!PlayerbotAI::IsTank(bot) &&
            IsHodirWalkThroughLiveIcicle(bot, end, ULDUAR_HODIR_ICE_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN,
                                         ULDUAR_HODIR_BIG_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN))
            continue;

        out = end;
        picked = true;
        break;
    }

    if (!picked)
        return false;

    AuraEffect const* tick = cold->GetEffect(EFFECT_0);
    int32 const period = tick && tick->GetAmplitude() > 0 ? tick->GetAmplitude()
                                                          : static_cast<int32>(ULDUAR_HODIR_BITING_COLD_TICK_MS);
    int32 const next = tick ? std::clamp(tick->GetPeriodicTimer(), 0, period) : period;
    flightMs = static_cast<uint32>(next + period) + ULDUAR_HODIR_SHED_HOP_TICK_MARGIN_MS;
    return true;
}

bool IsHodirShedHopInFlight(Player* bot)
{
    if (!bot || bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != EFFECT_MOTION_TYPE)
        return false;

    HodirMine const* mine = MineOf(bot);
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    return mine && mine->shedHop && bot->GetMotionMaster()->GetDestination(x, y, z) &&
           mine->shedHop->to.GetExactDist2d(x, y) < 0.1f;
}

bool IsHodirBitingColdShedArmed(PlayerbotAI* botAI, Player* bot)
{
    if (!bot)
        return false;

    if (bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA))
        return false;

    Aura* cold = bot->GetAura(SPELL_BITING_COLD_PLAYER_AURA);
    if (!cold)
        return false;

    uint32 arm = bot->HasAura(SPELL_HODIR_STARLIGHT) ? ULDUAR_HODIR_BITING_COLD_SHED_STACKS_IN_STARLIGHT
                                                     : ULDUAR_HODIR_BITING_COLD_SHED_STACKS;
    if (HodirFrozenBlowsActive(botAI, bot))
        arm -= ULDUAR_HODIR_BITING_COLD_SHED_STACKS_FROZEN_BLOWS_DROP;

    return cold->GetStackAmount() >= arm;
}

bool IsHodirBitingColdUp(PlayerbotAI* botAI, Player* bot)
{
    if (!IsHodirEngaged(botAI))
        return false;

    if (bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED))
        return false;

    if (bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA))
        return false;

    return bot->HasAura(SPELL_BITING_COLD_PLAYER_AURA);
}
}
