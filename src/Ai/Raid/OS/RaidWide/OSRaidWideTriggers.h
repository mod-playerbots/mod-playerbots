/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSRAIDWIDETRIGGERS_H
#define _PLAYERBOT_OSRAIDWIDETRIGGERS_H

#include "OSSeams.h"
#include "RaidOpener.h"

class OsOpenerSwingTrigger : public RaidOpenerSwingTrigger
{
public:
    static constexpr char const* Name = "os opener swing";

    OsOpenerSwingTrigger(PlayerbotAI* botAI) : RaidOpenerSwingTrigger(botAI, Name, ObsidianSanctum::OS_OPENER) {}
    bool IsActive() override;
};

class OsOpenerRedirectTrigger : public RaidOpenerRedirectTrigger
{
public:
    static constexpr char const* Name = "os opener redirect";

    OsOpenerRedirectTrigger(PlayerbotAI* botAI) : RaidOpenerRedirectTrigger(botAI, Name, ObsidianSanctum::OS_OPENER) {}
    bool IsActive() override;
};

#endif
