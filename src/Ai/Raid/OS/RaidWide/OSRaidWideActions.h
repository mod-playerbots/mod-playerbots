/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSRAIDWIDEACTIONS_H
#define _PLAYERBOT_OSRAIDWIDEACTIONS_H

#include "OSSeams.h"
#include "RaidOpener.h"

class OsOpenerStopSwingAction : public RaidOpenerStopSwingAction
{
public:
    static constexpr char const* Name = "os opener stop swing";

    OsOpenerStopSwingAction(PlayerbotAI* botAI) : RaidOpenerStopSwingAction(botAI, Name, ObsidianSanctum::OS_OPENER) {}
};

class OsOpenerRedirectAction : public RaidOpenerRedirectAction
{
public:
    static constexpr char const* Name = "os opener redirect";

    OsOpenerRedirectAction(PlayerbotAI* botAI) : RaidOpenerRedirectAction(botAI, Name, ObsidianSanctum::OS_OPENER) {}
};

#endif
