/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RSTRIGGERCONTEXT_H
#define PLAYERBOTS_RSTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "RSTriggers.h"

class RaidRsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidRsTriggerContext()
    {
        Register<RsBaltharusBrandTrigger>("rs baltharus brand");
        Register<RsBaltharusTankPositionTrigger>("rs baltharus tank position");
        Register<RsBaltharusAvoidFrontTrigger>("rs baltharus avoid front");
        Register<RsBaltharusHealerPositionTrigger>("rs baltharus healer position");
        Register<RsSavianaConflagrationTrigger>("rs saviana conflagration");
        Register<RsSavianaAvoidFrontTrigger>("rs saviana avoid front");
        Register<RsSavianaTankPositionTrigger>("rs saviana tank position");
        Register<RsSavianaMeleeSpreadTrigger>("rs saviana melee spread");
        Register<RsZarithrianAddsTrigger>("rs zarithrian adds");
        Register<RsZarithrianTankTrigger>("rs zarithrian tank");
        Register<RsHalionTankPositionTrigger>("rs halion tank position");
        Register<RsHalionAvoidConesTrigger>("rs halion avoid cones");
        Register<RsHalionCombustionTrigger>("rs halion combustion");
        Register<RsHalionMeteorTrigger>("rs halion meteor");
        Register<RsHalionAddsTrigger>("rs halion adds");
        Register<RsHalionAddTankTrigger>("rs halion add tank");
        Register<RsHalionStartPositionTrigger>("rs halion start position");
        Register<RsHalionEnterPortalTrigger>("rs halion enter portal");
        Register<RsHalionP2TankPositionTrigger>("rs halion p2 tank position");
        Register<RsHalionP2AvoidConesTrigger>("rs halion p2 avoid cones");
        Register<RsHalionConsumptionTrigger>("rs halion consumption");
        Register<RsHalionCutterTrigger>("rs halion cutter");
        Register<RsHalionHealConsumptionTrigger>("rs halion heal consumption");
        Register<RsTrashAddsTrigger>("rs trash adds");
        Register<RsTrashMainTankTrigger>("rs trash main tank");
        Register<RsTrashAssistTankTrigger>("rs trash assist tank");
        Register<RsTrashRangedTrigger>("rs trash ranged");
        Register<RsTrashMeleeFlankTrigger>("rs trash melee flank");
    }
};

#endif
