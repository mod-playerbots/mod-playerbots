/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironDodges.h"
#include "Creature.h"
#include "LastMovementValue.h"
#include "MimironCore.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironState.h"
#include "MimironWedge.h"
#include "MotionMaster.h"
#include "Playerbots.h"
#include "Spell.h"
#include <algorithm>
#include <cmath>

namespace UldMimiron
{
namespace
{
bool FleeOrBurn(MimironMover& mover, Player* bot, Point from, float escape)
{
    float const gap = escape - Distance(from, At(bot));
    return mover.Flee({.from = from,
                       .distance = gap,
                       .clearRadius = escape,
                       .interrupt = true,
                       .keepsLeg = true}) ||
           mover.Flee({.from = from,
                       .distance = gap,
                       .clearRadius = escape,
                       .interrupt = true,
                       .fallback = MimironFallback::OnFloor,
                       .allowFire = true,
                       .keepsLeg = true});
}

bool EscapeSpray(MimironMover& mover, Player* bot, Stance const& lane)
{
    float const ahead = std::cos(lane.facing);
    float const across = std::sin(lane.facing);
    float const side = (bot->GetPositionY() - lane.at.y) * ahead - (bot->GetPositionX() - lane.at.x) * across;
    float const out = side >= 0.0f ? 1.0f : -1.0f;
    float const last = std::ranges::max(ULDUAR_MIMIRON_FIREBOT_SPRAY_ESCAPE_LADDER);
    for (float const rung : ULDUAR_MIMIRON_FIREBOT_SPRAY_ESCAPE_LADDER)
    {
        for (float const way : {1.0f, -1.0f})
        {
            float const step = rung > 0.0f ? rung
                                           : ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH +
                                                 ULDUAR_MIMIRON_FIREBOT_SPRAY_SIDESTEP - way * std::fabs(side);
            Point const to{bot->GetPositionX() - way * out * step * across,
                           bot->GetPositionY() + way * out * step * ahead};
            if (!mover.Toward(to, {.interrupt = true,
                                   .fallback = rung == last && way < 0.0f ? MimironFallback::Straight
                                                                          : MimironFallback::None,
                                   .allowFire = true,
                                   .sirenScreen = false}))
                continue;

            NoteMimironFireDodge(bot);
            return true;
        }
    }

    return false;
}

bool FireHeld(Player* bot)
{
    MimironMine const* mine = MineOf(bot);
    return mine && GetMSTimeDiffToNow(mine->fireDodgeMs) < ULDUAR_MIMIRON_FLAMES_HOLD_MS;
}

bool ShockUp(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.mkII && view.mkII->HasUnitState(UNIT_STATE_CASTING) &&
           view.mkII->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST) &&
           (!view.ranged || Within(At(view.mkII), At(bot), ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST));
}

std::optional<float> BombLean(Player* bot, Point frostBomb)
{
    Unit* const mkII = Phase4MkII(bot);
    Unit* const lead = mkII && !mkII->HasUnitState(UNIT_STATE_ROOT) ? mkII->GetVictim() : nullptr;
    return lead && lead != bot ? Bearing(frostBomb, At(lead)) : Phase2BombLean(bot, frostBomb);
}
}

bool ShockWaits(Player* bot)
{
    if (!ShockMelee(bot) || !ShockUp(bot))
        return false;

    MimironView const& view = ViewOf(bot);
    MimironFloor const& floor = FloorOf(bot);
    Point const mkII = At(view.mkII);
    Point const from = At(bot);
    if (ShockSafe(floor, from))
        return false;

    Point const out = Ahead(mkII, Bearing(mkII, from),
                            ULDUAR_MIMIRON_SHOCK_MELEE_SAFE_DIST + ULDUAR_MIMIRON_SHOCK_MELEE_FLEE_MARGIN);
    float const travel = TravelSeconds(bot, out);
    int32 const left = view.mkII->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST)->GetCastTimeRemaining();
    if (left <= (travel + ULDUAR_MIMIRON_SHOCK_MELEE_SPARE_SECONDS) * IN_MILLISECONDS)
        return false;

    return !BurningAt(floor, from) && !AnyNear(floor.mines, from, ULDUAR_MIMIRON_MINE_LEG_CLEARANCE) &&
           !RocketDue(bot) && !InBarrage(bot) && !InSpray(floor, from, ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH) &&
           LegFireSafe(from, floor, out) && LegMineSafe(from, floor, out) && LegRocketSafe(from, floor, out) &&
           Standable(bot, floor, out) && BarrageSafe(view.vx001, BarrageOf(bot), out, travel);
}

bool ShockDue(Player* bot) { return ShockUp(bot) && !ShockWaits(bot); }

bool DodgeShock(MimironMover& mover, Player* bot)
{
    if (!ShockDue(bot))
        return false;

    bool const melee = !ViewOf(bot).ranged;
    Point const mkII = At(ViewOf(bot).mkII);
    if (ShockSafe(FloorOf(bot), At(bot)))
        return melee && !RocketDue(bot);

    float const margin =
        ShockMelee(bot) ? ULDUAR_MIMIRON_SHOCK_MELEE_FLEE_MARGIN : ULDUAR_MIMIRON_SHOCK_FLEE_MARGIN;
    if (!FleeOrBurn(mover, bot, mkII, FloorOf(bot).shockReach + margin))
    {
        std::optional<MimironSlot> const& slot = SlotOf(bot);
        bool const anchored = slot && ShockSafe(FloorOf(bot), PointOf(slot->at));
        mover.Toward(PointOf(anchored ? slot->at : ULDUAR_MIMIRON_ROOM_CENTER), {.interrupt = true});
    }

    if (melee)
        AiOf(bot)->SetNextCheckDelay(100);

    return true;
}

bool RocketDue(Player* bot)
{
    return ViewOf(bot).nearRoom && AnyNear(FloorOf(bot).rockets, At(bot), ULDUAR_MIMIRON_ROCKET_RUN_RADIUS);
}

bool DodgeRocket(MimironMover& mover, Player* bot)
{
    return RocketDue(bot) &&
           FleeOrBurn(mover, bot, *ClosestTo(FloorOf(bot).rockets, At(bot), ULDUAR_MIMIRON_ROCKET_RUN_RADIUS),
                      ULDUAR_MIMIRON_ROCKET_CLEARANCE + ULDUAR_MIMIRON_ROCKET_FLEE_MARGIN);
}

bool MineDue(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    std::optional<Point> const mine =
        ClosestTo(FloorOf(bot).mines, At(bot), ULDUAR_MIMIRON_MINE_TRIGGER_RADIUS);
    return mine &&
           (view.ranged || !view.Focus() || Within(At(bot), *mine, ULDUAR_MIMIRON_MINE_UNDERFOOT_RADIUS)) &&
           !InBarrage(bot);
}

bool StepOffMine(MimironMover& mover, Player* bot)
{
    if (!MineDue(bot))
        return false;

    Point const mine = *ClosestTo(FloorOf(bot).mines, At(bot), ULDUAR_MIMIRON_MINE_TRIGGER_RADIUS);
    return mover.Flee({.from = mine,
                       .distance = std::clamp(ULDUAR_MIMIRON_MINE_CLEARANCE + 1.0f - Distance(At(bot), mine),
                                              ULDUAR_MIMIRON_MINE_MIN_STEP, ULDUAR_MIMIRON_MINE_MAX_STEP),
                       .priority = MovementPriority::MOVEMENT_COMBAT});
}

bool FlamesDodgeDue(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.firefighter)
        return false;

    uint32 const nodes = CountNear(FloorOf(bot).flames, At(bot), ULDUAR_MIMIRON_FLAMES_BURN_RADIUS);
    if (!nodes || ShockUp(bot) || RocketDue(bot) || FrostBombDue(bot) || InBarrage(bot) ||
        InSpray(FloorOf(bot), At(bot), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return false;

    bool const lowHealth = bot->GetHealthPct() < ULDUAR_MIMIRON_FLAMES_DODGE_HEALTH_PCT;
    if (lowHealth || CoreFetchDue(bot))
        return lowHealth;

    return nodes >= ULDUAR_MIMIRON_FLAMES_DODGE_NODE_OVERRIDE ||
           (!bot->isMoving() &&
            (bot->GetHealthPct() < ULDUAR_MIMIRON_FLAMES_PARKED_DODGE_HEALTH_PCT || !view.Focus()));
}

bool DodgeFlames(MimironMover& mover, Player* bot)
{
    if (!FlamesDodgeDue(bot))
        return false;

    std::vector<Point> cluster = FloorOf(bot).flames;
    std::erase_if(cluster, [bot](Point flame) { return !Within(At(bot), flame, ULDUAR_MIMIRON_FLAMES_BURN_RADIUS); });
    Point centre;
    for (Point const flame : cluster)
    {
        centre.x += flame.x;
        centre.y += flame.y;
    }
    centre = {centre.x / cluster.size(), centre.y / cluster.size()};

    float spread = 0.0f;
    for (Point const flame : cluster)
        spread = std::max(spread, Distance(centre, flame));

    uint32 const before = LastMoveMs(bot);
    std::optional<float> toward;
    std::optional<MimironSlot> const& slot = SlotOf(bot);
    if (slot && bot->GetExactDist2d(slot->at) > slot->tolerance)
        toward = Bearing(At(bot), PointOf(slot->at));
    else if (Unit* target = CurrentTargetOf(bot))
        toward = Bearing(At(bot), At(target));

    float const last = std::ranges::max(ULDUAR_MIMIRON_FLAMES_STEP_LADDER);
    for (float const step : ULDUAR_MIMIRON_FLAMES_STEP_LADDER)
    {
        if (!mover.Flee({.from = centre,
                         .distance = std::min(ULDUAR_MIMIRON_FLAMES_RADIUS + spread + step,
                                              ULDUAR_MIMIRON_FLAMES_MAX_HOP),
                         .interrupt = true,
                         .fallback = step == last ? MimironFallback::LeastBurn : MimironFallback::None,
                         .sectorScreen = true,
                         .toward = toward,
                         .keepsLeg = true}))
            continue;

        NoteMimironFireDodge(bot);
        if (uint32 const booked = LastMoveMs(bot); booked != before)
            NoteMimironFlamesBooking(bot, booked);

        return true;
    }

    return false;
}

bool FireBotDue(Player* bot)
{
    MimironFloor const& floor = FloorOf(bot);
    if (!ViewOf(bot).firefighter ||
        FireBotSafe(bot, floor, At(bot), ULDUAR_MIMIRON_FIREBOT_SIREN_CLEARANCE,
                    ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return false;

    if (InSpray(floor, At(bot), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return true;

    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    return !bot->isMoving() || !bot->GetMotionMaster()->GetDestination(x, y, z) ||
           !FireBotSafe(bot, floor, {x, y}, ULDUAR_MIMIRON_FIREBOT_SIREN_STAND,
                        ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH);
}

bool DodgeFireBot(MimironMover& mover, Player* bot)
{
    if (!FireBotDue(bot))
        return false;

    MimironFloor const& floor = FloorOf(bot);
    auto const lane = std::ranges::find_if(
        floor.sprayLanes,
        [&](Stance const& spray) { return SprayedBy(spray, At(bot), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH); });
    if (lane != floor.sprayLanes.end())
    {
        AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
        LastMovement& booking = AI_VALUE(LastMovement&, "last movement");
        MimironMine const* mine = MineOf(bot);
        if (mine && mine->flamesBookingMs && booking.msTime == mine->flamesBookingMs &&
            booking.priority == MovementPriority::MOVEMENT_FORCED)
            booking.priority = MovementPriority::MOVEMENT_COMBAT;

        return EscapeSpray(mover, bot, *lane);
    }

    Point const siren = *ClosestTo(floor.fireBots, At(bot), ULDUAR_MIMIRON_FIREBOT_SIREN_CLEARANCE);
    return mover.Flee({.from = siren,
                       .distance = ULDUAR_MIMIRON_FIREBOT_SIREN_FLEE - Distance(At(bot), siren),
                       .clearRadius = ULDUAR_MIMIRON_FIREBOT_SIREN_FLEE,
                       .fallback = MimironFallback::Straight});
}

bool FrostBombDue(Player* bot) { return !BombSafe(FloorOf(bot), At(bot)); }

bool DodgeFrostBomb(MimironMover& mover, Player* bot)
{
    if (!FrostBombDue(bot))
        return false;

    Point const bomb = *ClosestTo(FloorOf(bot).bombs, At(bot), ULDUAR_MIMIRON_FROST_BOMB_STAND_RADIUS);
    std::optional<float> const lean = BombLean(bot, bomb);
    return mover.Flee({.from = bomb,
                       .distance = ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE - Distance(At(bot), bomb),
                       .clearRadius = ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE,
                       .interrupt = true,
                       .fallback = MimironFallback::OnFloor,
                       .sectorScreen = true,
                       .frostBomb = true,
                       .toward = lean,
                       .keepsLeg = true});
}

bool BombBotDue(Player* bot) { return BlastNear(bot, ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE).has_value(); }

bool DodgeBombBot(MimironMover& mover, Player* bot)
{
    std::optional<MimironBlast> const blast = BlastNear(bot, ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE);
    if (!blast)
        return false;

    if (blast->chased)
        return mover.Flee({.from = blast->from,
                           .distance = ULDUAR_MIMIRON_BOMB_BOT_KITE_DISTANCE,
                           .priority = MovementPriority::MOVEMENT_COMBAT});

    float const escape = ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE + ULDUAR_MIMIRON_BOMB_BOT_STEP_MARGIN;
    return mover.Flee({.from = blast->from,
                       .distance = escape,
                       .clearRadius = escape,
                       .priority = MovementPriority::MOVEMENT_COMBAT,
                       .fallback = MimironFallback::Straight});
}

bool UnreachableDue(Player* bot)
{
    Creature* const chaser = ViewOf(bot).mkII ? ViewOf(bot).mkII->ToCreature() : nullptr;
    return chaser && chaser->GetCannotReachTarget() == bot->GetGUID();
}

bool StepToUnreachable(MimironMover& mover, Player* bot)
{
    if (!UnreachableDue(bot))
        return false;

    Unit* const mech = ViewOf(bot).mkII;
    Point const from = At(mech);
    Point const centre = PointOf(ULDUAR_MIMIRON_ROOM_CENTER);
    float const reach = mech->GetCombatReach() + bot->GetCombatReach() + ULDUAR_MIMIRON_UNREACH_STEP_MARGIN;
    Point const to = Ahead(from, Bearing(from, Distance(from, centre) > reach ? centre : At(bot)), reach);
    return Distance(At(bot), to) > ULDUAR_MIMIRON_UNREACH_ARRIVED &&
           (mover.Toward(to, {}) || mover.Toward(to, {.allowFire = true}));
}

Unit* Phase4MkII(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.phase4 && view.mkII && !view.mkII->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ? view.mkII : nullptr;
}

bool LethalWindow(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.Focus() && (ShockUp(bot) || BarrageUp(view.vx001) || RocketDue(bot) || FlamesDodgeDue(bot) ||
                            FrostBombDue(bot));
}

bool NearFire(Player* bot)
{
    return AnyNear(FloorOf(bot).flames, At(bot), ULDUAR_MIMIRON_DRINK_FIRE_CLEARANCE);
}

bool NearFrostBomb(Player* bot)
{
    return ViewOf(bot).nearRoom &&
           AnyNear(FloorOf(bot).bombs, At(bot),
                   ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE + ULDUAR_MIMIRON_FROST_BOMB_HOLD_MARGIN);
}

bool ChargesIntoFrostBomb(Player* bot)
{
    Unit* const target = ViewOf(bot).nearRoom ? CurrentTargetOf(bot) : nullptr;
    return target && !LegBombSafe(At(bot), FloorOf(bot), At(target));
}

bool NearRocket(Player* bot)
{
    return ViewOf(bot).nearRoom && AnyNear(FloorOf(bot).rockets, At(bot),
                                           ULDUAR_MIMIRON_ROCKET_CLEARANCE + ULDUAR_MIMIRON_ROCKET_HOLD_MARGIN);
}

bool NearBombBotBlast(Player* bot)
{
    std::optional<MimironBlast> const blast =
        BlastNear(bot, ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE + ULDUAR_MIMIRON_BOMB_BOT_HOLD_MARGIN);
    return blast && !blast->chased;
}

bool HeldByFire(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.firefighter && view.nearRoom &&
           (FireHeld(bot) || InSpray(FloorOf(bot), At(bot), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH));
}
}
