/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldDefinitions.h"

#include "InstanceScript.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Strategy.h"
#include "FlameLeviathanActions.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "FlameLeviathanCommon.h"
#include "FlameLeviathanState.h"
#include "UldScripts.h"
#include "FlameLeviathanTriggers.h"

using namespace UldFlameLeviathan;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool RidingRaidVehicle(Player* bot)
{
    Unit* vehicleBase = bot->GetVehicleBase();
    if (!vehicleBase)
        return false;

    switch (vehicleBase->GetEntry())
    {
        case NPC_SALVAGED_SIEGE_ENGINE:
        case NPC_SALVAGED_SIEGE_ENGINE_TURRET:
        case NPC_SALVAGED_DEMOLISHER:
        case NPC_SALVAGED_DEMOLISHER_TURRET:
        case NPC_VEHICLE_CHOPPER:
            return true;
        default:
            return false;
    }
}

bool FlameLeviathanRiding(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return bot->GetMapId() == ULDUAR_MAP_ID && RidingRaidVehicle(bot) && FlameLeviathanEngaged(botAI);
}

bool FlameLeviathanRidingSeat(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return bot->GetMapId() == ULDUAR_MAP_ID && FlameLeviathanSeatOf(bot) == FlameLeviathanSeat::LeviathanSeat;
}

bool FlameLeviathanGateLive(PlayerbotAI* botAI, uint32 encounterId)
{
    InstanceScript* instance = botAI ? botAI->GetBot()->GetInstanceScript() : nullptr;
    return instance && encounterId < instance->GetEncounterCount() && instance->GetBossState(encounterId) == SPECIAL;
}

constexpr EncounterGate FlameLeviathanGate{&FlameLeviathanGateLive, &FlameLeviathanGateLive,
                                           &BossStateGateBetweenPulls};

bool InUlduar(PlayerbotAI* botAI) { return botAI->GetBot()->GetMapId() == ULDUAR_MAP_ID; }

void DefineFlameLeviathanItems(EncounterBuilder& e)
{
    e.Node<FlameLeviathanFlameVentsTrigger, FlameLeviathanInterruptVentsAction>(ACTION_RAID + 4);

    e.Node<FlameLeviathanDriveUrgentTrigger, FlameLeviathanDriveAction>(ACTION_RAID + 3);

    e.Node<FlameLeviathanVehicleNearTrigger, FlameLeviathanEnterVehicleAction>(ACTION_RAID + 2);
    e.Node<FlameLeviathanOnVehicleTrigger, FlameLeviathanVehicleAction>(ACTION_RAID + 1);
    e.Node<FlameLeviathanOnVehicleTrigger, FlameLeviathanDriveAction>(ACTION_RAID + 0.5f);
    e.Node<FlameLeviathanOnSeatTrigger, FlameLeviathanSeatAction>(ACTION_RAID + 1);

    e.Exclusive("flame leviathan vehicle movement", Role::Any, FlameLeviathanRiding, 0,
                {FlameLeviathanDriveAction::Name, FlameLeviathanEnterVehicleAction::Name, "leave vehicle"});
    e.Exclusive("flame leviathan seat rider", Role::Any, FlameLeviathanRidingSeat, 0,
                {FlameLeviathanSeatAction::Name});
    e.Block("flame leviathan seat hold", Role::Any, FlameLeviathanRidingSeat,
            Family::Blink | Family::Disengage | Family::Charge, {"frost nova"});

    e.Tick(FlameLeviathanTick);
}

// all of it between pulls too: he is attackable and fought from vehicles before his engage sets SPECIAL
void DefineFlameLeviathan(EncounterBuilder& e) { e.BetweenPulls(&InUlduar, &DefineFlameLeviathanItems); }
}

EncounterDefinition const& UldFlameLeviathanDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_LEVIATHAN, FlameLeviathanGate, &DefineFlameLeviathan);
    return definition;
}
