/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirShed.h"
#include "Creature.h"
#include "HodirIcicles.h"
#include "HodirStands.h"
#include "HodirTanks.h"
#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include <algorithm>
#include <array>
#include <utility>

namespace UldHodir
{
namespace
{
constexpr float QUARTER_TURN = RAID_PI / 2.0f;

Position const* StarlightUnder(Player* bot)
{
    Position const* nearest = nullptr;
    for (Position const& zone : StarlightZones(bot))
    {
        float const dist = bot->GetExactDist2d(&zone);
        if (dist <= ULDUAR_HODIR_STARLIGHT_RADIUS && (!nearest || dist < bot->GetExactDist2d(nearest)))
            nearest = &zone;
    }
    return nearest;
}

Position FarEnd(Player* bot, Position const& centre, float bearing, float yards)
{
    Position const ahead = FloorAhead(bot, centre, bearing, yards);
    Position const back = FloorAhead(bot, centre, bearing, -yards);
    return bot->GetExactDist2d(&ahead) > bot->GetExactDist2d(&back) ? ahead : back;
}

Position OpenLeg(Player* bot)
{
    std::optional<Position> const preference = DodgePreference(bot);
    float const step = 2.0f * ULDUAR_HODIR_SHUTTLE_HALF_LEG;
    auto const goesSomewhere = [bot](float x, float y)
    { return bot->GetExactDist2d(x, y) >= ULDUAR_HODIR_SHUTTLE_HALF_LEG; };

    Position const leg = ClearSpot(bot, StandHazards(bot, false, ULDUAR_HODIR_DECLUMP_RADIUS, CLEAR_OF_ICICLES),
                                   ULDUAR_HODIR_DODGE_LEASH, step, preference, goesSomewhere);
    return !IsEmptyPosition(leg)
               ? leg
               : ClearSpot(bot, StandHazards(bot, false, ULDUAR_HODIR_SHUTTLE_HALF_LEG, OUT_OF_ICICLES),
                           2.0f * ULDUAR_HODIR_DODGE_LEASH, step, preference, goesSomewhere);
}

Position ShuttleLeg(Player* bot)
{
    if (TankSeat const seat = TankSeatOf(bot); seat != TankSeat::None)
    {
        HodirHoldLatch const* hold = HoldOf(bot);
        return hold ? FarEnd(bot, TankSpot(bot, *hold),
                             hold->bearing + (seat == TankSeat::Main ? QUARTER_TURN : 0.0f),
                             ULDUAR_HODIR_SHUTTLE_HALF_LEG)
                    : Position();
    }

    if (ViewOf(bot).freezing && InLandedShelter(bot))
    {
        Creature* shelter = ShelterOf(bot);
        return FarEnd(bot, *shelter, BearingTo(*shelter, *bot), ULDUAR_HODIR_SHELTER_SHED_RADIUS);
    }

    if (Position const* zone = StarlightUnder(bot))
        return FarEnd(bot, *zone, BearingTo(*zone, *bot), ULDUAR_HODIR_STARLIGHT_SHED_RADIUS);

    return OpenLeg(bot);
}

float HopAxis(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    bool const offHodir = view.hodir && bot->GetExactDist2d(view.hodir) >= ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL;
    if (offHodir && !view.ranged && !view.tank)
        return BearingTo(*view.hodir, *bot);

    Position const* zone = view.tank ? nullptr : StarlightUnder(bot);
    if (zone && bot->GetExactDist2d(zone) >= ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL)
        return BearingTo(*zone, *bot) + QUARTER_TURN;

    return (offHodir ? BearingTo(*view.hodir, *bot) : bot->GetOrientation()) + QUARTER_TURN;
}

Position NextHop(Player* bot)
{
    std::optional<HodirShedHopLatch>& latch = Mine(bot).shedHop;
    if (!latch || bot->GetExactDist2d(&latch->home) > ULDUAR_HODIR_SHED_HOP_HOME_SLIP)
        latch = HodirShedHopLatch{bot->GetPosition(), HopAxis(bot), latch ? latch->to : Position()};

    HodirView const& view = ViewOf(bot);
    Unit* victim = view.ranged || view.tank ? nullptr : bot->GetVictim();
    if (victim && victim->GetExactDist2d(&latch->home) > bot->GetMeleeRange(victim))
        return Position();

    std::array<Position, 2> ends = {FloorAhead(bot, latch->home, latch->axis, ULDUAR_HODIR_SHED_HOP_HALF),
                                    FloorAhead(bot, latch->home, latch->axis, -ULDUAR_HODIR_SHED_HOP_HALF)};
    if (bot->GetExactDist2d(&ends[1]) > bot->GetExactDist2d(&ends[0]))
        std::swap(ends[0], ends[1]);

    for (Position const& end : ends)
        if (bot->GetExactDist2d(&end) >= ULDUAR_HODIR_SHED_HOP_MIN_TRAVEL &&
            (view.tank || !WalkCrossesIcicle(bot, end, OUT_OF_ICICLES)))
            return end;

    return Position();
}

uint32 HopFlightMs(Aura const* cold)
{
    AuraEffect const* tick = cold->GetEffect(EFFECT_0);
    int32 const period = tick && tick->GetAmplitude() > 0 ? tick->GetAmplitude()
                                                          : static_cast<int32>(ULDUAR_HODIR_BITING_COLD_TICK_MS);
    int32 const next = tick ? std::clamp(tick->GetPeriodicTimer(), 0, period) : period;
    return static_cast<uint32>(next + period) + ULDUAR_HODIR_SHED_HOP_TICK_MARGIN_MS;
}

bool HopInFlight(Player* bot)
{
    std::optional<HodirShedHopLatch> const& latch = Mine(bot).shedHop;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    return latch && bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == EFFECT_MOTION_TYPE &&
           bot->GetMotionMaster()->GetDestination(x, y, z) && latch->to.GetExactDist2d(x, y) < 0.1f;
}
}

bool BitingColdUp(Player* bot)
{
    return ViewOf(bot).engaged && !bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED) &&
           !bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA) && bot->HasAura(SPELL_BITING_COLD_PLAYER_AURA);
}

bool BitingColdShedArmed(Player* bot)
{
    Aura* cold = bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA) ? nullptr : bot->GetAura(SPELL_BITING_COLD_PLAYER_AURA);
    if (!cold)
        return false;

    uint32 arm = bot->HasAura(SPELL_HODIR_STARLIGHT) ? ULDUAR_HODIR_BITING_COLD_SHED_STACKS_IN_STARLIGHT
                                                     : ULDUAR_HODIR_BITING_COLD_SHED_STACKS;
    if (ViewOf(bot).frozenBlows)
        arm -= ULDUAR_HODIR_BITING_COLD_SHED_STACKS_FROZEN_BLOWS_DROP;

    return cold->GetStackAmount() >= arm;
}

void CutShedHop(Player* bot)
{
    if (!HopInFlight(bot))
        return;

    // Clear(false) on purpose, a reset stops the bot mid-air if nothing moves it next.
    bot->GetMotionMaster()->Clear(false);
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    AI_VALUE(LastMovement&, "last movement").clear();
}

bool ShedBitingCold(RaidWalkAction& act, Player* bot)
{
    HodirMine& mine = Mine(bot);
    Aura* cold = bot->GetAura(SPELL_BITING_COLD_PLAYER_AURA);
    if (!cold || (mine.shedding && cold->GetStackAmount() <= ULDUAR_HODIR_BITING_COLD_SHED_FLOOR))
    {
        mine.shedding = false;
        mine.shedLeg = {};
        if (mine.shedHop)
            mine.shedHop->home = Position();

        return act.LetGo();
    }

    mine.shedding = mine.shedding || BitingColdShedArmed(bot);
    if (!mine.shedding || HopInFlight(bot))
        return false;

    if (bot->IsMovementPreventedByCasting())
    {
        if (!bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            return false;

        act.BreakPinningCast();
    }

    Position const hop = NextHop(bot);
    if (!IsEmptyPosition(hop))
    {
        mine.shedLeg = {};
        act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
        float const speed = bot->GetExactDist(&hop) * IN_MILLISECONDS / HopFlightMs(cold);
        if (!act.JumpTo(bot->GetMapId(), hop.GetPositionX(), hop.GetPositionY(), hop.GetPositionZ(),
                        MovementPriority::MOVEMENT_COMBAT, speed, ULDUAR_HODIR_SHED_HOP_SPEED_Z))
            return false;

        mine.shedHop->to = hop;
        return true;
    }

    if (bot->GetExactDist2d(&mine.shedLeg.dest) > ULDUAR_HODIR_DODGE_ARRIVE && KeepsLeg(bot, mine.shedLeg) &&
        ClearOf(mine.shedLeg.dest, IcicleHazards(bot, CLEAR_OF_ICICLES)))
    {
        act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
        return act.WalkTo(mine.shedLeg.dest);
    }

    mine.shedLeg = LegTo(bot, ShuttleLeg(bot));
    return !IsEmptyPosition(mine.shedLeg.dest) && act.WalkTo(mine.shedLeg.dest);
}
}
