/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTRIGGERS_H
#define _PLAYERBOT_SARTHARIONTRIGGERS_H

#include "RaidRows.h"
#include "SartharionStands.h"

class SartharionMeleePositioningTrigger : public ObsidianSanctum::RaidRowTrigger
{
public:
    static constexpr char const* Name = "sartharion melee positioning";

    SartharionMeleePositioningTrigger(PlayerbotAI* botAI) : RaidRowTrigger(botAI, Name, &OsSartharion::MeleeRearDue) {}
};

#endif
