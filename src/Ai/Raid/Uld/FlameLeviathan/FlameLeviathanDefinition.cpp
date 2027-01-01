/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanBoarding.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanDrive.h"
#include "FlameLeviathanState.h"
#include "FlameLeviathanVents.h"
#include "FlameLeviathanWeapons.h"
#include "InstanceScript.h"
#include "Strategy.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"

using namespace UldFlameLeviathan;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool InUlduar(Player* bot) { return bot->GetMapId() == ULDUAR_MAP_ID; }

bool OnVehicle(Player* bot)
{
    Unit* base = bot->GetVehicleBase();
    switch (base ? base->GetEntry() : 0)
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

bool RidingIntoFight(Player* bot) { return OnVehicle(bot) && Engaged(bot); }
bool OnSeat(Player* bot) { return SeatOf(bot) == Seat::LeviathanSeat; }
bool OnSeatInUlduar(Player* bot) { return InUlduar(bot) && OnSeat(bot); }

bool FlameLeviathanGateLive(PlayerbotAI* botAI, uint32 encounterId)
{
    InstanceScript* instance = botAI ? botAI->GetBot()->GetInstanceScript() : nullptr;
    return instance && encounterId < instance->GetEncounterCount() && instance->GetBossState(encounterId) == SPECIAL;
}

constexpr EncounterGate FlameLeviathanGate{&FlameLeviathanGateLive, &FlameLeviathanGateLive,
                                           &BossStateGateBetweenPulls};

// all of it between pulls too: he is attackable and fought from vehicles before his engage sets SPECIAL
void DefineFlameLeviathan(EncounterBuilder& builder)
{
    builder.BetweenPulls(
        Rule<&InUlduar>,
        [](EncounterBuilder& e)
        {
            RaidRowBuilder rows(e);
            rows.Node("flame leviathan flame vents", When(&VentShotDue), "flame leviathan interrupt vents",
                      Do(&ShockVents), ACTION_RAID + 4);
            rows.Node("flame leviathan drive urgent", When(&DriveUrgent), "flame leviathan drive",
                      Walk(&DriveVehicle), ACTION_RAID + 3);
            rows.Node("flame leviathan vehicle near", When(&VehicleToBoard), "flame leviathan enter vehicle",
                      Walk(&BoardVehicle), ACTION_RAID + 2);
            rows.Node("flame leviathan on vehicle", When(&OnVehicle), "flame leviathan vehicle", Do(&UseVehicle),
                      ACTION_RAID + 1);
            rows.Node("flame leviathan on vehicle", When(&OnVehicle), "flame leviathan drive", Walk(&DriveVehicle),
                      ACTION_RAID + 0.5f);
            rows.Node("flame leviathan on seat", When(&OnSeat), "flame leviathan seat", Tank(&FightTurrets),
                      ACTION_RAID + 1);

            e.Exclusive("flame leviathan vehicle movement", Role::Any, Rule<&RidingIntoFight>, 0,
                        {"flame leviathan drive", "flame leviathan enter vehicle", "leave vehicle"});
            e.Exclusive("flame leviathan seat rider", Role::Any, Rule<&OnSeatInUlduar>, 0, {"flame leviathan seat"});
            e.Block("flame leviathan seat hold", Role::Any, Rule<&OnSeatInUlduar>,
                    Family::Blink | Family::Disengage | Family::Charge, {"frost nova"});

            e.Tick(TickFlameLeviathan);
        });
}
}

EncounterDefinition const& UldFlameLeviathanDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_LEVIATHAN, FlameLeviathanGate, &DefineFlameLeviathan);
    return definition;
}
