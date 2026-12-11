/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDACTIONS_FLAMELEVIATHAN_H
#define PLAYERBOTS_ULDACTIONS_FLAMELEVIATHAN_H

#include "Action.h"
#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Position.h"
#include "FlameLeviathanCommon.h"
#include "UldTriggers.h"
#include "Vehicle.h"

#include <optional>
#include <vector>

class FlameLeviathanVehicleAction : public Action
{
public:
    static constexpr char const* Name = "flame leviathan vehicle";

    FlameLeviathanVehicleAction(PlayerbotAI* botAI) : Action(botAI, Name), _sight(botAI) {}
    bool Execute(Event event) override;

protected:
    bool DemolisherAction(Unit* target);
    bool DemolisherTurretAction(Unit* target);
    bool SiegeEngineAction(Unit* target);
    bool SiegeEngineTurretAction(Unit* target);
    bool ChopperAction(Unit* target);

    bool ThrowPassenger(Unit* boss);
    bool LoadIntoCatapult(bool& held);
    bool CatapultPassengerAction();
    bool ChopperPassengerAction();
    bool FirstAidKit();
    bool GrabInFlight();

    Aura* TrackBarrels(Unit* target);

    bool CastVehicle(uint32 spellId, Unit* target, uint32 cooldownMs = 1000);

private:
    Unit* _vehicleBase = nullptr;
    UldFlameLeviathan::FlameLeviathanSight _sight;

    std::vector<uint32> _barrelsInFlight;
    uint32 _barrelLeadMs = 0;
    ObjectGuid _barrelTarget;
    uint8 _lastPyriteStacks = 0;
    int32 _lastPyriteDurationMs = 0;

    uint32 _catapultSinceMs = 0;
    uint32 _turnWaitMs = 0;

    ObjectGuid _grabbedCrate;
    uint32 _grabMs = 0;
    uint32 _grabFlightMs = 0;
};

class FlameLeviathanSeatAction : public AttackAction
{
public:
    static constexpr char const* Name = "flame leviathan seat";

    FlameLeviathanSeatAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}
    bool Execute(Event event) override;

private:
    bool Leave();
};

class FlameLeviathanEnterVehicleAction : public MovementAction
{
public:
    static constexpr char const* Name = "flame leviathan enter vehicle";

    FlameLeviathanEnterVehicleAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class FlameLeviathanInterruptVentsAction : public Action
{
public:
    static constexpr char const* Name = "flame leviathan interrupt vents";

    FlameLeviathanInterruptVentsAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class FlameLeviathanDriveAction : public MovementAction
{
public:
    static constexpr char const* Name = "flame leviathan drive";

    FlameLeviathanDriveAction(PlayerbotAI* botAI) : MovementAction(botAI, Name), _sight(botAI) {}
    bool Execute(Event event) override;

protected:
    bool Kite(Unit* boss);
    std::optional<Position> DetourAroundFire(Unit* boss, Position const& goal, bool mayClose,
                                             float margin = UldFlameLeviathan::ULDUAR_FL_TOWER_HAZARD_MARGIN,
                                             float maxTurn = float(M_PI));
    std::optional<Position> DetourToClearGoal(Unit* boss, Position const& goal);
    bool ClearHazard(Unit* hazard, Unit* keepInReachOf = nullptr);
    bool ClearBatteringRam(Unit* boss);
    bool DetourToCrate(Unit* boss);
    bool HoldStation(Unit* boss);

    bool RushToVents(Unit* boss);

    bool Catapult(Unit* boss);
    bool Ferry(Unit* boss);
    bool Pickup(Unit* boss);

    bool DriveTo(Position const& goal, Unit* faceTarget, bool faceAway,
                 MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                 float arrive = UldFlameLeviathan::ULDUAR_FL_ARRIVE_TOLERANCE);

    bool DriveTo(Position const& goal, Position const& facePoint,
                 MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);

    bool DriveToImpl(Position const& goal, std::optional<float> facing, MovementPriority priority,
                     float arrive = UldFlameLeviathan::ULDUAR_FL_ARRIVE_TOLERANCE);

    Unit* NearestCrate(float radius);
    void ResetKite();

private:
    Unit* _vehicleBase = nullptr;
    UldFlameLeviathan::FlameLeviathanSight _sight;

    Position _issued;
    bool _hasIssued = false;
    bool _parked = false;

    int32 _kiteIdx = -1;
    int8 _kiteDir = 0;

    int8 _detourSide = 0;
    uint32 _detourSideMs = 0;
    Position _detourGoal;

    std::optional<Position> _dodgeGoal;
};

#endif
