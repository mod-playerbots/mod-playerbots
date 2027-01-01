/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RSACTIONCONTEXT_H
#define PLAYERBOTS_RSACTIONCONTEXT_H

#include "Action.h"
#include "NamedObjectContext.h"
#include "RSActions.h"

class RaidRsActionContext : public NamedObjectContext<Action>
{
public:
    RaidRsActionContext()
    {
        Register<RsBaltharusBrandAction>("rs baltharus brand");
        Register<RsBaltharusTankPositionAction>("rs baltharus tank position");
        Register<RsBaltharusAvoidFrontAction>("rs baltharus avoid front");
        Register<RsBaltharusHealerPositionAction>("rs baltharus healer position");
        Register<RsSavianaConflagrationAction>("rs saviana conflagration");
        Register<RsSavianaAvoidFrontAction>("rs saviana avoid front");
        Register<RsSavianaTankPositionAction>("rs saviana tank position");
        Register<RsSavianaMeleeSpreadAction>("rs saviana melee spread");
        Register<RsZarithrianAddsAction>("rs zarithrian adds");
        Register<RsZarithrianTankAction>("rs zarithrian tank");
        Register<RsHalionTankPositionAction>("rs halion tank position");
        Register<RsHalionAvoidConesAction>("rs halion avoid cones");
        Register<RsHalionCombustionAction>("rs halion combustion");
        Register<RsHalionMeteorAction>("rs halion meteor");
        Register<RsHalionAddsAction>("rs halion adds");
        Register<RsHalionAddTankAction>("rs halion add tank");
        Register<RsHalionStartPositionAction>("rs halion start position");
        Register<RsHalionEnterPortalAction>("rs halion enter portal");
        Register<RsHalionP2TankPositionAction>("rs halion p2 tank position");
        Register<RsHalionP2AvoidConesAction>("rs halion p2 avoid cones");
        Register<RsHalionConsumptionAction>("rs halion consumption");
        Register<RsHalionCutterAction>("rs halion cutter");
        Register<RsHalionHealConsumptionAction>("rs halion heal consumption");
        Register<RsTrashAddsAction>("rs trash adds");
        Register<RsTrashMainTankAction>("rs trash main tank");
        Register<RsTrashAssistTankAction>("rs trash assist tank");
        Register<RsTrashRangedAction>("rs trash ranged");
    }
};

#endif
