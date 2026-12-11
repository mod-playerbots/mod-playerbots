/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESTRIGGERS_H
#define _PLAYERBOT_DRAKESTRIGGERS_H

#include "DrakesCommon.h"
#include "Trigger.h"

#include <string>

class DrakeTrigger : public Trigger
{
public:
    DrakeTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : Trigger(botAI, name), _drake(drake) {}

protected:
    OsDrakes::SoloDrake _drake;
};

class DrakeFissureTrigger : public DrakeTrigger
{
public:
    DrakeFissureTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakeMainTankTrigger : public DrakeTrigger
{
public:
    DrakeMainTankTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakeTargetTrigger : public DrakeTrigger
{
public:
    DrakeTargetTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakePortalEnterTrigger : public DrakeTrigger
{
public:
    DrakePortalEnterTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakeRealmExitTrigger : public DrakeTrigger
{
public:
    DrakeRealmExitTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakeTankCooldownTrigger : public DrakeTrigger
{
public:
    DrakeTankCooldownTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class DrakeMeleeBreathTrigger : public DrakeTrigger
{
public:
    DrakeMeleeBreathTrigger(PlayerbotAI* botAI, std::string const name, OsDrakes::SoloDrake drake)
        : DrakeTrigger(botAI, name, drake) {}
    bool IsActive() override;
};

class TenebronMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "tenebron melee breath";

    TenebronMeleeBreathTrigger(PlayerbotAI* botAI)
        : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::SoloDrake::Tenebron)
    {
    }
};

class ShadronMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "shadron melee breath";

    ShadronMeleeBreathTrigger(PlayerbotAI* botAI)
        : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::SoloDrake::Shadron)
    {
    }
};

class VesperonMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "vesperon melee breath";

    VesperonMeleeBreathTrigger(PlayerbotAI* botAI)
        : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::SoloDrake::Vesperon)
    {
    }
};

#endif
