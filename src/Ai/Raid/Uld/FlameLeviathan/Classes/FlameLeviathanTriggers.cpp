/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanTriggers.h"

#include "GameObject.h"
#include "Object.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "EncounterHelpers.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include "FlameLeviathanBoarding.h"
#include "FlameLeviathanCommon.h"
#include "FlameLeviathanRam.h"
#include "FlameLeviathanVents.h"
#include "UldScripts.h"
#include "Vehicle.h"

using namespace UldFlameLeviathan;

namespace
{
constexpr uint32 RIDEABLE_VEHICLES[] = {NPC_VEHICLE_CHOPPER, NPC_SALVAGED_DEMOLISHER, NPC_SALVAGED_DEMOLISHER_TURRET,
                                        NPC_SALVAGED_SIEGE_ENGINE, NPC_SALVAGED_SIEGE_ENGINE_TURRET};
}

bool FlameLeviathanOnVehicleTrigger::IsActive()
{
    Unit* vehicleBase = bot->GetVehicleBase();
    Vehicle* vehicle = bot->GetVehicle();
    if (!vehicleBase || !vehicle)
        return false;

    uint32 entry = vehicleBase->GetEntry();
    for (uint32 rideable : RIDEABLE_VEHICLES)
        if (entry == rideable)
            return true;

    return false;
}

bool FlameLeviathanOnSeatTrigger::IsActive()
{
    return FlameLeviathanSeatOf(bot) == FlameLeviathanSeat::LeviathanSeat;
}

bool FlameLeviathanVehicleNearTrigger::IsActive() { return FlameLeviathanVehicleToBoard(botAI) != nullptr; }

bool FlameLeviathanFlameVentsTrigger::IsActive()
{
    return FlameLeviathanVentShotDue(botAI, bot);
}

bool FlameLeviathanDriveUrgentTrigger::IsActive()
{
    return FlameLeviathanDriveUrgent(botAI, bot);
}
