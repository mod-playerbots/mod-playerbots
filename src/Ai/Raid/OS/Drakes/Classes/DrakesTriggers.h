/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESTRIGGERS_H
#define _PLAYERBOT_DRAKESTRIGGERS_H

#include "DrakesFight.h"
#include "RaidRows.h"

class DrakeMeleeBreathTrigger : public ObsidianSanctum::RaidRowTrigger
{
public:
    DrakeMeleeBreathTrigger(PlayerbotAI* botAI, char const* name, OsDrakes::SoloDrake const& drake)
        : RaidRowTrigger(botAI, name, [&drake](Player* bot) { return OsDrakes::InDrakesFront(bot, drake); }) {}
};

class TenebronMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "tenebron melee breath";

    TenebronMeleeBreathTrigger(PlayerbotAI* botAI) : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::TENEBRON) {}
};

class ShadronMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "shadron melee breath";

    ShadronMeleeBreathTrigger(PlayerbotAI* botAI) : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::SHADRON) {}
};

class VesperonMeleeBreathTrigger : public DrakeMeleeBreathTrigger
{
public:
    static constexpr char const* Name = "vesperon melee breath";

    VesperonMeleeBreathTrigger(PlayerbotAI* botAI) : DrakeMeleeBreathTrigger(botAI, Name, OsDrakes::VESPERON) {}
};

#endif
