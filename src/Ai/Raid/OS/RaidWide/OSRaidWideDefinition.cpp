/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSDefinitions.h"

#include "OSRaidWideActions.h"
#include "OSRaidWideMultipliers.h"
#include "OSRaidWideTriggers.h"
#include "OSSeams.h"
#include "PlayerbotAI.h"
#include "Strategy.h"

namespace Family = RaidEncounterRules::Family;

namespace
{
void DefineRaidWide(EncounterBuilder& e)
{
    e.Node<OsOpenerSwingTrigger, OsOpenerStopSwingAction>(ACTION_RAID + 2.5f);
    e.Node<OsOpenerRedirectTrigger, OsOpenerRedirectAction>(ACTION_RAID + 0.5f);

    e.Multiplier<OsOpenerHoldMultiplier>(Family::Spell | Family::Attack);
}
}

EncounterDefinition const& OsRaidWideDefinition()
{
    static EncounterDefinition const definition(ObsidianSanctum::OS_BOSS_NONE, ObsidianSanctum::OsRaidWideGate,
                                                &DefineRaidWide);
    return definition;
}
