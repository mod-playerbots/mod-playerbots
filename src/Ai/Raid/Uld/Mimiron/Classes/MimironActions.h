/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDACTIONS_MIMIRON_H
#define PLAYERBOTS_ULDACTIONS_MIMIRON_H

#include "Action.h"
#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "PlayerbotAI.h"
#include "RaidDirectTargeting.h"
#include "RaidRedirectThreat.h"
#include "Playerbots.h"
#include "MimironCommon.h"
#include "UldTriggers.h"
#include "Vehicle.h"

#include <optional>

class MimironResetEncounterStateAction : public Action
{
public:
    static constexpr char const* Name = "mimiron reset encounter state action";

    MimironResetEncounterStateAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironFleeAction : public MovementAction
{
public:
    MimironFleeAction(PlayerbotAI* botAI, std::string const name) : MovementAction(botAI, name) {}

protected:
    bool MoveAwayClearOfMines(Unit* from, float distance,
                              MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                              bool fallbackUnfiltered = true, bool interrupt = false, float clearRadius = 0.0f,
                              bool sectorScreen = false, bool allowFire = false,
                              std::optional<float> toward = std::nullopt);

    bool MoveAwayClearOfMines(Position const& from, float distance,
                              MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                              bool fallbackUnfiltered = true, bool interrupt = false, float clearRadius = 0.0f,
                              std::optional<float> toward = std::nullopt, bool sectorScreen = false);

    bool MoveTowardClearOfMines(Position const& dest,
                                MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                                bool fallbackUnfiltered = true, bool interrupt = false, bool allowFire = false,
                                bool sirenScreen = true);

private:
    bool FleeFan(Position const& from, Unit* fallbackFrom, float distance, MovementPriority priority,
                 bool fallbackUnfiltered, bool interrupt, float clearRadius = 0.0f,
                 bool allowFire = false, bool sectorScreen = false,
                 std::optional<float> toward = std::nullopt, bool sirenScreen = true, bool clumpScreen = true,
                 bool relaxed = false, std::optional<float> farFrom = std::nullopt);

    bool MoveAwayOnFloor(Unit* from, float distance);
};

class MimironUnreachableStepAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron unreachable step action";

    MimironUnreachableStepAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironShockBlastAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron shock blast action";

    MimironShockBlastAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool FleeShockToAnchor();
};

class MimironPhase1PositioningAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron phase 1 positioning action";

    MimironPhase1PositioningAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironP3Wx2LaserBarrageAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron p3wx2 laser barrage action";

    MimironP3Wx2LaserBarrageAction(PlayerbotAI* botAI)
        : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironArcSpreadAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron arc spread action";

    MimironArcSpreadAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironOpeningPocketAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron opening pocket action";

    MimironOpeningPocketAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironAerialCommandUnitAction : public Action
{
public:
    static constexpr char const* Name = "mimiron aerial command unit action";

    MimironAerialCommandUnitAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironRocketStrikeAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron rocket strike action";

    MimironRocketStrikeAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironPhase4FocusAction : public AttackAction
{
public:
    static constexpr char const* Name = "mimiron phase 4 focus action";

    MimironPhase4FocusAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironMagneticCoreAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron magnetic core action";

    MimironMagneticCoreAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool chaining = false;
};

class MimironFrostResistanceAction : public Action
{
public:
    static constexpr char const* Name = "mimiron frost resistance action";

    MimironFrostResistanceAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class MimironPlasmaBlastDefensiveAction : public Action
{
public:
    static constexpr char const* Name = "mimiron plasma blast defensive action";

    MimironPlasmaBlastDefensiveAction(PlayerbotAI* botAI)
        : Action(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;

private:
    static constexpr char const* HEALER_EXTERNALS[] = {"pain suppression", "guardian spirit",
                                                       "hand of sacrifice"};
};

class MimironRedirectThreatAction : public RaidRedirectThreatAction
{
public:
    static constexpr char const* Name = "mimiron redirect threat action";

    MimironRedirectThreatAction(PlayerbotAI* botAI)
        : RaidRedirectThreatAction(botAI, Name) {}

protected:
    Player* GetRedirectTank() override;
    Unit* GetThreatDumpTarget() override;
};

class MimironSetDpsPriorityAction : public AttackAction
{
public:
    static constexpr char const* Name = "mimiron set dps priority action";

    MimironSetDpsPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, Name) {}

    bool Execute(Event event) override;

private:
    bool ApproachOutOfSight(Unit* target);
};

class MimironProximityMineAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron proximity mine action";

    MimironProximityMineAction(PlayerbotAI* botAI)
        : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironBombBotAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron bomb bot action";

    MimironBombBotAction(PlayerbotAI* botAI)
        : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironBombBotTauntAction : public RaidDirectAttackAction
{
public:
    static constexpr char const* Name = "mimiron bomb bot taunt action";

    MimironBombBotTauntAction(PlayerbotAI* botAI) : RaidDirectAttackAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironJunkBotTauntAction : public Action
{
public:
    static constexpr char const* Name = "mimiron junk bot taunt action";

    MimironJunkBotTauntAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironJunkBotHoldAction : public RaidDirectAttackAction
{
public:
    static constexpr char const* Name = "mimiron junk bot hold action";

    MimironJunkBotHoldAction(PlayerbotAI* botAI) : RaidDirectAttackAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironBombTankHoldAction : public Action
{
public:
    static constexpr char const* Name = "mimiron bomb tank hold action";

    MimironBombTankHoldAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironBombTankFormAction : public Action
{
public:
    static constexpr char const* Name = "mimiron bomb tank form action";

    MimironBombTankFormAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironPetControlAction : public Action
{
public:
    static constexpr char const* Name = "mimiron pet control action";

    MimironPetControlAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironApproachTargetAction : public MovementAction
{
public:
    static constexpr char const* Name = "mimiron approach target action";

    MimironApproachTargetAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}

    bool Execute(Event event) override;
};

class MimironDodgeFlamesAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron dodge flames action";

    MimironDodgeFlamesAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironFrostBombAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron frost bomb action";

    MimironFrostBombAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironFireBotAction : public MimironFleeAction
{
public:
    static constexpr char const* Name = "mimiron fire bot action";

    MimironFireBotAction(PlayerbotAI* botAI) : MimironFleeAction(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MimironSlowBombBotAction : public Action
{
public:
    static constexpr char const* Name = "mimiron slow bomb bot action";

    MimironSlowBombBotAction(PlayerbotAI* botAI) : Action(botAI, Name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
