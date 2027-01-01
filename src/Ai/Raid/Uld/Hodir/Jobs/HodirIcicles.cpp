/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirIcicles.h"
#include "Creature.h"
#include "HodirShed.h"
#include "HodirStands.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>

namespace UldHodir
{
namespace
{
bool IsLethal(Creature* icicle)
{
    TempSummon* summon = icicle->ToTempSummon();
    uint32 const remaining = summon ? summon->GetTimer() : 0;
    return !remaining || remaining > ULDUAR_HODIR_ICICLE_SPENT_MS;
}

float ShelterPark(Creature* shelter)
{
    return shelter->GetEntry() == NPC_HODIR_ICICLE_DRIFT ? ULDUAR_HODIR_BIG_SHARDS_CLEAR
                                                         : ULDUAR_HODIR_SAFE_AREA_TOLERANCE;
}

bool WayCrosses(Player* bot, Position const& dest, std::vector<HazardCircle> const& hazards)
{
    return std::ranges::any_of(hazards, [&](HazardCircle const& hazard)
                               { return EncounterHelpers::SegmentCrossesCircle(bot->GetPosition(), dest, hazard); });
}

Creature* FindShelter(Player* bot)
{
    bool const freezing = ViewOf(bot).freezing;
    auto const shelters = [freezing](Creature* icicle)
    {
        return icicle->GetEntry() == NPC_SNOWPACKED_ICICLE ||
               (freezing && icicle->GetEntry() == NPC_HODIR_ICICLE_DRIFT && IsLethal(icicle));
    };

    ObjectGuid& latched = Mine(bot).shelter;
    std::vector<Creature*> const& creatures = CreaturesNear(bot);
    Creature* shelter = NearestTo(
        bot, creatures, [&](Creature* icicle) { return icicle->GetGUID() == latched && shelters(icicle); });
    if (!shelter)
        shelter = NearestTo(bot, creatures, shelters);

    ObjectGuid const picked = shelter ? shelter->GetGUID() : ObjectGuid::Empty;
    if (picked != latched)
        Mine(bot).stage.reset();

    latched = picked;
    return shelter;
}

std::optional<Position> const& StageBy(Player* bot, Creature* drift)
{
    std::optional<Position>& stage = Mine(bot).stage;
    std::vector<HazardCircle> const hazards =
        ViewOf(bot).tank ? std::vector<HazardCircle>() : IcicleHazards(bot, OUT_OF_ICICLES);
    if (stage && !WayCrosses(bot, *stage, hazards))
        return stage;

    stage.reset();
    float const bearing = BearingTo(*drift, *bot);
    for (float turn = 0.0f; turn < RAID_PI; turn += ULDUAR_HODIR_SWEEP_ANGLE_STEP)
        for (float const side : {turn, -turn})
        {
            Position const spot = FloorAhead(bot, drift->GetPosition(), bearing + side, ShelterPark(drift));
            if (!WayCrosses(bot, spot, hazards))
                return stage = spot;
        }
    return stage;
}
}

std::vector<HazardCircle> IcicleHazards(Player* bot, IcicleBerth berth)
{
    std::vector<HazardCircle> hazards;
    for (Creature* icicle : CreaturesNear(bot))
    {
        bool const big = icicle->GetEntry() == NPC_HODIR_ICICLE_DRIFT;
        if ((big || icicle->GetEntry() == NPC_HODIR_ICICLE_SMALL) && IsLethal(icicle))
            hazards.emplace_back(icicle->GetPosition(), big ? berth.big : berth.small);
    }
    return hazards;
}

bool ClearOf(Position const& spot, std::vector<HazardCircle> const& hazards)
{
    return std::ranges::none_of(hazards, [&spot](HazardCircle const& hazard)
                                { return hazard.first.GetExactDist2d(&spot) < hazard.second; });
}

bool WalkCrossesIcicle(Player* bot, Position const& dest, IcicleBerth berth)
{
    return WayCrosses(bot, dest, IcicleHazards(bot, berth));
}

bool TargetBehindIcicle(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    Unit* target = view.engaged && !view.tank && !view.heal ? CurrentTargetOf(bot) : nullptr;
    return target && WalkCrossesIcicle(bot, target->GetPosition(), OUT_OF_ICICLES);
}

bool BehindIsInIcicle(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    Unit* target = view.engaged && !view.tank ? CurrentTargetOf(bot) : nullptr;
    if (!target)
        return false;

    float const facing = target->GetOrientation();
    float const side = std::remainder(BearingTo(*target, *bot) - facing, 2.0f * RAID_PI) < 0.0f ? -1.0f : 1.0f;
    return WalkCrossesIcicle(bot,
                             FloorAhead(bot, *target, facing + side * ULDUAR_HODIR_SET_BEHIND_ANGLE,
                                        EncounterHelpers::GetSetBehindRadius(bot, target)),
                             OUT_OF_ICICLES);
}

Creature* ShelterOf(Player* bot)
{
    HodirView& view = ViewOf(bot);
    return view.hodir ? Once(view.shelter, [bot] { return FindShelter(bot); }) : nullptr;
}

bool InLandedShelter(Player* bot)
{
    Creature* shelter = ShelterOf(bot);
    return shelter && shelter->GetEntry() == NPC_SNOWPACKED_ICICLE &&
           bot->GetExactDist2d(shelter) <= ShelterPark(shelter);
}

bool ShelterWalkDue(Player* bot)
{
    Creature* shelter = ViewOf(bot).freezing ? ShelterOf(bot) : nullptr;
    return shelter &&
           bot->GetExactDist2d(shelter) >
               ShelterPark(shelter) + (ULDUAR_HODIR_SAFE_AREA_RELEASE - ULDUAR_HODIR_SAFE_AREA_TOLERANCE) &&
           (shelter->GetEntry() == NPC_SNOWPACKED_ICICLE || StageBy(bot, shelter));
}

bool RunToShelter(RaidWalkAction& act, Player* bot)
{
    act.BreakPinningCast();
    CutShedHop(bot);

    Creature* shelter = ShelterOf(bot);
    if (!shelter)
        return false;

    act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
    if (shelter->GetEntry() == NPC_HODIR_ICICLE_DRIFT)
    {
        std::optional<Position> const& stage = StageBy(bot, shelter);
        return stage && act.WalkTo(*stage);
    }

    return act.MoveInside(bot->GetMapId(), shelter->GetPositionX(), shelter->GetPositionY(), shelter->GetPositionZ(),
                          ShelterPark(shelter), MovementPriority::MOVEMENT_COMBAT);
}

bool IcicleDodgeDue(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.hodir || view.tank)
        return false;

    auto const strikes = [bot](Creature* icicle)
    {
        float const away = bot->GetExactDist2d(icicle);
        if (icicle->GetEntry() == NPC_HODIR_ICICLE_SMALL)
            return away <= OUT_OF_ICICLES.small && IsLethal(icicle);

        return icicle->GetEntry() == NPC_HODIR_ICICLE_DRIFT && away <= OUT_OF_ICICLES.big && IsLethal(icicle) &&
               !NearestCreature(bot, icicle, NPC_SNOWPACKED_ICICLE, ULDUAR_HODIR_SAFE_AREA_RADIUS);
    };
    return std::ranges::any_of(CreaturesNear(bot), strikes);
}

bool DodgeIcicle(RaidWalkAction& act, Player* bot)
{
    act.BreakPinningCast();
    CutShedHop(bot);

    HodirLeg& leg = Mine(bot).dodge;
    std::vector<HazardCircle> const hazards = IcicleHazards(bot, CLEAR_OF_ICICLES);
    if (hazards.empty())
    {
        leg = {};
        return false;
    }

    if (ClearOf(leg.dest, hazards))
    {
        if (bot->GetExactDist2d(&leg.dest) <= ULDUAR_HODIR_DODGE_ARRIVE)
            return false;

        if (KeepsLeg(bot, leg))
        {
            act.ReleaseStalledWalk(ULDUAR_HODIR_STALL_MS);
            return act.WalkTo(leg.dest, MovementPriority::MOVEMENT_FORCED);
        }
    }

    std::optional<Position> const preference = DodgePreference(bot);
    Position dest = ClearSpot(bot, hazards, ULDUAR_HODIR_DODGE_LEASH, ULDUAR_HODIR_SWEEP_STEP, preference);
    if (IsEmptyPosition(dest))
        dest = ClearSpot(bot, IcicleHazards(bot, OUT_OF_ICICLES), ULDUAR_HODIR_DODGE_LEASH * 2.0f,
                         ULDUAR_HODIR_SWEEP_STEP, preference);

    leg = LegTo(bot, dest);
    return !IsEmptyPosition(dest) && act.WalkTo(dest, MovementPriority::MOVEMENT_FORCED);
}
}
