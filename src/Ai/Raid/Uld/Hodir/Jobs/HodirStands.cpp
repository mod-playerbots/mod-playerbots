/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirStands.h"
#include "Creature.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"
#include "HodirThreat.h"
#include "Timer.h"
#include <algorithm>

namespace UldHodir
{
namespace
{
bool StandRejected(Player* bot, Position const& stand, bool fire)
{
    Unit* hodir = ViewOf(bot).hodir;
    float const gap = stand.GetExactDist2d(hodir);
    return gap < (fire ? ULDUAR_HODIR_RANGED_MIN_BOSS_GAP : hodir->GetMeleeRange(bot)) ||
           gap > ULDUAR_HODIR_CASTER_MAX_BOSS_GAP || (!fire && ThreatKeptOut(bot, stand));
}

bool LatchBuffStand(Player* bot, std::vector<HodirBuffLatch> const& buffs, bool fire,
                    std::optional<HodirBuffLatch>& held)
{
    auto const isHeld = [&](HodirBuffLatch const& buff)
    {
        return fire ? buff.fire == held->fire
                    : buff.at.GetExactDist2d(&held->at) <= ULDUAR_HODIR_STARLIGHT_ZONE_MATCH;
    };
    if (held && std::ranges::any_of(buffs, isHeld))
    {
        bool const reject = StandRejected(bot, held->stand, fire);
        uint32 const now = getMSTime();
        if (!reject)
            held->rejectedSince = 0;
        else if (!held->rejectedSince)
            held->rejectedSince = now;

        if (!reject || getMSTimeDiff(held->rejectedSince, now) < ULDUAR_HODIR_STAND_REJECT_DROP_MS)
            return !reject;
    }

    held.reset();
    float const farthest = bot->HasAura(SPELL_HODIR_STARLIGHT) || bot->HasAura(SPELL_HODIR_TOASTY_FIRE_AURA)
                               ? ULDUAR_HODIR_BUFF_WALK
                               : ULDUAR_HODIR_BUFF_WALK_UNBUFFED;
    float const ring = fire ? ULDUAR_HODIR_FIRE_STAND_RADIUS : ULDUAR_HODIR_STARLIGHT_STAND_RADIUS;
    for (HodirBuffLatch const& buff : buffs)
    {
        float const walk = bot->GetExactDist2d(&buff.at);
        if (held && walk >= bot->GetExactDist2d(&held->at))
            continue;

        if (walk > farthest + (fire ? ring : 0.0f))
            continue;

        Position const stand = fire && walk <= ring ? bot->GetPosition()
                                                    : FloorAhead(bot, buff.at, BearingTo(buff.at, *bot), ring);
        if ((!fire || bot->GetExactDist2d(&stand) <= farthest) && !StandRejected(bot, stand, fire))
            held = HodirBuffLatch{buff.fire, buff.at, stand};
    }
    return held.has_value();
}

std::optional<HodirAnchor> StarlightStand(Player* bot)
{
    std::vector<HodirBuffLatch> zones;
    for (Position const& zone : StarlightZones(bot))
        zones.push_back({ObjectGuid::Empty, zone, {}});

    std::optional<HodirBuffLatch>& held = Mine(bot).starlight;
    return LatchBuffStand(bot, zones, false, held)
               ? std::optional(HodirAnchor{held->stand, ULDUAR_HODIR_STARLIGHT_STAND_TOLERANCE})
               : std::nullopt;
}

std::optional<HodirAnchor> FireStand(Player* bot)
{
    std::vector<HodirBuffLatch> fires;
    for (Creature* fire : CreaturesNear(bot))
        if (fire->GetEntry() == NPC_TOASTY_FIRE)
            fires.push_back({fire->GetGUID(), fire->GetPosition(), {}});

    std::optional<HodirBuffLatch>& held = Mine(bot).fireStand;
    return LatchBuffStand(bot, fires, true, held)
               ? std::optional(HodirAnchor{held->stand, ULDUAR_HODIR_FIRE_STAND_TOLERANCE})
               : std::nullopt;
}

std::optional<HodirAnchor> FindAnchor(Player* bot)
{
    if (!ViewOf(bot).hodir)
        return std::nullopt;

    if (TankSeatOf(bot) != TankSeat::None)
    {
        HodirHoldLatch const* hold = HoldOf(bot);
        return hold ? std::optional(HodirAnchor{TankSpot(bot, *hold), ULDUAR_HODIR_TANK_HOLD_TOLERANCE}) : std::nullopt;
    }

    if (!ViewOf(bot).ranged)
        return std::nullopt;

    std::optional<HodirAnchor> const anchor = StarlightStand(bot);
    return anchor ? anchor : FireStand(bot);
}

std::optional<HodirAnchor> const& AnchorOf(Player* bot)
{
    HodirView& view = ViewOf(bot);
    if (view.anchor)
        return *view.anchor;

    return view.anchor.emplace(FindAnchor(bot));
}

bool IsCaster(Player* ally) { return PlayerbotAI::IsRanged(ally) || PlayerbotAI::IsHeal(ally); }
}

std::optional<Position> DodgePreference(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.ranged)
        return view.hodir ? std::optional(view.hodir->GetPosition()) : std::nullopt;

    std::optional<HodirAnchor> const& anchor = AnchorOf(bot);
    return anchor ? std::optional(anchor->at) : std::nullopt;
}

std::vector<HazardCircle> StandHazards(Player* bot, bool casters, float declump, IcicleBerth berth)
{
    std::vector<HazardCircle> hazards = IcicleHazards(bot, berth);
    for (Player* ally : AlliesNear(bot))
        if ((!casters || IsCaster(ally)) && bot->GetExactDist2d(ally) <= ULDUAR_HODIR_DODGE_LEASH)
            hazards.emplace_back(ally->GetPosition(), declump);

    HodirView const& view = ViewOf(bot);
    if (view.hodir && (casters || view.ranged))
        hazards.emplace_back(view.hodir->GetPosition(), ULDUAR_HODIR_RANGED_MIN_BOSS_GAP);

    return hazards;
}

bool StandWalkDue(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.engaged || bot->HasAura(SPELL_HODIR_FLASH_FREEZE_TRAPPED))
        return false;

    Unit* target = view.ranged && !view.heal ? CurrentTargetOf(bot) : nullptr;
    if (IsIceBlock(target) && target->IsAlive())
        return false;

    if (ShelterWalkDue(bot) || IcicleDodgeDue(bot) || BitingColdShedArmed(bot) || StormCloudSpreadDue(bot) ||
        StormGatherOf(bot))
        return false;

    if (std::optional<HodirAnchor> const& anchor = AnchorOf(bot))
        return !WalkCrossesIcicle(bot, anchor->at, CLEAR_OF_ICICLES) &&
               bot->GetExactDist2d(&anchor->at) > anchor->tolerance;

    if (!view.ranged)
        return false;

    float const gap = bot->GetExactDist2d(view.hodir);
    return gap < ULDUAR_HODIR_RANGED_MIN_BOSS_GAP || gap > ULDUAR_HODIR_CASTER_MAX_BOSS_GAP ||
           std::ranges::any_of(AlliesNear(bot),
                               [bot](Player* ally) {
                                   return IsCaster(ally) &&
                                          bot->GetExactDist2d(ally) < ULDUAR_HODIR_DECLUMP_RADIUS;
                               });
}

bool WalkToStand(RaidWalkAction& act, Player* bot)
{
    if (std::optional<HodirAnchor> const& anchor = AnchorOf(bot))
        return bot->GetExactDist2d(&anchor->at) > anchor->tolerance && act.WalkTo(anchor->at);

    Unit* hodir = ViewOf(bot).hodir;
    Position const dest = ClearSpot(
        bot, StandHazards(bot, true, ULDUAR_HODIR_DECLUMP_RADIUS, CLEAR_OF_ICICLES), ULDUAR_HODIR_CASTER_MAX_BOSS_GAP,
        ULDUAR_HODIR_SWEEP_STEP, std::nullopt, [hodir](float x, float y)
        { return !hodir || hodir->GetExactDist2d(x, y) <= ULDUAR_HODIR_CASTER_MAX_BOSS_GAP; });
    if (IsEmptyPosition(dest))
        return false;

    act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
    return act.WalkTo(dest);
}
}
