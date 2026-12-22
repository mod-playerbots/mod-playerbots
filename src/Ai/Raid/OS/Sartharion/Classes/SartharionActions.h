/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONACTIONS_H
#define _PLAYERBOT_SARTHARIONACTIONS_H

#include "AttackAction.h"
#include "MovementActions.h"
#include "RaidDirectTargeting.h"
#include "RaidRedirectThreat.h"
#include "SartharionCommon.h"

class SartharionPositioningAction : public MovementAction
{
public:
    SartharionPositioningAction(PlayerbotAI* botAI, std::string const name) : MovementAction(botAI, name) {}

protected:
    bool MoveToClamped(float x, float y, float tolerance = OsSartharion::CORRIDOR_ARRIVAL_TOLERANCE,
                       MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);

    bool IssueMove(float x, float y, MovementPriority priority, bool rejectOnCollision);
};

class SartharionTsunamiCorridorAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion tsunami corridor";

    SartharionTsunamiCorridorAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionAvoidTwilightFissureAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion avoid twilight fissure";

    SartharionAvoidTwilightFissureAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionHoldAction : public AttackAction
{
public:
    SartharionHoldAction(PlayerbotAI* botAI, std::string const name) : AttackAction(botAI, name) {}

protected:
    bool IssueMove(float x, float y, MovementPriority priority, bool rejectOnCollision);
};

class SartharionMainTankHoldAction : public SartharionHoldAction
{
public:
    static constexpr char const* Name = "sartharion main tank hold";

    SartharionMainTankHoldAction(PlayerbotAI* botAI) : SartharionHoldAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionFlankAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion flank";

    SartharionFlankAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionDrakeRearAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion drake rear";

    SartharionDrakeRearAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionTankShapeshiftAction : public Action
{
public:
    static constexpr char const* Name = "sartharion tank shapeshift";

    SartharionTankShapeshiftAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionReturnToPlatformAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion return to platform";

    SartharionReturnToPlatformAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionDrakeLandingPositionAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion drake landing position";

    SartharionDrakeLandingPositionAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionOffTankHoldAction : public SartharionHoldAction
{
public:
    static constexpr char const* Name = "sartharion offtank hold";

    SartharionOffTankHoldAction(PlayerbotAI* botAI) : SartharionHoldAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionRaidHoldAction : public SartharionPositioningAction
{
public:
    static constexpr char const* Name = "sartharion raid hold";

    SartharionRaidHoldAction(PlayerbotAI* botAI) : SartharionPositioningAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionRedirectThreatAction : public RaidRedirectThreatAction
{
public:
    static constexpr char const* Name = "sartharion redirect threat";

    SartharionRedirectThreatAction(PlayerbotAI* botAI) : RaidRedirectThreatAction(botAI, Name) {}

protected:
    Player* GetRedirectTank() override;
    Unit* GetThreatDumpTarget() override;
};

class SartharionMainTankCooldownAction : public Action
{
public:
    static constexpr char const* Name = "sartharion main tank cooldown";

    SartharionMainTankCooldownAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionBeaconAction : public Action
{
public:
    static constexpr char const* Name = "sartharion beacon on main tank";

    SartharionBeaconAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionGuardianSpiritAction : public Action
{
public:
    static constexpr char const* Name = "sartharion guardian spirit";

    SartharionGuardianSpiritAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionWaveHotAction : public Action
{
public:
    static constexpr char const* Name = "sartharion wave hot";

    SartharionWaveHotAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionMainTankAuraAction : public Action
{
public:
    static constexpr char const* Name = "sartharion main tank aura";

    SartharionMainTankAuraAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionDemoralizeAction : public Action
{
public:
    static constexpr char const* Name = "sartharion demoralize";

    SartharionDemoralizeAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionTranquilizeEnrageAction : public Action
{
public:
    static constexpr char const* Name = "sartharion tranquilize enrage";

    SartharionTranquilizeEnrageAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionAttackTargetAction : public RaidDirectAttackAction
{
public:
    static constexpr char const* Name = "sartharion attack target";

    SartharionAttackTargetAction(PlayerbotAI* botAI) : RaidDirectAttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionOffTankCooldownAction : public Action
{
public:
    static constexpr char const* Name = "sartharion offtank cooldown";

    SartharionOffTankCooldownAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionRealmDefensiveAction : public Action
{
public:
    static constexpr char const* Name = "sartharion realm defensive";

    SartharionRealmDefensiveAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionEnterTwilightPortalAction : public MovementAction
{
public:
    static constexpr char const* Name = "sartharion enter twilight portal";

    SartharionEnterTwilightPortalAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionExitTwilightPortalAction : public MovementAction
{
public:
    static constexpr char const* Name = "sartharion exit twilight portal";

    SartharionExitTwilightPortalAction(PlayerbotAI* botAI) : MovementAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class SartharionRealmReengageAction : public Action
{
public:
    static constexpr char const* Name = "sartharion realm reengage";

    SartharionRealmReengageAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

#endif
