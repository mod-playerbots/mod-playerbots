/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSRAIDWIDEMULTIPLIERS_H
#define _PLAYERBOT_OSRAIDWIDEMULTIPLIERS_H

#include "OSSeams.h"
#include "RaidOpener.h"

class OsOpenerHoldMultiplier : public RaidOpenerHoldMultiplier
{
public:
    OsOpenerHoldMultiplier(PlayerbotAI* botAI)
        : RaidOpenerHoldMultiplier(botAI, "os opener hold", ObsidianSanctum::OS_OPENER) {}
    float GetValue(Action* action) override;
};

#endif
