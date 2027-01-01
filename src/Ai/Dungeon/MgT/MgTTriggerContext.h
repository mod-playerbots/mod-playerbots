/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MGTTRIGGERCONTEXT_H
#define PLAYERBOTS_MGTTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "MgTTriggers.h"

class TbcDungeonMagistersTerraceTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonMagistersTerraceTriggerContext()
    {
        Register<MgTCrystalActiveTrigger>("mgt crystal active");
        Register<MgTOutOfRoomTrigger>("mgt out of room");
        Register<MgTInDampeningFieldTrigger>("mgt in dampening field");
        Register<MgTMageGuardAtRangeTrigger>("mgt mage guard at range");
        Register<MgTArcaneNovaRangeTrigger>("mgt arcane nova range");
        Register<MgTPriorityInterruptTrigger>("mgt priority interrupt");
        Register<MgTFocusTargetTrigger>("mgt focus target");
        Register<MgTEnragedWretchedTrigger>("mgt enraged wretched");
        Register<MgTDelrissaInterruptTrigger>("mgt delrissa interrupt");
        Register<MgTDelrissaFocusTargetTrigger>("mgt delrissa focus target");
        Register<MgTDelrissaTremorTotemTrigger>("mgt delrissa tremor totem");
        Register<MgTFlameStrikeTrigger>("mgt flame strike");
        Register<MgTPhoenixBurnTrigger>("mgt phoenix burn");
        Register<MgTKaelFocusTargetTrigger>("mgt kael focus target");
        Register<MgTKaelInterruptTrigger>("mgt kael interrupt");
        Register<MgTGravityLapseTrigger>("mgt gravity lapse");
    }
};

#endif
