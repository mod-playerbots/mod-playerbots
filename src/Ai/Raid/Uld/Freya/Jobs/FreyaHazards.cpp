/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaHazards.h"
#include "GameObject.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>

namespace UldFreya
{
namespace
{
constexpr uint32 WALK_RETRY_MS = 1000;
constexpr float SWEEP_STEP = 2.0f;
constexpr float SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;
}

Hazards Join(Hazards hazards, Hazards const& more)
{
    hazards.insert(hazards.end(), more.begin(), more.end());
    return hazards;
}

Hazards Bombs(Player* bot, float range, float keep, WorldObject const* from)
{
    Hazards bombs;
    for (GameObject* bomb : NatureBombs(bot))
        if ((from ? from : bot)->IsWithinDist(bomb, range, false))
            bombs.emplace_back(bomb->GetPosition(), keep);

    return bombs;
}

Hazards Beams(Player* bot, float range, float keep)
{
    Hazards beams;
    for (Creature* beam : SunBeams(bot))
        if (bot->GetExactDist2d(beam) < range)
            beams.emplace_back(beam->GetPosition(), keep);

    return beams;
}

Hazards Pools(Player* bot, float range) { return Join(Bombs(bot, range), Beams(bot, range)); }

Hazards LowLashers(Player* bot, float range, float keep, bool spareChaser)
{
    Hazards low;
    for (Unit* lasher : Lashers(bot))
        if (lasher->GetHealthPct() < ULDUAR_FREYA_LASHER_BAIL_PCT && bot->GetExactDist2d(lasher) <= range &&
            !(spareChaser && ChasedByLow(bot, lasher)))
            low.emplace_back(lasher->GetPosition(), keep);

    return low;
}

Hazards EscapeLashers(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    return view.tank ? Hazards()
                     : LowLashers(bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS, ULDUAR_FREYA_DETONATE_RADIUS, view.melee);
}

Hazards EscapeHazards(Player* bot)
{
    return Join(Pools(bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS), EscapeLashers(bot));
}

bool BombWithin(Player* bot, WorldObject const* from, float range)
{
    return std::ranges::any_of(NatureBombs(bot),
                               [&](GameObject* bomb) { return from->IsWithinDistInMap(bomb, range); });
}

bool ChasedByLow(Player* bot, Unit* lasher)
{
    return lasher->GetHealthPct() < ULDUAR_FREYA_LASHER_BAIL_PCT && lasher->GetVictim() == bot &&
           !lasher->HasUnitState(UNIT_STATE_NOT_MOVE);
}

bool Clear(Position const& spot, Hazards const& hazards)
{
    return std::ranges::none_of(hazards, [&](HazardCircle const& hazard)
                                { return hazard.first.GetExactDist2d(spot) < hazard.second; });
}

bool WalkCrosses(Position const& from, Position const& to, Hazards const& hazards)
{
    return std::ranges::any_of(hazards,
                               [&](HazardCircle const& hazard)
                               {
                                   return hazard.first.GetExactDist2d(from) >= hazard.second &&
                                          EncounterHelpers::SegmentCrossesCircle(from, to, hazard);
                               });
}

bool WalkKeepsOff(Position const& from, Position const& to, Hazards const& hazards)
{
    return std::ranges::none_of(hazards,
                                [&](HazardCircle const& hazard)
                                {
                                    float const start = hazard.first.GetExactDist2d(from);
                                    float const keep = start < hazard.second
                                                           ? std::max(0.0f, start - CONTACT_DISTANCE)
                                                           : hazard.second;
                                    return EncounterHelpers::SegmentCrossesCircle(from, to, {hazard.first, keep});
                                });
}

bool WalkBombed(Player* bot, Position const& to, Hazards const& bombs)
{
    return !Clear(to, bombs) || WalkCrosses(*bot, to, bombs);
}

bool WalkBombed(Player* bot, Position const& to)
{
    return WalkBombed(bot, to,
                      Bombs(bot, bot->GetExactDist2d(to) + ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS,
                            ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS));
}

void FreyaSweep::Or(Hazards const& hazards, Position const* toward, Accept const& accept)
{
    if (spot == Position())
        spot = EncounterHelpers::FindNearestPositionClearOfHazards(_bot, hazards, _reach, SWEEP_STEP, SWEEP_ANGLE_STEP,
                                                                   toward, accept, &_cache);
}

void FreyaSweep::OrStaticFloor(Hazards const& hazards, Position const* toward, Accept const& accept)
{
    for (float distance = SWEEP_STEP; spot == Position() && distance <= _reach; distance += SWEEP_STEP)
    {
        for (float angle = 0.0f; angle < 2.0f * static_cast<float>(M_PI); angle += SWEEP_ANGLE_STEP)
        {
            Position const raw(_bot->GetPositionX() + distance * std::cos(angle),
                               _bot->GetPositionY() + distance * std::sin(angle), _bot->GetPositionZ());
            if (!Clear(raw, hazards))
                continue;

            Position const floor = EncounterHelpers::ValidateStaticFloorPoint(_bot, raw);
            if (!Clear(floor, hazards) || (accept && !accept(floor.GetPositionX(), floor.GetPositionY())))
                continue;

            if (spot == Position() || toward->GetExactDist2d(floor) < toward->GetExactDist2d(spot))
                spot = floor;

            if (!toward)
                return;
        }
    }
}

bool Drop(FreyaHop& hop)
{
    hop.sinceMs = 0;
    return false;
}

bool Latched(FreyaHop const& hop, uint32 latchMs)
{
    return hop.sinceMs && GetMSTimeDiffToNow(hop.sinceMs) < latchMs;
}

bool Hopping(Player* bot, FreyaHop const& hop, uint32 latchMs)
{
    return Latched(hop, latchMs) && !bot->IsMovementPreventedByCasting() &&
           bot->GetExactDist2d(hop.spot) > CONTACT_DISTANCE;
}

bool Booked(RaidWalkAction& walk, FreyaHop const& hop)
{
    return hop.spot.GetExactDist2d(walk.Booked().lastMoveShort) <= CONTACT_DISTANCE;
}

bool FinishHop(RaidWalkAction& walk, Player* bot, FreyaHop const& hop)
{
    return bot->isMoving() && Booked(walk, hop) && !Clear(hop.spot, EscapeHazards(bot)) && walk.LetGo();
}

bool StepTo(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Position const& spot, MovementPriority priority)
{
    if (!walk.MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                     false, true, priority, priority == MovementPriority::MOVEMENT_FORCED))
        return false;

    hop.spot = spot;
    hop.sinceMs = getMSTime();
    return true;
}

bool HopTo(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Position const& spot, MovementPriority priority)
{
    Drop(hop);
    if (spot == Position())
        return false;

    if (priority == MovementPriority::MOVEMENT_FORCED && bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    hop.origin = bot->GetPosition();
    return StepTo(walk, bot, hop, spot, priority);
}

bool WalkOn(RaidWalkAction& walk, Player* bot, FreyaHop& hop, bool usable, std::function<Position()> const& find)
{
    if (usable && Hopping(bot, hop))
        return true;

    Drop(hop);
    if (hop.retryMs && GetMSTimeDiffToNow(hop.retryMs) < WALK_RETRY_MS)
        return walk.LetGo();

    Position const spot = find();
    if (spot != Position())
        return HopTo(walk, bot, hop, spot, MovementPriority::MOVEMENT_COMBAT);

    hop.retryMs = getMSTime();
    return walk.LetGo();
}
}
