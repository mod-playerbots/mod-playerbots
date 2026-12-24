/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESACTIONS_H
#define _PLAYERBOT_DRAKESACTIONS_H

#include "AttackAction.h"
#include "DrakesCommon.h"
#include "MovementActions.h"
#include "RaidDirectTargeting.h"

#include <string>

class DrakeFissureDodgeAction : public MovementAction
{
public:
    DrakeFissureDodgeAction(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : MovementAction(botAI, name), _drake(drake) {}
    bool Execute(Event event) override;

private:
    OsDrakes::SoloDrake _drake;
};

class DrakeMainTankAction : public AttackAction
{
public:
    DrakeMainTankAction(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : AttackAction(botAI, name), _drake(drake) {}
    bool Execute(Event event) override;

private:
    OsDrakes::SoloDrake _drake;
};

class DrakeAttackTargetAction : public RaidDirectAttackAction
{
public:
    DrakeAttackTargetAction(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : RaidDirectAttackAction(botAI, name), _drake(drake) {}
    bool Execute(Event event) override;

private:
    OsDrakes::SoloDrake _drake;
};

class DrakePortalAction : public MovementAction
{
public:
    DrakePortalAction(PlayerbotAI* botAI, std::string const name, uint32 portalEntry)
        : MovementAction(botAI, name), _portalEntry(portalEntry) {}
    bool Execute(Event event) override;

private:
    uint32 _portalEntry;
};

class DrakeTankCooldownAction : public Action
{
public:
    DrakeTankCooldownAction(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : Action(botAI, name), _drake(drake) {}
    bool Execute(Event event) override;

private:
    OsDrakes::SoloDrake _drake;
};

#endif
