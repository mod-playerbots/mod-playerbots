/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLACTIONS_H
#define PLAYERBOTS_BWLACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "FollowActions.h"
#include "MovementActions.h"

// General

class BwlOnyxiaScaleCloakAuraCheckAction : public Action
{
public:
    BwlOnyxiaScaleCloakAuraCheckAction(PlayerbotAI* botAI) : Action(botAI, "bwl onyxia scale cloak aura check") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class BwlTurnOffSuppressionDeviceAction : public Action
{
public:
    BwlTurnOffSuppressionDeviceAction(PlayerbotAI* botAI) : Action(botAI, "bwl turn off suppression device") {}
    bool Execute(Event event) override;
};

// Razorgore the Untamed

class BwlRazorgoreAvoidAoeAction : public MovementAction
{
public:
    BwlRazorgoreAvoidAoeAction(PlayerbotAI* botAI) : MovementAction(botAI, "bwl razorgore avoid aoe") {}
    bool Execute(Event event) override;
};

class BwlRazorgoreMarkBossAction : public AttackAction
{
public:
    BwlRazorgoreMarkBossAction(PlayerbotAI* botAI) : AttackAction(botAI, "bwl razorgore mark boss") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// Vaelastrasz the Corrupt

class BwlVaelastraszMoveAwayAction : public MovementAction
{
public:
    BwlVaelastraszMoveAwayAction(PlayerbotAI* botAI) : MovementAction(botAI, "bwl vaelastrasz move away") {}
    bool Execute(Event event) override;

private:
    bool CalculateFleeDirection(Unit const* boss, float& fleeX, float& fleeY) const;
    bool MoveAlongFleeDirection(Unit const* boss, float fleeX, float fleeY);
};

// Broodlord Lashlayer

class BwlBroodlordRangedMoveAwayAction : public MovementAction
{
public:
    BwlBroodlordRangedMoveAwayAction(PlayerbotAI* botAI) : MovementAction(botAI, "bwl broodlord ranged move away") {}
    bool Execute(Event event) override;
};

// Firemaw / Ebonroc / Flamegor

class BwlBlackDrakeAvoidBreathAction : public BossRearFlankAction
{
public:
    BwlBlackDrakeAvoidBreathAction(PlayerbotAI* botAI, std::string const& bossName,
                                   float minAngle = ANGLE_45_DEG)
        : BossRearFlankAction(botAI, bossName, 0.0f, minAngle, M_PI) {}
    bool isUseful() override;
};

// Chromaggus

class BwlUseHourglassSandAction : public Action
{
public:
    BwlUseHourglassSandAction(PlayerbotAI* botAI) : Action(botAI, "bwl use hourglass sand") {}
    bool Execute(Event event) override;
};

// Nefarian

class BwlNefarianKillCorruptedTotemAction : public AttackAction
{
public:
    BwlNefarianKillCorruptedTotemAction(PlayerbotAI* botAI) : AttackAction(botAI, "bwl nefarian kill corrupted totem") {}
    bool Execute(Event event) override;
};

// Trash

// Keeps the state of the pack fight. It fails on purpose, so it takes no tick from the bot.
class BwlDeathTalonWyrmguardTrackAction : public Action
{
public:
    BwlDeathTalonWyrmguardTrackAction(PlayerbotAI* botAI) : Action(botAI, "bwl death talon wyrmguard track") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardResetAction : public Action
{
public:
    BwlDeathTalonWyrmguardResetAction(PlayerbotAI* botAI) : Action(botAI, "bwl death talon wyrmguard reset") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardMarkAction : public Action
{
public:
    BwlDeathTalonWyrmguardMarkAction(PlayerbotAI* botAI) : Action(botAI, "bwl death talon wyrmguard mark") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardHoldSelectAction : public Action
{
public:
    BwlDeathTalonWyrmguardHoldSelectAction(PlayerbotAI* botAI) : Action(botAI, "bwl death talon wyrmguard hold select") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardTakeAction : public AttackAction
{
public:
    BwlDeathTalonWyrmguardTakeAction(PlayerbotAI* botAI) : AttackAction(botAI, "bwl death talon wyrmguard take") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardTankSpreadAction : public MovementAction
{
public:
    BwlDeathTalonWyrmguardTankSpreadAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "bwl death talon wyrmguard tank spread") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardPullBackAction : public MovementAction
{
public:
    BwlDeathTalonWyrmguardPullBackAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "bwl death talon wyrmguard pull back") {}
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardTakePositionAction : public MovementAction
{
public:
    BwlDeathTalonWyrmguardTakePositionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "bwl death talon wyrmguard take position")
    {
    }
    bool Execute(Event event) override;
};

class BwlDeathTalonWyrmguardRangedMoveAwayAction : public MovementAction
{
public:
    BwlDeathTalonWyrmguardRangedMoveAwayAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "bwl death talon wyrmguard ranged move away")
    {
    }
    Unit* GetTarget() override;
    bool Execute(Event event) override;

private:
    bool MoveAwayFromWyrmguard(Unit* wyrmguard, float distance);
};

// The main tank tells the leader what the pull waits for.
class BwlDeathTalonWyrmguardEbonrocCallAction : public Action
{
public:
    BwlDeathTalonWyrmguardEbonrocCallAction(PlayerbotAI* botAI)
        : Action(botAI, "bwl death talon wyrmguard ebonroc call")
    {
    }
    bool Execute(Event event) override;
};

// A follow of the leader that stops at a line, so other modules' follow suppressions stop it too; the follow holds of
// this module leave it out.
class BwlDeathTalonWyrmguardWaitFollowAction : public FollowAction
{
public:
    BwlDeathTalonWyrmguardWaitFollowAction(PlayerbotAI* botAI)
        : FollowAction(botAI, "bwl death talon wyrmguard wait follow")
    {
    }
    bool Execute(Event event) override;
    bool isUseful() override;
};

// A direct command releases the bot from its station, wait point and follow hold. It fails on purpose, so the command still runs.
class BwlDeathTalonWyrmguardReleaseAction : public Action
{
public:
    BwlDeathTalonWyrmguardReleaseAction(PlayerbotAI* botAI) : Action(botAI, "bwl death talon wyrmguard release") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// Whispers the player of an attack or pull command that is held while Ebonroc can reach the pack.
class BwlDeathTalonWyrmguardCommandHeldAction : public Action
{
public:
    BwlDeathTalonWyrmguardCommandHeldAction(PlayerbotAI* botAI, std::string const& name,
                                            std::string const& commandedAction)
        : Action(botAI, name), commandedAction(commandedAction)
    {
    }
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    std::string const commandedAction;
};

#endif
