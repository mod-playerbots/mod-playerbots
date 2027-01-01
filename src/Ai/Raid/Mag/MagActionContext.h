/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MAGACTIONCONTEXT_H
#define PLAYERBOTS_MAGACTIONCONTEXT_H

#include "MagActions.h"
#include "NamedObjectContext.h"

class RaidMagtheridonActionContext : public NamedObjectContext<Action>
{
public:
    RaidMagtheridonActionContext()
    {
        Register<MagtheridonResetEncounterStatesAction>("magtheridon reset encounter states");
        Register<MagtheridonMainTankAttackFirstThreeChannelersAction>(
            "magtheridon main tank attack first three channelers");
        Register<MagtheridonAssistTanksAttackLastTwoChannelersAction>(
            "magtheridon assist tanks attack last two channelers");
        Register<MagtheridonMisdirectChannelersToMainTankAction>(
            "magtheridon misdirect channelers to main tank");
        Register<MagtheridonAttackAndMarkChannelersAction>(
            "magtheridon attack and mark channelers");
        Register<MagtheridonSelectTargetForHoldAction>("magtheridon select target for hold");
        Register<MagtheridonWarlockCcBurningAbyssalAction>(
            "magtheridon warlock cc burning abyssal");
        Register<MagtheridonCommandPetTargetAction>("magtheridon command pet target");
        Register<MagtheridonMainTankPositionBossAction>("magtheridon main tank position boss");
        Register<MagtheridonSpreadRangedAction>("magtheridon spread ranged");
        Register<MagtheridonMoveOutOfDebrisAction>("magtheridon move out of debris");
        Register<MagtheridonUseManticronCubeAction>("magtheridon use manticron cube");
        Register<MagtheridonUpdateTimersAndAssignmentsAction>(
            "magtheridon update timers and assignments");
    }
};

#endif
