/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAMPACTIONCONTEXT_H
#define PLAYERBOTS_RAMPACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "RampActions.h"

class TbcDungeonHellfireRampartsActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonHellfireRampartsActionContext()
    {
        // Watchkeeper Gargolmar
        Register<GargolmarMarkHellfireWatchersAction>("gargolmar mark hellfire watchers");

        // Omor the Unscarred
        Register<OmorRangedSpreadAction>("omor ranged spread");
        Register<OmorTreacheryAuraFleeFromPlayersAction>("omor treachery aura flee from players");
        Register<OmorTreacheryAuraFleeFromTankAction>("omor treachery aura flee from tank");
        Register<OmorMarkFiendishHoundAction>("omor mark fiendish hound");

        // Vazruden & Nazan
        Register<VazrudenTankPositionBossAction>("vazruden tank position boss");
        Register<VazrudenMarkBossAction>("vazruden mark boss");
        Register<NazanSetTremorTotemAction>("nazan set tremor totem");
        Register<NazanSetFireResistanceTotemAction>("nazan set fire resistance totem");
        Register<NazanSetFireResistanceAuraAction>("nazan set fire resistance aura");
    }
};

#endif
