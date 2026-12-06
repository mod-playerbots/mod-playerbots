/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCommon.h"

#include <algorithm>
#include <cmath>

#include "AiObjectContext.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "Unit.h"
#include "Vehicle.h"

namespace UldFlameLeviathan
{
std::vector<Position> const ULDUAR_FL_ARENA_CORNERS = {
    Position(159.4f, 64.1f, 409.8f),
    Position(382.9f, 74.0f, 411.6f),
    Position(374.0f, -141.0f, 411.0f),
    Position(157.7f, -140.3f, 409.8f)
};

Unit* FlameLeviathanBoss(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    InstanceScript* instance = bot ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return botAI ? GetUldUnitByEntry(botAI, NPC_FLAME_LEVIATHAN) : nullptr;

    // Check the entry too, index 0 is some other boss in any instance that isn't Ulduar.
    Creature* boss = instance->GetCreature(ULD_BOSS_LEVIATHAN);
    return boss && boss->GetEntry() == NPC_FLAME_LEVIATHAN && boss->IsInWorld() && boss->IsAlive() ? boss : nullptr;
}

Player* FlameLeviathanSeatedPlayer(Unit* hull, int8 seat)
{
    Vehicle* kit = hull ? hull->GetVehicleKit() : nullptr;
    Unit* passenger = kit ? kit->GetPassenger(seat) : nullptr;
    return passenger ? passenger->ToPlayer() : nullptr;
}

bool FlameLeviathanEngaged(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return false;

    Unit* boss = FlameLeviathanBoss(botAI);
    if (!boss || boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        return false;

    if (boss->IsInCombat())
        return true;

    return bot->IsInCombat();
}

Unit* FlameLeviathanRiddenVehicle(Player* bot)
{
    Unit* base = bot ? bot->GetVehicleBase() : nullptr;
    if (!base || base->GetEntry() == NPC_FL_SEAT)
        return nullptr;

    if (Unit* parent = base->GetVehicleBase())
        return parent;

    return base;
}

bool FlameLeviathanIsDriver(Player* bot)
{
    Vehicle* vehicle = bot ? bot->GetVehicle() : nullptr;
    Unit* base = vehicle ? vehicle->GetBase() : nullptr;
    if (!base)
        return false;

    uint32 const entry = base->GetEntry();
    if (entry != NPC_SALVAGED_SIEGE_ENGINE && entry != NPC_VEHICLE_CHOPPER && entry != NPC_SALVAGED_DEMOLISHER)
        return false;

    VehicleSeatEntry const* seat = vehicle->GetSeatForPassenger(bot);
    return seat && seat->CanControl();
}

FlameLeviathanSeat FlameLeviathanSeatOf(Player* member)
{
    if (!member || !member->IsAlive())
        return FlameLeviathanSeat::None;

    Vehicle* vehicle = member->GetVehicle();
    if (!vehicle)
        return FlameLeviathanSeat::OnFoot;

    Unit* base = vehicle->GetBase();
    if (!base)
        return FlameLeviathanSeat::None;

    int8 const seat = member->GetTransSeat();
    switch (base->GetEntry())
    {
        case NPC_SALVAGED_SIEGE_ENGINE:
            return seat == 0 ? FlameLeviathanSeat::SiegeDriver : FlameLeviathanSeat::None;
        case NPC_SALVAGED_SIEGE_ENGINE_TURRET:
            return FlameLeviathanSeat::SiegeGunner;
        case NPC_SALVAGED_DEMOLISHER:
            if (seat == 0)
                return FlameLeviathanSeat::DemolisherDriver;
            return seat == ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT ? FlameLeviathanSeat::Catapult : FlameLeviathanSeat::None;
        case NPC_SALVAGED_DEMOLISHER_TURRET:
            return FlameLeviathanSeat::DemolisherGunner;
        case NPC_VEHICLE_CHOPPER:
            if (seat == 0)
                return FlameLeviathanSeat::ChopperDriver;
            return seat == ULDUAR_FL_CHOPPER_REAR_SEAT ? FlameLeviathanSeat::ChopperPassenger
                                                       : FlameLeviathanSeat::None;
        case NPC_FL_SEAT:
            return FlameLeviathanSeat::LeviathanSeat;
        default:
            return FlameLeviathanSeat::None;
    }
}

bool FlameLeviathanIsPursued(Player* bot)
{
    Unit* base = bot ? bot->GetVehicleBase() : nullptr;
    if (!base)
        return false;

    if (base->HasAura(SPELL_FL_PURSUED))
        return true;

    Unit* parent = base->GetVehicleBase();
    return parent && parent->HasAura(SPELL_FL_PURSUED);
}

bool FlameLeviathanIsVentChanneling(Unit* boss)
{
    if (!boss)
        return false;

    Spell* channel = boss->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->m_spellInfo && channel->m_spellInfo->Id == SPELL_FL_FLAME_VENTS;
}

bool FlameLeviathanInConeRange(Unit* caster, Unit* target, float radius)
{
    return caster && target && caster->GetExactDist(target) <= radius + target->GetObjectSize();
}

bool FlameLeviathanInCone(Unit* vehicleBase, Unit* target, float halfAngle, float radius)
{
    return vehicleBase && target && FlameLeviathanInConeRange(vehicleBase, target, radius) &&
           vehicleBase->HasInArc(halfAngle * 2.0f, target);
}

bool FlameLeviathanFaceForCone(Unit* vehicleBase, Unit* target, float halfAngle, float radius)
{
    if (!vehicleBase || !target)
        return false;

    if (!FlameLeviathanInConeRange(vehicleBase, target, radius))
        return false;

    if (vehicleBase->HasInArc(halfAngle * 2.0f, target))
        return true;

    vehicleBase->SetFacingToObject(target);
    return false;
}

bool FlameLeviathanCrewUsable(Player* member)
{
    if (!member || !member->IsAlive())
        return false;

    Unit* base = FlameLeviathanRiddenVehicle(member);
    return base && !base->HasUnitState(UNIT_STATE_NOT_MOVE) && !member->HasUnitState(UNIT_STATE_STUNNED);
}

bool FlameLeviathanCanRide(Player* member)
{
    return member && PlayerbotAI::IsRangedDps(member, true) && member->getClass() != CLASS_HUNTER;
}

Position FlameLeviathanArenaCentre()
{
    float centreX = 0.0f;
    float centreY = 0.0f;
    for (Position const& each : ULDUAR_FL_ARENA_CORNERS)
    {
        centreX += each.GetPositionX();
        centreY += each.GetPositionY();
    }

    float const count = static_cast<float>(ULDUAR_FL_ARENA_CORNERS.size());
    return Position(centreX / count, centreY / count, ULDUAR_FL_ARENA_CORNERS.front().GetPositionZ());
}

Position FlameLeviathanCornerPostPoint(uint8 index)
{
    Position const& corner = ULDUAR_FL_ARENA_CORNERS[index % ULDUAR_FL_ARENA_CORNERS.size()];
    Position const centre = FlameLeviathanArenaCentre();

    float dx = centre.GetPositionX() - corner.GetPositionX();
    float dy = centre.GetPositionY() - corner.GetPositionY();
    float const len = std::sqrt(dx * dx + dy * dy);
    if (len > 0.0f)
    {
        dx /= len;
        dy /= len;
    }

    return Position(corner.GetPositionX() + dx * ULDUAR_FL_CORNER_STANDOFF,
                    corner.GetPositionY() + dy * ULDUAR_FL_CORNER_STANDOFF, corner.GetPositionZ());
}

float FlameLeviathanDemolisherStandDist(Unit* boss)
{
    return std::min(ULDUAR_FL_DEMOLISHER_BAND,
                    ULDUAR_FL_HURL_BOULDER_MAX_RANGE - boss->GetCombatReach() - 2.0f * ULDUAR_FL_ARRIVE_TOLERANCE);
}

bool FlameLeviathanInArena(Position const& pos, float margin)
{
    float minX = ULDUAR_FL_ARENA_CORNERS[0].GetPositionX();
    float maxX = minX;
    float minY = ULDUAR_FL_ARENA_CORNERS[0].GetPositionY();
    float maxY = minY;

    for (Position const& corner : ULDUAR_FL_ARENA_CORNERS)
    {
        minX = std::min(minX, corner.GetPositionX());
        maxX = std::max(maxX, corner.GetPositionX());
        minY = std::min(minY, corner.GetPositionY());
        maxY = std::max(maxY, corner.GetPositionY());
    }

    return pos.GetPositionX() >= minX - margin && pos.GetPositionX() <= maxX + margin &&
           pos.GetPositionY() >= minY - margin && pos.GetPositionY() <= maxY + margin;
}

bool FlameLeviathanShutdown(Unit* boss) { return boss && boss->HasAura(SPELL_FL_SYSTEMS_SHUTDOWN); }

Player* FlameLeviathanCatapultPassenger(Unit* demolisher)
{
    return demolisher && demolisher->GetEntry() == NPC_SALVAGED_DEMOLISHER
               ? FlameLeviathanSeatedPlayer(demolisher, ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT)
               : nullptr;
}

Player* FlameLeviathanChopperPassenger(Unit* chopper)
{
    return chopper && chopper->GetEntry() == NPC_VEHICLE_CHOPPER
               ? FlameLeviathanSeatedPlayer(chopper, ULDUAR_FL_CHOPPER_REAR_SEAT)
               : nullptr;
}

bool FlameLeviathanGunnerless(Unit* demolisher)
{
    if (!demolisher || !demolisher->IsAlive() || demolisher->GetEntry() != NPC_SALVAGED_DEMOLISHER)
        return false;

    Vehicle* kit = demolisher->GetVehicleKit();
    if (!kit || !kit->GetPassenger(0) || kit->GetPassenger(ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT))
        return false;

    Unit* seat = kit->GetPassenger(ULDUAR_FL_DEMOLISHER_GUNNER_SEAT);
    Vehicle* seatKit = seat ? seat->GetVehicleKit() : nullptr;
    return seatKit && !seatKit->GetPassenger(0);
}

GuidVector const& FlameLeviathanSight::NearestNpcs()
{
    if (!_nearestNpcs)
        _nearestNpcs = _botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get();

    return *_nearestNpcs;
}

GuidVector const& FlameLeviathanSight::PossibleTargets()
{
    if (!_possibleTargets)
        _possibleTargets = _botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets")->Get();

    return *_possibleTargets;
}
}
