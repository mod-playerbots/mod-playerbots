/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironActions.h"
#include "UldSharedActions.h"

#include <CombatStrategy.h>
#include <FollowMasterStrategy.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "AiObjectContext.h"
#include "DBCEnums.h"
#include "GameObject.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "Position.h"
#include "UldData.h"
#include "MimironApproach.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironState.h"
#include "MimironTanks.h"
#include "MimironTargets.h"
#include "MimironWedge.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "EncounterHelpers.h"
#include "RtiValue.h"
#include "ScriptedCreature.h"
#include "ServerFacade.h"
#include "Unit.h"
#include "Vehicle.h"
#include <RtiTargetValue.h>
#include <TankAssistStrategy.h>

using namespace EncounterHelpers;
using namespace UldMimiron;

bool MimironFleeAction::MoveAwayClearOfMines(Unit* from, float distance, MovementPriority priority,
                                             bool fallbackUnfiltered, bool interrupt, float clearRadius,
                                             bool sectorScreen, bool allowFire, std::optional<float> toward)
{
    if (!from)
        return false;

    return FleeFan(from->GetPosition(), from, distance, priority, fallbackUnfiltered, interrupt,
                   clearRadius, allowFire, sectorScreen, toward);
}

bool MimironFleeAction::MoveAwayClearOfMines(Position const& from, float distance,
                                             MovementPriority priority, bool fallbackUnfiltered,
                                             bool interrupt, float clearRadius,
                                             std::optional<float> toward, bool sectorScreen)
{
    return FleeFan(from, nullptr, distance, priority, fallbackUnfiltered, interrupt,
                   clearRadius, false, sectorScreen, toward);
}

bool MimironFleeAction::MoveTowardClearOfMines(Position const& dest, MovementPriority priority,
                                               bool fallbackUnfiltered, bool interrupt,
                                               bool allowFire, bool sirenScreen)
{
    float const distance = bot->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY());
    if (distance <= 0.0f)
        return false;

    Position const mirror(2.0f * bot->GetPositionX() - dest.GetPositionX(),
                          2.0f * bot->GetPositionY() - dest.GetPositionY(), bot->GetPositionZ());

    return FleeFan(mirror, nullptr, distance, priority, fallbackUnfiltered, interrupt, 0.0f,
                   allowFire, false, std::nullopt, sirenScreen);
}

bool MimironFleeAction::FleeFan(Position const& from, Unit* fallbackFrom, float distance,
                                MovementPriority priority, bool fallbackUnfiltered, bool interrupt,
                                float clearRadius, bool allowFire, bool sectorScreen,
                                std::optional<float> toward, bool sirenScreen, bool clumpScreen, bool relaxed,
                                std::optional<float> farFrom)
{
    if (distance <= 0.0f)
        return false;

    if (interrupt)
        bot->CastStop();

    UpdateMovementState();
    if (!IsMovingAllowed() || IsWaitingForLastMove(priority))
        return false;

    float const holderRadius = GetMimironHolderRadius(botAI, bot);

    float const speed = bot->GetSpeed(MOVE_RUN);
    float const away = from.GetAngle(bot->GetPositionX(), bot->GetPositionY());
    float const started = bot->GetExactDist2d(from.GetPositionX(), from.GetPositionY());

    Unit* const vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    MimironBarrageWindow const barrage =
        vx001 ? GetMimironBarrageWindow(bot, vx001) : MimironBarrageWindow();
    MimironRapidBurstWindow const burst =
        vx001 ? GetMimironRapidBurstWindow(botAI, bot, vx001) : MimironRapidBurstWindow();
    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    bool const bombFlee = fallbackFrom && fallbackFrom->GetEntry() == NPC_FROST_BOMB;
    Unit* const shockChassis = bombFlee ? GetMimironPhase4MkII(botAI, bot) : nullptr;
    MimironBurstSector const sector =
        sectorScreen && vx001 ? GetMimironOtherGroupSector(botAI, bot, vx001) : MimironBurstSector();
    MimironBurstSector const clump = !sectorScreen || !clumpScreen || !vx001 ? MimironBurstSector()
                                     : bombFlee ? GetMimironClumpBandSector(botAI, bot, vx001)
                                                : GetMimironOtherClumpSector(botAI, bot, vx001);

    float centre = 0.0f;
    if (toward)
    {
        float const pi = static_cast<float>(M_PI);
        float off = Position::NormalizeOrientation(*toward - away);
        if (off > pi)
            off -= 2.0f * pi;
        centre = std::clamp(off, -ULDUAR_MIMIRON_FLEE_FAN_MAX, ULDUAR_MIMIRON_FLEE_FAN_MAX);
    }
    float const sweep = toward ? 2.0f * ULDUAR_MIMIRON_FLEE_FAN_MAX : ULDUAR_MIMIRON_FLEE_FAN_MAX;

    struct FarSpot
    {
        Position dest;
        bool exact;
        float gap;
    };
    std::vector<FarSpot> farSpots;

    std::vector<Position> const mines = GetMimironMines(botAI);
    std::vector<Position> const rockets = GetMimironMarkers(botAI).rockets;
    std::vector<MimironBombBotBlast> const bombBotBlasts = GetMimironBombBotBlasts(botAI, bot);
    for (bool const mineClearWalk : {true, false})
    {
        if (mineClearWalk && mines.empty())
            continue;

        for (float delta = 0.0f; delta <= sweep + 0.001f; delta += ULDUAR_MIMIRON_FLEE_FAN_STEP)
        {
            for (float sign : {1.0f, -1.0f})
            {
                if (delta == 0.0f && sign < 0.0f)
                    continue;

                float const offAway = centre + sign * delta;
                if (std::fabs(offAway) > ULDUAR_MIMIRON_FLEE_FAN_MAX + 0.001f)
                    continue;

                if (bombFlee && std::fabs(offAway) > ULDUAR_MIMIRON_FROST_BOMB_FAN_MAX + 0.001f)
                    continue;

                float const angle = away + offAway;

                float hop = distance;
                if (clearRadius > 0.0f)
                {
                    float const leg = started * sin(offAway);
                    float const disc = clearRadius * clearRadius - leg * leg;
                    hop = disc > 0.0f ? sqrt(disc) - started * cos(offAway) : 0.0f;
                    if (hop <= 0.0f)
                        continue;
                }

                float dx = bot->GetPositionX() + cos(angle) * hop;
                float dy = bot->GetPositionY() + sin(angle) * hop;
                float dz = bot->GetPositionZ();
                bool exact = true;
                if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(),
                                                                   bot->GetPositionY(),
                                                                   bot->GetPositionZ(), dx, dy, dz))
                {
                    dx = bot->GetPositionX() + cos(angle) * hop;
                    dy = bot->GetPositionY() + sin(angle) * hop;
                    dz = bot->GetPositionZ();
                    exact = false;
                }

                Position const dest(dx, dy, dz);
                float const travel = speed > 0.0f ? hop / speed : 0.0f;

                if ((exact && !IsMimironSpotOnFloor(dest)) ||
                    dest.GetExactDist2d(bot->GetPositionX(), bot->GetPositionY()) <
                        hop * ULDUAR_MIMIRON_FLEE_MIN_PROGRESS_PCT)
                {
                    continue;
                }

                if (dest.GetExactDist2d(from.GetPositionX(), from.GetPositionY()) <= started)
                    continue;

                if (!IsMimironSpotMineSafe(bot, dest) ||
                    (mineClearWalk && !IsMimironLegMineSafe(bot->GetPosition(), mines, dest)))
                {
                    continue;
                }

                if (!IsMimironSpotBarrageSafe(vx001, barrage, dest, travel))
                    continue;

                if (!allowFire &&
                    (relaxed ? IsMimironSpotBurning(hazards, dest) : !IsMimironSpotFireSafe(hazards, dest)))
                {
                    continue;
                }

                if (!IsMimironSpotBombSafe(hazards, dest))
                    continue;

                if (!IsMimironSpotBombBotSafe(bombBotBlasts, dest))
                    continue;

                if (!IsMimironSpotRocketSafe(botAI, dest) ||
                    !IsMimironLegRocketSafe(bot->GetPosition(), rockets, dest))
                {
                    continue;
                }

                if ((!relaxed || travel < ULDUAR_MIMIRON_RAPID_BURST_SECONDS) &&
                    !IsMimironSpotRapidBurstSafe(vx001, burst, dest))
                {
                    continue;
                }

                if (IsMimironSpotInSector(vx001, sector, dest) || IsMimironSpotInSector(vx001, clump, dest))
                    continue;

                if (!IsMimironSpotShockSafe(botAI, dest) ||
                    !IsMimironLegShockSafe(bot->GetPosition(), shockChassis, dest))
                {
                    continue;
                }

                if (!IsMimironSpotHolderSafe(holderRadius, dest))
                    continue;

                if (!IsMimironSpotFireBotSafe(bot, hazards, dest,
                                              sirenScreen ? ULDUAR_MIMIRON_FIREBOT_SIREN_STAND : 0.0f,
                                              ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH))
                {
                    continue;
                }

                if (mineClearWalk && !IsMimironPathMineSafe(bot, mines, dest))
                    continue;

                if (farFrom && vx001)
                {
                    float const pi = static_cast<float>(M_PI);
                    float gap = Position::NormalizeOrientation(vx001->GetAngle(dx, dy) - *farFrom);
                    if (gap > pi)
                        gap = 2.0f * pi - gap;
                    farSpots.push_back({dest, exact, gap});
                    continue;
                }

                if (TryMoveTo(bot->GetMapId(), dx, dy, dz, false, false, true, exact, priority) ==
                    MoveOutcome::Issued)
                {
                    return true;
                }
            }
        }

        std::stable_sort(farSpots.begin(), farSpots.end(),
                         [](FarSpot const& a, FarSpot const& b) { return a.gap > b.gap; });
        for (FarSpot const& spot : farSpots)
        {
            if (TryMoveTo(bot->GetMapId(), spot.dest.GetPositionX(), spot.dest.GetPositionY(),
                          spot.dest.GetPositionZ(), false, false, true, spot.exact, priority) == MoveOutcome::Issued)
            {
                return true;
            }
        }
        farSpots.clear();
    }

    if (relaxed || farFrom)
        return false;

    if (bombFlee && (clump.valid || sector.valid) &&
        FleeFan(from, fallbackFrom, distance, priority, false, interrupt, clearRadius, allowFire,
                sectorScreen, toward, sirenScreen, clumpScreen, true))
        return true;

    if (bombFlee && clump.valid)
    {
        float const otherClump = GetMimironOtherClumpSector(botAI, bot, vx001).centre;
        for (bool const fire : {false, true})
            if (FleeFan(from, fallbackFrom, distance, priority, false, interrupt, clearRadius, allowFire,
                        true, toward, sirenScreen, false, fire, otherClump))
                return true;
    }
    else if (clump.valid)
        return FleeFan(from, fallbackFrom, distance, priority, fallbackUnfiltered, interrupt,
                       clearRadius, allowFire, true, toward, sirenScreen, false);

    if (sector.valid)
    {
        std::optional<float> const ownSide =
            bombFlee ? std::optional<float>(Position::NormalizeOrientation(sector.centre + static_cast<float>(M_PI)))
                     : toward;
        return FleeFan(from, fallbackFrom, distance, priority, fallbackUnfiltered, interrupt, clearRadius,
                       allowFire, false, ownSide, sirenScreen);
    }

    if (!fallbackUnfiltered)
        return false;

    float const fallbackTravel = speed > 0.0f ? distance / speed : 0.0f;
    auto const fallbackSafe = [&](Position const& spot)
    {
        return IsMimironSpotShockSafe(botAI, spot) && IsMimironSpotBombSafe(hazards, spot) &&
               IsMimironSpotRocketSafe(botAI, spot) &&
               IsMimironSpotBarrageSafe(vx001, barrage, spot, fallbackTravel) &&
               !IsMimironSpotInFireBotSpray(hazards, spot, ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH) &&
               IsMimironSpotHolderSafe(holderRadius, spot);
    };

    if (allowFire || fallbackFrom || clearRadius > 0.0f)
    {
        Position const straightAway(bot->GetPositionX() + cos(away) * distance,
                                    bot->GetPositionY() + sin(away) * distance, bot->GetPositionZ());
        if (!fallbackSafe(straightAway))
            return false;

        if (fallbackFrom)
            return MoveAwayOnFloor(fallbackFrom, distance);

        return MoveTo(bot->GetMapId(), straightAway.GetPositionX(), straightAway.GetPositionY(),
                      straightAway.GetPositionZ(), false, false, true, false, priority);
    }

    struct FallbackSpot
    {
        Position dest;
        bool exact = true;
        float offAway = 0.0f;
        bool lethal = false;
        uint32 burning = 0;
        bool mined = false;
        float clearance = 0.0f;
    };

    std::vector<FallbackSpot> spots;
    for (float delta = 0.0f; delta <= ULDUAR_MIMIRON_FLEE_FAN_MAX + 0.001f; delta += ULDUAR_MIMIRON_FLEE_FAN_STEP)
    {
        for (float sign : {1.0f, -1.0f})
        {
            if (delta == 0.0f && sign < 0.0f)
                continue;

            FallbackSpot spot;
            spot.offAway = sign * delta;
            float const angle = away + spot.offAway;
            float dx = bot->GetPositionX() + cos(angle) * distance;
            float dy = bot->GetPositionY() + sin(angle) * distance;
            float dz = bot->GetPositionZ();
            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                               bot->GetPositionZ(), dx, dy, dz))
            {
                dx = bot->GetPositionX() + cos(angle) * distance;
                dy = bot->GetPositionY() + sin(angle) * distance;
                dz = bot->GetPositionZ();
                spot.exact = false;
            }

            spot.dest = Position(dx, dy, dz);
            if ((spot.exact && !IsMimironSpotOnFloor(spot.dest)) ||
                spot.dest.GetExactDist2d(bot->GetPositionX(), bot->GetPositionY()) <
                    distance * ULDUAR_MIMIRON_FLEE_MIN_PROGRESS_PCT ||
                spot.dest.GetExactDist2d(from.GetPositionX(), from.GetPositionY()) <= started ||
                !fallbackSafe(spot.dest))
                continue;

            spot.lethal = !IsMimironSpotBombBotSafe(bombBotBlasts, spot.dest) ||
                          !IsMimironSpotRapidBurstSafe(vx001, burst, spot.dest);
            spot.clearance = ULDUAR_MIMIRON_FLAMES_RADIUS;
            for (Position const& node : hazards.flames)
            {
                float const gap = spot.dest.GetExactDist2d(node.GetPositionX(), node.GetPositionY());
                spot.burning += gap < ULDUAR_MIMIRON_FLAMES_BURN_RADIUS ? 1 : 0;
                spot.clearance = std::min(spot.clearance, gap);
            }

            for (Position const& mine : mines)
                spot.mined = spot.mined || spot.dest.GetExactDist2d(mine.GetPositionX(), mine.GetPositionY()) <
                                               ULDUAR_MIMIRON_MINE_CLEARANCE;

            spots.push_back(spot);
        }
    }

    if (spots.empty())
        return false;

    std::stable_sort(spots.begin(), spots.end(),
                     [](FallbackSpot const& a, FallbackSpot const& b)
                     {
                         if (a.lethal != b.lethal)
                             return !a.lethal;
                         if (a.burning != b.burning)
                             return a.burning < b.burning;
                         if (a.mined != b.mined)
                             return !a.mined;
                         return a.clearance > b.clearance;
                     });

    for (FallbackSpot const& spot : spots)
    {
        if (TryMoveTo(bot->GetMapId(), spot.dest.GetPositionX(), spot.dest.GetPositionY(), spot.dest.GetPositionZ(),
                      false, false, true, spot.exact, priority) != MoveOutcome::Issued)
            continue;

        return true;
    }

    return false;
}

bool MimironFleeAction::MoveAwayOnFloor(Unit* from, float distance)
{
    float const away = from->GetAngle(bot);
    float const step = static_cast<float>(M_PI) / 8.0f;
    for (float delta = 0.0f; delta <= static_cast<float>(M_PI) / 2.0f + 0.001f; delta += step)
    {
        for (float sign : {1.0f, -1.0f})
        {
            if (delta == 0.0f && sign < 0.0f)
                continue;

            float const angle = away + sign * delta;
            float dx = bot->GetPositionX() + cos(angle) * distance;
            float dy = bot->GetPositionY() + sin(angle) * distance;
            float dz = bot->GetPositionZ();
            bool exact = true;
            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                               bot->GetPositionZ(), dx, dy, dz))
            {
                dx = bot->GetPositionX() + cos(angle) * distance;
                dy = bot->GetPositionY() + sin(angle) * distance;
                dz = bot->GetPositionZ();
                exact = false;
            }
            else if (!IsMimironSpotOnFloor(Position(dx, dy, dz)))
                continue;

            if (MoveTo(from->GetMapId(), dx, dy, dz, false, false, true, exact, MovementPriority::MOVEMENT_COMBAT))
                return true;
        }
    }

    return false;
}

bool MimironShockBlastAction::FleeShockToAnchor()
{
    Position anchor;
    if (!GetMimironSpreadSlot(botAI, bot, anchor) || !IsMimironSpotShockSafe(botAI, anchor))
        anchor = ULDUAR_MIMIRON_ROOM_CENTER;

    return MoveTowardClearOfMines(anchor, MovementPriority::MOVEMENT_FORCED, false, true);
}

bool MimironShockBlastAction::Execute(Event /*event*/)
{
    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    if (!leviathanMkII)
        return false;

    float const dist = bot->GetExactDist2d(leviathanMkII);
    if (dist < ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST)
    {
        float const escape = ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST + ULDUAR_MIMIRON_SHOCK_FLEE_MARGIN;
        float const gap = escape - dist;
        if (!MoveAwayClearOfMines(leviathanMkII, gap, MovementPriority::MOVEMENT_FORCED, false, true, escape) &&
            !MoveAwayClearOfMines(leviathanMkII, gap, MovementPriority::MOVEMENT_FORCED, true, true, escape, false,
                                  true))
            FleeShockToAnchor();

        if (PlayerbotAI::IsMelee(bot))
            botAI->SetNextCheckDelay(100);

        return true;
    }

    return PlayerbotAI::IsMelee(bot) && !IsMimironRocketDodgeDue(botAI, bot);
}

bool MimironShockBlastAction::isUseful()
{
    MimironShockBlastTrigger mimironShockBlastTrigger(botAI);
    return mimironShockBlastTrigger.IsActive();
}

bool MimironUnreachableStepAction::Execute(Event /*event*/)
{
    Unit* mech = GetMimironUnreachableMech(botAI, bot);
    if (!mech)
        return false;

    float const centreX = ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX();
    float const centreY = ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY();
    float const reach = mech->GetCombatReach() + bot->GetCombatReach() + ULDUAR_MIMIRON_UNREACH_STEP_MARGIN;
    float const bearing =
        mech->GetExactDist2d(centreX, centreY) > reach ? mech->GetAngle(centreX, centreY) : mech->GetAngle(bot);

    Position const dest(mech->GetPositionX() + reach * std::cos(bearing),
                        mech->GetPositionY() + reach * std::sin(bearing), bot->GetPositionZ());
    if (bot->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY()) <= ULDUAR_MIMIRON_UNREACH_ARRIVED)
        return false;

    return MoveTowardClearOfMines(dest, MovementPriority::MOVEMENT_FORCED, false, false) ||
           MoveTowardClearOfMines(dest, MovementPriority::MOVEMENT_FORCED, false, false, true);
}

bool MimironUnreachableStepAction::isUseful()
{
    MimironUnreachableTrigger mimironUnreachableTrigger(botAI);
    return mimironUnreachableTrigger.IsActive();
}

bool MimironResetEncounterStateAction::Execute(Event /*event*/)
{
    RESET_AI_VALUE(float, "disperse distance");

    return false;
}

bool MimironPhase1PositioningAction::Execute(Event /*event*/)
{
    SET_AI_VALUE(float, "disperse distance", GetMimironPhase1DisperseDistance(botAI));

    return false;
}

bool MimironPhase1PositioningAction::isUseful()
{
    MimironPhase1PositioningTrigger mimironPhase1PositioningTrigger(botAI);
    return mimironPhase1PositioningTrigger.IsActive();
}

bool MimironP3Wx2LaserBarrageAction::isUseful()
{
    MimironP3Wx2LaserBarrageTrigger mimironP3Wx2LaserBarrageTrigger(botAI);
    return mimironP3Wx2LaserBarrageTrigger.IsActive();
}

bool MimironP3Wx2LaserBarrageAction::Execute(Event /*event*/)
{
    Unit* boss = GetUldUnitByEntry(botAI, NPC_VX001);
    if (!boss || !boss->IsAlive())
        return false;

    MimironBarrageWindow const window = GetMimironBarrageWindow(bot, boss);
    if (!window.valid)
        return false;

    float const clearance = ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE + ULDUAR_MIMIRON_BARRAGE_MARGIN;
    float const twoPi = 2.0f * static_cast<float>(M_PI);

    float const cw = Position::NormalizeOrientation(window.lead - boss->GetAngle(bot));

    bool const melee = PlayerbotAI::IsMelee(bot);
    float const minRing =
        boss->GetCombatReach() +
        (melee ? ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MARGIN : ULDUAR_MIMIRON_BARRAGE_RING_MARGIN);
    float const radius =
        melee ? minRing
              : std::clamp(bot->GetExactDist2d(boss), minRing, ULDUAR_MIMIRON_SPREAD_RADIUS_MAX);

    float const shiftMin = melee ? ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MIN : minRing;
    float const shiftMax = melee ? radius : ULDUAR_MIMIRON_SPREAD_RADIUS_MAX;

    float const sectorWidth = std::max(twoPi - 2.0f * clearance - window.sweep, 0.0f);

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    auto const onOrbit = [&](float heading, float r)
    {
        return Position(boss->GetPositionX() + r * cos(heading), boss->GetPositionY() + r * sin(heading),
                        boss->GetPositionZ());
    };

    auto const isClean = [&](Position const& spot)
    {
        return IsMimironSpotFireSafe(hazards, spot) && IsMimironSpotBombSafe(hazards, spot) &&
               IsMimironSpotRocketSafe(botAI, spot) &&
               !IsMimironSpotInFireBotSpray(hazards, spot, ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH);
    };

    auto const cleanOffset = [&](float bearing, float direction, float span)
    {
        for (float offset = 0.0f; offset <= span; offset += ULDUAR_MIMIRON_BARRAGE_REFUGE_PROBE)
        {
            for (float shift : ULDUAR_MIMIRON_BARRAGE_RADIUS_SHIFTS)
            {
                float const candidate = radius + shift;
                if (candidate < shiftMin || candidate > shiftMax)
                    continue;

                if (isClean(onOrbit(bearing + direction * offset, candidate)))
                    return offset;
            }
        }

        return -1.0f;
    };

    struct RingStep
    {
        float heading = 0.0f;
        float radius = 0.0f;
        int score = -1;
    };

    auto const stepRing = [&](float remaining)
    {
        float const bearing = boss->GetAngle(bot);
        float const fullArc = std::min(std::fabs(remaining), ULDUAR_MIMIRON_BARRAGE_STEP);

        std::vector<Position> const mines = GetMimironMines(botAI);
        int const bestScore = 3;
        int const mineClearScore = 2;

        UpdateMovementState();
        bool const canIssue = !IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED);
        auto const pickOnArc = [&](float arc, float maxShift)
        {
            RingStep pick;
            pick.heading = Position::NormalizeOrientation(bearing + std::copysign(arc, remaining));
            pick.radius = radius;
            for (float shift : ULDUAR_MIMIRON_BARRAGE_RADIUS_SHIFTS)
            {
                float const candidate = radius + shift;
                if (candidate < shiftMin || candidate > shiftMax || std::fabs(shift) > maxShift)
                    continue;

                Position const spot = onOrbit(pick.heading, candidate);
                if (!isClean(spot))
                    continue;

                int score = IsMimironWalkFireSafe(bot, hazards, spot) ? 1 : 0;
                if (IsMimironWalkMineSafe(bot, mines, spot))
                    score += 2;

                if (score >= 2 && score > pick.score && canIssue && !IsMimironPathMineSafe(bot, mines, spot))
                    score -= 2;

                if (score > pick.score)
                {
                    pick.radius = candidate;
                    pick.score = score;
                }

                if (score == bestScore)
                    break;
            }

            return pick;
        };

        RingStep step = pickOnArc(fullArc, std::numeric_limits<float>::max());
        if (canIssue && step.score < mineClearScore && !mines.empty())
        {
            for (float arc : ULDUAR_MIMIRON_BARRAGE_SHORT_STEPS)
            {
                if (arc >= fullArc)
                    continue;

                RingStep const shorter = pickOnArc(arc, 2.0f * radius * std::sin(0.5f * arc));
                if (shorter.score >= mineClearScore)
                {
                    step = shorter;
                    break;
                }
            }
        }

        bot->CastStop();

        Position const stepSpot = onOrbit(step.heading, step.radius);
        MoveTo(boss->GetMapId(), stepSpot.GetPositionX(), stepSpot.GetPositionY(), stepSpot.GetPositionZ(),
               false, false, false, true, MovementPriority::MOVEMENT_FORCED, true);

        botAI->SetNextCheckDelay(100);

        return true;
    };

    if (cw > window.sweep + clearance && cw < twoPi - clearance)
    {
        if (bot->GetExactDist2d(boss) < ULDUAR_MIMIRON_BARRAGE_BOUNDARY)
        {
            float const bearing = boss->GetAngle(bot);
            bot->CastStop();
            MoveTo(boss->GetMapId(), boss->GetPositionX() + radius * cos(bearing),
                   boss->GetPositionY() + radius * sin(bearing), boss->GetPositionZ(), false, false, false,
                   true, MovementPriority::MOVEMENT_FORCED, true);
            return true;
        }

        if (IsMimironSpotBurning(hazards, bot->GetPosition()))
        {
            float const bearing = boss->GetAngle(bot);
            float const cwOffset = cleanOffset(bearing, -1.0f, twoPi - clearance - cw);
            float const ccwOffset = cleanOffset(bearing, 1.0f, cw - window.sweep - clearance);
            if (cwOffset >= 0.0f && (ccwOffset < 0.0f || cwOffset <= ccwOffset))
                return stepRing(-cwOffset);

            if (ccwOffset >= 0.0f)
                return stepRing(ccwOffset);
        }

        if (melee && bot->GetExactDist2d(boss) > radius + 1.0f)
        {
            float const bearing = boss->GetAngle(bot);
            Position const inward(boss->GetPositionX() + radius * cos(bearing),
                                  boss->GetPositionY() + radius * sin(bearing),
                                  boss->GetPositionZ());

            if (IsMimironSpotMineSafe(bot, inward) && isClean(inward))
            {
                bot->CastStop();
                MoveTo(boss->GetMapId(), inward.GetPositionX(), inward.GetPositionY(),
                       inward.GetPositionZ(), false, false, false, true,
                       MovementPriority::MOVEMENT_FORCED, true);
                return true;
            }
        }

        return false;
    }

    float const turnRate = radius > 0.0f ? bot->GetSpeed(MOVE_RUN) / radius : 0.0f;
    float const half = ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE;

    float const sweepRate = window.untilLive > 0.0f ? 0.0f : window.rate;

    bool goClockwise = false;
    if (cw <= window.sweep + clearance)
    {
        if (cw > half)
            goClockwise = true;
        else if (!(window.untilLive > 0.0f && turnRate > 0.0f &&
                   (cw + clearance) / turnRate <= window.untilLive - ULDUAR_MIMIRON_BARRAGE_IGNITION_BUFFER))
        {
            float const outCcw = (cw + half) / (turnRate + sweepRate);
            float const outCw = turnRate > sweepRate
                                    ? (half - cw) / (turnRate - sweepRate)
                                    : std::numeric_limits<float>::max();
            goClockwise = outCw < outCcw;
        }
    }

    float const ccwTravel = Position::NormalizeOrientation(cw + clearance);
    float const cwTravel = Position::NormalizeOrientation(window.sweep + clearance - cw);
    float remaining = goClockwise ? -cwTravel : ccwTravel;

    if (!hazards.flames.empty() || !hazards.sprayLanes.empty())
    {
        float const direction = goClockwise ? -1.0f : 1.0f;
        float const beyond = cleanOffset(boss->GetAngle(bot) + remaining, direction, sectorWidth);
        if (beyond > 0.0f)
            remaining += direction * beyond;
    }

    if (std::fabs(remaining) * radius < 1.0f)
        return false;

    return stepRing(remaining);
}

bool MimironArcSpreadAction::isUseful()
{
    MimironArcSpreadTrigger mimironArcSpreadTrigger(botAI);
    return mimironArcSpreadTrigger.IsActive();
}

bool MimironArcSpreadAction::Execute(Event /*event*/)
{
    Position slot;
    if (!GetMimironSpreadSlot(botAI, bot, slot))
        return false;

    if (IsMimironTankAnchorSlot(botAI, bot))
        return MoveTo(bot->GetMapId(), slot.GetPositionX(), slot.GetPositionY(), slot.GetPositionZ(),
                      false, false, false, true, MovementPriority::MOVEMENT_COMBAT, true);

    std::vector<Position> const mines = GetMimironMines(botAI);
    UpdateMovementState();
    bool const canIssue = !IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT);
    for (MimironApproach const& approach :
         GetMimironSlotApproaches(botAI, bot, slot, GetMimironFirefighterHazards(botAI)))
    {
        if (!approach.overMines && canIssue &&
            !IsDuplicateMove(approach.dest.GetPositionX(), approach.dest.GetPositionY(),
                             approach.dest.GetPositionZ()) &&
            !IsMimironPathMineSafe(bot, mines, approach.dest))
            continue;

        MoveOutcome const outcome =
            TryMoveTo(bot->GetMapId(), approach.dest.GetPositionX(), approach.dest.GetPositionY(),
                      approach.dest.GetPositionZ(), false, false, false, true,
                      MovementPriority::MOVEMENT_COMBAT, true);
        if (outcome == MoveOutcome::NoPath)
            continue;

        return outcome == MoveOutcome::Issued;
    }

    return false;
}

bool MimironOpeningPocketAction::isUseful() { return IsMimironOpeningPocketDue(botAI, bot); }

bool MimironOpeningPocketAction::Execute(Event /*event*/)
{
    Position slot;
    if (!GetMimironOpeningPocketSlot(botAI, bot, slot))
        return false;

    return MoveTo(bot->GetMapId(), slot.GetPositionX(), slot.GetPositionY(), slot.GetPositionZ(), false, false,
                  false, true, MovementPriority::MOVEMENT_NORMAL);
}

bool MimironAerialCommandUnitAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
    {
        Unit* assaultBot = GetUldUnitByEntry(botAI, NPC_ASSAULT_BOT);
        Unit* boss = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);

        Unit* focus = assaultBot ? assaultBot : boss;
        if (focus && IsMechanicTrackerBot(bot, ULDUAR_MAP_ID))
            MarkTargetWithSkull(bot, focus);
    }

    return false;
}

bool MimironRocketStrikeAction::isUseful()
{
    MimironRocketStrikeTrigger mimironRocketStrikeTrigger(botAI);
    return mimironRocketStrikeTrigger.IsActive();
}

bool MimironRocketStrikeAction::Execute(Event /*event*/)
{
    Creature* rocketStrikeN = bot->FindNearestCreature(NPC_ROCKET_STRIKE_N, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);
    if (!rocketStrikeN)
        return false;

    float const escape = ULDUAR_MIMIRON_ROCKET_CLEARANCE + ULDUAR_MIMIRON_ROCKET_FLEE_MARGIN;
    float const gap = escape - bot->GetExactDist2d(rocketStrikeN);
    return MoveAwayClearOfMines(rocketStrikeN, gap, MovementPriority::MOVEMENT_FORCED, false, true,
                                escape) ||
           MoveAwayClearOfMines(rocketStrikeN, gap, MovementPriority::MOVEMENT_FORCED, true, true, escape, false, true);
}

bool MimironPhase4FocusAction::Execute(Event /*event*/)
{
    if (!IsMimironPhase4(bot))
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        Unit* const focus = GetMimironPhase4TankFocus(botAI, bot);
        if (focus && AI_VALUE(Unit*, "current target") != focus)
            return Attack(focus);

        return false;
    }

    if (AI_VALUE(float, "disperse distance") != ULDUAR_MIMIRON_PHASE4_DISPERSE_DISTANCE)
        SET_AI_VALUE(float, "disperse distance", ULDUAR_MIMIRON_PHASE4_DISPERSE_DISTANCE);

    Unit* const acuFocus = GetMimironPhase4AcuTankFocus(botAI, bot);
    if (acuFocus && AI_VALUE(Unit*, "current target") != acuFocus)
        return Attack(acuFocus);

    return false;
}

bool MimironProximityMineAction::isUseful()
{
    MimironProximityMineTrigger mimironProximityMineTrigger(botAI);
    return mimironProximityMineTrigger.IsActive();
}

bool MimironProximityMineAction::Execute(Event /*event*/)
{
    Position nearest;
    if (!GetMimironCloseMine(botAI, bot, nearest))
        return false;

    float const nearestDist = bot->GetExactDist2d(nearest.GetPositionX(), nearest.GetPositionY());

    float const step = std::min(ULDUAR_MIMIRON_MINE_CLEARANCE + 1.0f - nearestDist,
                                ULDUAR_MIMIRON_MINE_MAX_STEP);
    return MoveAwayClearOfMines(nearest, std::max(step, ULDUAR_MIMIRON_MINE_MIN_STEP),
                                MovementPriority::MOVEMENT_COMBAT, false, false);
}

bool MimironBombBotAction::isUseful()
{
    MimironBombBotTrigger mimironBombBotTrigger(botAI);
    return mimironBombBotTrigger.IsActive();
}

bool MimironBombBotAction::Execute(Event /*event*/)
{
    MimironBombBotBlast const blast =
        GetMimironBombBotBlast(botAI, bot, ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE);
    if (!blast.valid)
        return false;

    if (blast.chased)
        return MoveAwayClearOfMines(blast.bomb, ULDUAR_MIMIRON_BOMB_BOT_KITE_DISTANCE,
                                    MovementPriority::MOVEMENT_COMBAT, false, false);

    float const escape = ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE + ULDUAR_MIMIRON_BOMB_BOT_STEP_MARGIN;
    return MoveAwayClearOfMines(GetMimironBombBotBlastNearest(blast, bot->GetPosition()), escape,
                                MovementPriority::MOVEMENT_COMBAT, true, false, escape);
}

bool MimironBombBotTauntAction::Execute(Event /*event*/)
{
    Unit* bombBot = GetMimironBombBotToTaunt(botAI, bot);
    if (!bombBot || !CastClassTaunt(botAI, bombBot))
        return false;

    AttackDirect(bombBot);
    return true;
}

bool MimironJunkBotTauntAction::Execute(Event /*event*/)
{
    return CastClassTaunt(botAI, GetMimironJunkBotTaunt(botAI, bot));
}

bool MimironJunkBotHoldAction::Execute(Event /*event*/)
{
    return AttackDirect(GetMimironJunkBotHoldTarget(botAI, bot));
}

bool MimironBombTankHoldAction::Execute(Event /*event*/)
{
    context->GetValue<Unit*>("current target")->Set(nullptr);
    bot->AttackStop();
    return true;
}

bool MimironBombTankFormAction::Execute(Event /*event*/)
{
    for (char const* form : {"dire bear form", "bear form"})
    {
        if (botAI->CanCastSpell(form, bot) && botAI->CastSpell(form, bot))
            return true;
    }

    return false;
}

bool MimironPetControlAction::isUseful()
{
    MimironPetControlTrigger mimironPetControlTrigger(botAI);
    return mimironPetControlTrigger.IsActive();
}

bool MimironPetControlAction::Execute(Event /*event*/)
{
    if (IsMimironPhase4(bot))
    {
        if (Unit* focus = GetMimironPhase4Focus(botAI, bot, true))
            CommandPetAttack(botAI, focus);
        else
            StopPet(botAI);

        return false;
    }

    if (IsMimironAcuGrounded(botAI))
    {
        if (Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        {
            CommandPetAttack(botAI, aerialCommandUnit);
            return false;
        }
    }

    for (uint32 entry : {NPC_ASSAULT_BOT, NPC_JUNK_BOT, NPC_BOMB_BOT})
    {
        Unit* nearest = nullptr;
        float nearestDist = 0.0f;

        for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets no los"))
        {
            Unit* unit = botAI->GetUnit(guid);
            if (!unit || !unit->IsAlive() || unit->GetEntry() != entry)
                continue;

            float const dist = bot->GetExactDist2d(unit);
            if (!nearest || dist < nearestDist)
            {
                nearest = unit;
                nearestDist = dist;
            }
        }

        if (nearest)
        {
            CommandPetAttack(botAI, nearest);
            return false;
        }
    }

    StopPet(botAI);

    return false;
}

bool MimironApproachTargetAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    Position approach;
    if (!GetMimironTargetApproach(botAI, bot, target, GetMimironApproachRange(botAI, bot), approach))
        return false;

    if (TryMoveTo(bot->GetMapId(), approach.GetPositionX(), approach.GetPositionY(),
                  approach.GetPositionZ(), false, false, false, true,
                  MovementPriority::MOVEMENT_COMBAT, true) != MoveOutcome::Issued)
        return false;

    return true;
}

bool MimironDodgeFlamesAction::isUseful()
{
    MimironDodgeFlamesTrigger mimironDodgeFlamesTrigger(botAI);
    return mimironDodgeFlamesTrigger.IsActive();
}

bool MimironDodgeFlamesAction::Execute(Event /*event*/)
{
    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);

    std::vector<Position> cluster;
    for (Position const& node : hazards.flames)
        if (bot->GetExactDist2d(node.GetPositionX(), node.GetPositionY()) < ULDUAR_MIMIRON_FLAMES_BURN_RADIUS)
            cluster.push_back(node);

    if (cluster.empty())
        return false;

    float cx = 0.0f, cy = 0.0f;
    for (Position const& node : cluster)
    {
        cx += node.GetPositionX();
        cy += node.GetPositionY();
    }
    cx /= cluster.size();
    cy /= cluster.size();

    Position const centre(cx, cy, bot->GetPositionZ());
    float spread = 0.0f;
    for (Position const& node : cluster)
        spread = std::max(spread, centre.GetExactDist2d(node.GetPositionX(), node.GetPositionY()));

    std::optional<float> toward;
    Position slot;
    float tolerance = 0.0f;
    if (GetMimironSpreadSlot(botAI, bot, slot, tolerance) &&
        bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) > tolerance)
        toward = bot->GetAngle(slot.GetPositionX(), slot.GetPositionY());
    else if (Unit* target = AI_VALUE(Unit*, "current target"))
        toward = bot->GetAngle(target);

    for (size_t rung = 0; rung < std::size(ULDUAR_MIMIRON_FLAMES_STEP_LADDER); ++rung)
    {
        float const step = ULDUAR_MIMIRON_FLAMES_STEP_LADDER[rung];
        bool const last = rung + 1 == std::size(ULDUAR_MIMIRON_FLAMES_STEP_LADDER);

        float const hop = std::min(ULDUAR_MIMIRON_FLAMES_RADIUS + spread + step,
                                   ULDUAR_MIMIRON_FLAMES_MAX_HOP);

        if (MoveAwayClearOfMines(centre, hop, MovementPriority::MOVEMENT_FORCED, last, true, 0.0f,
                                 toward, true))
        {
            NoteMimironFireDodge(bot);
            NoteMimironFlamesBooking(bot, AI_VALUE(LastMovement&, "last movement").msTime);
            return true;
        }
    }

    return false;
}

bool MimironFireBotAction::isUseful()
{
    MimironFireBotTrigger mimironFireBotTrigger(botAI);
    return mimironFireBotTrigger.IsActive();
}

bool MimironFireBotAction::Execute(Event /*event*/)
{
    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);

    for (Position const& lane : hazards.sprayLanes)
    {
        float const dx = bot->GetPositionX() - lane.GetPositionX();
        float const dy = bot->GetPositionY() - lane.GetPositionY();
        float const facing = lane.GetOrientation();
        float const ahead = dx * std::cos(facing) + dy * std::sin(facing);
        float const side = dy * std::cos(facing) - dx * std::sin(facing);
        if (ahead < 0.0f || ahead >= ULDUAR_MIMIRON_FIREBOT_SPRAY_LENGTH ||
            std::fabs(side) >= ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH)
            continue;

        LastMovement& booking = AI_VALUE(LastMovement&, "last movement");
        MimironMine const* mine = MineOf(bot);
        if (mine && mine->flamesBookingMs && booking.msTime == mine->flamesBookingMs &&
            booking.priority == MovementPriority::MOVEMENT_FORCED)
            booking.priority = MovementPriority::MOVEMENT_COMBAT;

        float const out = side >= 0.0f ? 1.0f : -1.0f;
        size_t const rungs = std::size(ULDUAR_MIMIRON_FIREBOT_SPRAY_ESCAPE_LADDER);
        for (size_t rung = 0; rung <= rungs; ++rung)
        {
            for (float const across : {1.0f, -1.0f})
            {
                float const step = rung == 0 ? ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH +
                                                   ULDUAR_MIMIRON_FIREBOT_SPRAY_SIDESTEP - across * std::fabs(side)
                                             : ULDUAR_MIMIRON_FIREBOT_SPRAY_ESCAPE_LADDER[rung - 1];
                float const dir = across * out;
                Position const dest(bot->GetPositionX() - dir * step * std::sin(facing),
                                    bot->GetPositionY() + dir * step * std::cos(facing), bot->GetPositionZ());

                if (MoveTowardClearOfMines(dest, MovementPriority::MOVEMENT_FORCED, rung == rungs && across < 0.0f,
                                           true, true, false))
                {
                    NoteMimironFireDodge(bot);
                    return true;
                }
            }
        }

        return false;
    }

    Position const* nearest = nullptr;
    float nearestDist = ULDUAR_MIMIRON_FIREBOT_SIREN_CLEARANCE;
    for (Position const& fireBot : hazards.fireBots)
    {
        float const dist = bot->GetExactDist2d(fireBot.GetPositionX(), fireBot.GetPositionY());
        if (dist < nearestDist)
        {
            nearest = &fireBot;
            nearestDist = dist;
        }
    }

    if (!nearest ||
        IsMimironSpotFireBotSafe(bot, hazards, bot->GetPosition(), ULDUAR_MIMIRON_FIREBOT_SIREN_CLEARANCE,
                                 ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH))
        return false;

    return MoveAwayClearOfMines(*nearest, ULDUAR_MIMIRON_FIREBOT_SIREN_FLEE - nearestDist,
                                MovementPriority::MOVEMENT_FORCED, true, false,
                                ULDUAR_MIMIRON_FIREBOT_SIREN_FLEE);
}

bool MimironFrostBombAction::isUseful()
{
    MimironFrostBombTrigger mimironFrostBombTrigger(botAI);
    return mimironFrostBombTrigger.IsActive();
}

bool MimironFrostBombAction::Execute(Event /*event*/)
{
    Creature* frostBomb = bot->FindNearestCreature(NPC_FROST_BOMB, ULDUAR_MIMIRON_FROST_BOMB_RADIUS);
    if (!frostBomb)
        return false;

    float const gap = ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE - bot->GetExactDist2d(frostBomb);
    std::optional<float> lean = GetMimironPhase4BombLean(botAI, bot, frostBomb);
    if (!lean)
        lean = GetMimironPhase2BombLean(botAI, bot, frostBomb);

    return MoveAwayClearOfMines(frostBomb, gap, MovementPriority::MOVEMENT_FORCED, true, true,
                                ULDUAR_MIMIRON_FROST_BOMB_CLEARANCE, true, false, lean);
}

bool MimironSetDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* currentTarget = AI_VALUE(Unit*, "current target");

    if (IsMimironPhase4(bot) && !PlayerbotAI::IsHeal(bot) &&
        !GetMimironPhase4Focus(botAI, bot, PlayerbotAI::IsMelee(bot)))
    {
        bot->AttackStop();
        return true;
    }

    bool const phase3Wait =
        PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot) && IsMimironAcuAirborne(botAI, bot);

    Unit* target = GetMimironDpsTarget(botAI, bot, currentTarget, !phase3Wait);
    if (!target)
    {
        if (!phase3Wait)
            return false;

        bot->AttackStop();
        return true;
    }

    if (PlayerbotAI::IsMelee(bot) && !bot->IsWithinLOSInMap(target))
        return ApproachOutOfSight(target);

    bool needsAttack = currentTarget != target;
    if (PlayerbotAI::IsMelee(bot))
        needsAttack = needsAttack || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);

    return needsAttack ? Attack(target) : false;
}

bool MimironSetDpsPriorityAction::ApproachOutOfSight(Unit* target)
{
    Position slot;
    MimironP3Wx2LaserBarrageTrigger barrage(botAI);
    if (GetMimironSpreadSlot(botAI, bot, slot) || barrage.IsActive() || IsMimironNearFrostBomb(botAI) ||
        IsMimironNearRocket(botAI) || IsMimironHeldByFire(botAI))
        return false;

    Position approach;
    if (!GetMimironSightApproach(botAI, bot, target, GetMimironApproachRange(botAI, bot), approach))
        return false;

    if (TryMoveTo(bot->GetMapId(), approach.GetPositionX(), approach.GetPositionY(),
                  approach.GetPositionZ(), false, false, false, true,
                  MovementPriority::MOVEMENT_COMBAT, true) != MoveOutcome::Issued)
        return false;

    return true;
}

bool MimironPlasmaBlastDefensiveAction::isUseful()
{
    MimironPlasmaBlastDefensiveTrigger mimironPlasmaBlastDefensiveTrigger(botAI);
    return mimironPlasmaBlastDefensiveTrigger.IsActive();
}

bool MimironPlasmaBlastDefensiveAction::Execute(Event /*event*/)
{
    Unit* victim = GetMimironPlasmaVictim(bot);
    if (!victim)
        return false;

    if (victim == bot)
    {
        uint32 const defensive = NextTankDefensive(botAI, bot);
        if (!defensive)
            return false;

        return ClaimMimironPlasmaWindow(bot) && botAI->CastSpell(defensive, bot);
    }

    if (HasMimironTankDefensive(victim))
        return false;

    for (char const* external : HEALER_EXTERNALS)
    {
        if (!botAI->CanCastSpell(external, victim))
            continue;

        if (!ClaimMimironPlasmaWindow(bot))
            return false;

        return botAI->CastSpell(external, victim);
    }

    return false;
}

Player* MimironRedirectThreatAction::GetRedirectTank()
{
    UldTargetReadScope const share(botAI);
    if (!GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) ||
        GetUldUnitByEntry(botAI, NPC_VX001) ||
        GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return nullptr;

    Unit* mainTank = AI_VALUE(Unit*, "main tank");
    return mainTank ? mainTank->ToPlayer() : nullptr;
}

Unit* MimironRedirectThreatAction::GetThreatDumpTarget()
{
    return GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
}

bool MimironSlowBombBotAction::isUseful()
{
    MimironSlowBombBotTrigger mimironSlowBombBotTrigger(botAI);
    return mimironSlowBombBotTrigger.IsActive();
}

bool MimironSlowBombBotAction::Execute(Event event)
{
    std::string const spell = GetMimironBombBotSnare(bot);
    if (spell.empty())
        return false;

    return botAI->DoSpecificAction(spell, event, true);
}

bool MimironMagneticCoreAction::isUseful()
{
    MimironMagneticCoreTrigger mimironMagneticCoreTrigger(botAI);
    return mimironMagneticCoreTrigger.IsActive();
}

bool MimironMagneticCoreAction::Execute(Event /*event*/)
{
    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
    if (!aerialCommandUnit)
        return false;

    uint32 const held = bot->GetItemCount(ITEM_MIMIRON_MAGNETIC_CORE, false);
    Item* core = bot->GetItemByEntry(ITEM_MIMIRON_MAGNETIC_CORE);

    uint32 const remaining = core ? core->GetUInt32Value(ITEM_FIELD_DURATION) : 0;
    bool const expiring = remaining && remaining * IN_MILLISECONDS <= ULDUAR_MIMIRON_CORE_HOLD_EXPIRY_MS;
    bool const acuLow = aerialCommandUnit->GetHealthPct() <= ULDUAR_MIMIRON_CORE_HOLD_RELEASE_PCT;

    bool const ready = IsMimironCoreUseReady(botAI, bot);

    if (!core && ready)
        chaining = false;

    auto const waitUnderAcu = [&]()
    {
        if (bot->GetExactDist2d(aerialCommandUnit) <= ULDUAR_MIMIRON_CORE_USE_RANGE)
            return false;

        return MoveTo(aerialCommandUnit->GetMapId(), aerialCommandUnit->GetPositionX(),
                      aerialCommandUnit->GetPositionY(), bot->GetPositionZ(), false, false, false,
                      true, MovementPriority::MOVEMENT_COMBAT, true);
    };

    bool const spendHeldNow = core && (expiring || acuLow || (chaining && ready));
    if (held < ULDUAR_MIMIRON_CORE_BANK && !spendHeldNow)
    {
        Creature* corpse = GetMimironCoreCorpse(bot);
        if (!corpse && !core)
            return false;

        if (corpse)
        {
            if (bot->GetExactDist2d(corpse) > ULDUAR_MIMIRON_CORE_LOOT_RANGE)
            {
                return MoveTo(corpse->GetMapId(), corpse->GetPositionX(), corpse->GetPositionY(),
                              corpse->GetPositionZ(), false, false, false, true,
                              MovementPriority::MOVEMENT_COMBAT, true);
            }

            if (TakeMimironCore(bot, corpse))
                return true;

            if (!core)
                return false;
        }
    }

    if (!core)
        return false;

    if (!ready)
        return waitUnderAcu();

    if (!chaining && held < ULDUAR_MIMIRON_CORE_BANK && !acuLow && !expiring &&
        !bot->FindNearestCreature(NPC_ASSAULT_BOT, ULDUAR_MIMIRON_CORE_SEARCH_RANGE, true))
        return waitUnderAcu();

    if (bot->GetExactDist2d(aerialCommandUnit) > ULDUAR_MIMIRON_CORE_USE_RANGE)
    {
        return MoveTo(aerialCommandUnit->GetMapId(), aerialCommandUnit->GetPositionX(),
                      aerialCommandUnit->GetPositionY(), bot->GetPositionZ(), false, false, false,
                      true, MovementPriority::MOVEMENT_COMBAT, true);
    }

    if (bot->CanUseItem(core) != EQUIP_ERR_OK || bot->IsNonMeleeSpellCast(false))
        return false;

    uint32 spellId = 0;
    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
    {
        if (core->GetTemplate()->Spells[i].SpellId > 0)
        {
            spellId = core->GetTemplate()->Spells[i].SpellId;
            break;
        }
    }

    if (!spellId)
        return false;

    uint8 const bagIndex = core->GetBagSlot();
    uint8 const slot = core->GetSlot();
    constexpr uint8 castCount = 0;
    constexpr uint32 glyphIndex = 0;
    constexpr uint8 castFlags = 0;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex;
    packet << slot;
    packet << castCount;
    packet << spellId;
    packet << core->GetGUID();
    packet << glyphIndex;
    packet << castFlags;
    packet << (uint32)TARGET_FLAG_NONE;

    bot->GetSession()->HandleUseItemOpcode(packet);
    NoteMimironCoreSpent(bot);
    chaining = true;
    return true;
}

bool MimironFrostResistanceAction::Execute(Event /*event*/)
{
    return botAI->DoSpecificAction("frost resistance aura", Event(), true);
}
