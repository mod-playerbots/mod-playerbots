/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MGTACTIONCONTEXT_H
#define PLAYERBOTS_MGTACTIONCONTEXT_H

#include "MgTActions.h"
#include "NamedObjectContext.h"

class TbcDungeonMagistersTerraceActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonMagistersTerraceActionContext()
    {
        Register<MgTKillCrystalAction>("mgt kill crystal");
        Register<MgTReturnToRoomAction>("mgt return to room");
        Register<MgTLeaveDampeningFieldAction>("mgt leave dampening field");
        Register<MgTCloseOnMageGuardAction>("mgt close on mage guard");
        Register<MgTClearArcaneNovaAction>("mgt clear arcane nova");
        Register<MgTPriorityInterruptAction>("mgt priority interrupt");
        Register<MgTFocusTargetAction>("mgt focus target");
        Register<MgTTauntEnragedWretchedAction>("mgt taunt enraged wretched");
        Register<MgTDelrissaInterruptAction>("mgt delrissa interrupt");
        Register<MgTDelrissaFocusTargetAction>("mgt delrissa focus target");
        Register<MgTDelrissaTremorTotemAction>("mgt delrissa tremor totem");
        Register<MgTLeaveFlameStrikeAction>("mgt leave flame strike");
        Register<MgTLeavePhoenixBurnAction>("mgt leave phoenix burn");
        Register<MgTKaelFocusTargetAction>("mgt kael focus target");
        Register<MgTKaelInterruptAction>("mgt kael interrupt");
        Register<MgTTakeLapseSpotAction>("mgt take lapse spot");
    }
};

#endif
