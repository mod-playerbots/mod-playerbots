/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCommon.h"
#include "AttackersValue.h"
#include "CharmInfo.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"
#include "Vehicle.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>

namespace UldFlameLeviathan
{
namespace
{
struct Sight
{
    std::optional<GuidVector> npcs;
    std::optional<GuidVector> targets;
    std::optional<GuidVector> hazards;
    std::optional<GuidVector> adds;
};

constexpr float ARENA_LIST_RADIUS = 290.0f;
constexpr float ARENA_LIST_SLACK = 20.0f;

RaidTickViews<Sight> tickSights;

Sight& SightOf(Player* bot)
{
    return tickSights.Of(bot, [](Player*) { return Sight(); });
}

std::vector<Creature*> ListedInArena(Player* bot, std::vector<uint32> const& entries)
{
    static RaidCreatureList arena(ArenaCentre(), ARENA_LIST_RADIUS,
                                  {NPC_FL_THORIM_HAMMER_TARGET, NPC_FL_MIMIRONS_INFERNO_TARGET,
                                   NPC_FL_MIMIRONS_INFERNO, NPC_FL_HODIRS_FURY_TARGET, NPC_FL_PYRITE_CONTAINER,
                                   NPC_FL_MECHANOLIFT, NPC_FL_WRITHING_LASHER, NPC_FL_WARD_OF_LIFE});
    return arena.All(bot, entries);
}

template <class Keep>
GuidVector Sighted(Player* bot, std::vector<uint32> const& entries, Keep const& keep)
{
    GuidVector sighted;
    for (Creature* creature : InSightRange(bot, entries))
        if (keep(creature) && bot->IsWithinLOSInMap(creature))
            sighted.push_back(creature->GetGUID());

    return sighted;
}
}

std::vector<Position> const ULDUAR_FL_ARENA_CORNERS = {
    Position(159.4f, 64.1f, 409.8f),
    Position(382.9f, 74.0f, 411.6f),
    Position(374.0f, -141.0f, 411.0f),
    Position(157.7f, -140.3f, 409.8f)
};

bool Has(std::vector<ObjectGuid> const& guids, ObjectGuid guid)
{
    return std::ranges::find(guids, guid) != guids.end();
}

GuidVector GuidsFrom(Player* bot, char const* value)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<GuidVector>(value)->Get();
}

GuidVector const& NearestNpcs(Player* bot)
{
    return Once(SightOf(bot).npcs, [bot] { return GuidsFrom(bot, "nearest npcs"); });
}

GuidVector const& PossibleTargets(Player* bot)
{
    return Once(SightOf(bot).targets, [bot] { return GuidsFrom(bot, "possible targets"); });
}

bool SeesOnlyArena(Player* bot)
{
    return bot->GetExactDist2d(ArenaCentre()) + sPlayerbotAIConfig.SightDistance + ARENA_LIST_SLACK <=
           ARENA_LIST_RADIUS;
}

GuidVector const& HazardsInSight(Player* bot)
{
    if (!SeesOnlyArena(bot))
        return NearestNpcs(bot);

    return Once(SightOf(bot).hazards,
                [bot]
                {
                    return Sighted(bot,
                                   {NPC_FL_THORIM_HAMMER_TARGET, NPC_FL_MIMIRONS_INFERNO_TARGET,
                                    NPC_FL_MIMIRONS_INFERNO, NPC_FL_HODIRS_FURY_TARGET},
                                   [](Creature*) { return true; });
                });
}

GuidVector const& AddsInSight(Player* bot)
{
    if (!SeesOnlyArena(bot))
        return PossibleTargets(bot);

    return Once(SightOf(bot).adds,
                [bot]
                {
                    return Sighted(bot, {NPC_FL_WRITHING_LASHER, NPC_FL_WARD_OF_LIFE},
                                   [bot](Creature* add) { return AttackersValue::IsPossibleTarget(add, bot); });
                });
}

void ForgetView(Player* bot) { tickSights.Forget(bot); }

std::vector<Creature*> InSightRange(Player* bot, std::vector<uint32> const& entries)
{
    std::vector<Creature*> inRange = ListedInArena(bot, entries);
    std::erase_if(inRange, [bot](Creature* creature)
                  { return !bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.SightDistance); });
    return inRange;
}

std::vector<Creature*> ArenaCreatures(Player* bot, std::vector<uint32> const& entries)
{
    std::vector<Creature*> creatures = ListedInArena(bot, entries);
    std::erase_if(creatures, [centre = ArenaCentre()](Creature* creature)
                  { return creature->GetExactDist2d(centre) > ULDUAR_FL_ARENA_SCAN; });
    return creatures;
}

std::vector<Unit*> Listed(Player* bot, GuidVector const& guids, std::initializer_list<uint32> entries)
{
    auto const wanted = [entries](uint32 entry) { return std::ranges::find(entries, entry) != entries.end(); };
    std::vector<Unit*> units;
    for (ObjectGuid const& guid : guids)
        if (Unit* unit = wanted(guid.GetEntry()) ? AiOf(bot)->GetUnit(guid) : nullptr; unit && wanted(unit->GetEntry()))
            units.push_back(unit);

    return units;
}

Position SpotAt(Position const& from, float bearing, float yards)
{
    return Position(from.GetPositionX() + std::cos(bearing) * yards, from.GetPositionY() + std::sin(bearing) * yards,
                    from.GetPositionZ());
}

Position Toward(Position const& from, Position const& to, float yards)
{
    return SpotAt(from, from.GetAngle(&to), yards);
}

float TurnBetween(float bearing, float reference)
{
    float const turn = Position::NormalizeOrientation(bearing - reference);
    return turn > float(M_PI) ? 2.0f * float(M_PI) - turn : turn;
}

Position ArenaCentre()
{
    float x = 0.0f;
    float y = 0.0f;
    for (Position const& corner : ULDUAR_FL_ARENA_CORNERS)
    {
        x += corner.GetPositionX();
        y += corner.GetPositionY();
    }

    float const count = static_cast<float>(ULDUAR_FL_ARENA_CORNERS.size());
    return Position(x / count, y / count, ULDUAR_FL_ARENA_CORNERS.front().GetPositionZ());
}

Position CornerPostPoint(uint8 corner)
{
    return Toward(ULDUAR_FL_ARENA_CORNERS[corner], ArenaCentre(), ULDUAR_FL_CORNER_STANDOFF);
}

bool InArena(Position const& pos, float margin)
{
    auto const within = [&](float (Position::*along)() const)
    {
        auto const [low, high] = std::ranges::minmax(ULDUAR_FL_ARENA_CORNERS, {}, along);
        return (pos.*along)() >= (low.*along)() - margin && (pos.*along)() <= (high.*along)() + margin;
    };
    return within(&Position::GetPositionX) && within(&Position::GetPositionY);
}

Unit* Boss(Player* bot)
{
    InstanceScript* instance = bot->GetInstanceScript();
    Creature* boss = instance ? instance->GetCreature(ULD_BOSS_LEVIATHAN) : nullptr;
    // Check the entry too, index 0 is some other boss in any instance that isn't Ulduar.
    return boss && boss->GetEntry() == NPC_FLAME_LEVIATHAN && boss->IsInWorld() && boss->IsAlive() ? boss : nullptr;
}

bool Engaged(Player* bot)
{
    Unit* boss = bot->GetMapId() == ULDUAR_MAP_ID ? Boss(bot) : nullptr;
    return boss && !boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) && (boss->IsInCombat() || bot->IsInCombat());
}

bool IsShutdown(Unit* boss) { return boss && boss->HasAura(SPELL_FL_SYSTEMS_SHUTDOWN); }

bool IsVentChanneling(Unit* boss)
{
    Spell* channel = boss ? boss->GetCurrentSpell(CURRENT_CHANNELED_SPELL) : nullptr;
    return channel && channel->m_spellInfo && channel->m_spellInfo->Id == SPELL_FL_FLAME_VENTS;
}

Unit* PassengerOf(Unit* hull, int8 seat)
{
    Vehicle* kit = hull ? hull->GetVehicleKit() : nullptr;
    return kit ? kit->GetPassenger(seat) : nullptr;
}

Player* PlayerIn(Unit* hull, int8 seat)
{
    Unit* passenger = PassengerOf(hull, seat);
    return passenger ? passenger->ToPlayer() : nullptr;
}

Unit* GunOf(Unit* demolisher)
{
    Unit* gun = PassengerOf(demolisher, ULDUAR_FL_DEMOLISHER_GUNNER_SEAT);
    return gun && gun->GetVehicleKit() ? gun : nullptr;
}

Unit* GunHolder(Unit* demolisher)
{
    Unit* gunner = PassengerOf(GunOf(demolisher), 0);
    return gunner || demolisher->GetMap()->Is25ManRaid() ? gunner
                                                         : PassengerOf(demolisher, ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT);
}

Player* CatapultPassenger(Unit* demolisher)
{
    return demolisher && demolisher->GetEntry() == NPC_SALVAGED_DEMOLISHER
               ? PlayerIn(demolisher, ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT)
               : nullptr;
}

Player* ChopperPassenger(Unit* chopper)
{
    return chopper && chopper->GetEntry() == NPC_VEHICLE_CHOPPER ? PlayerIn(chopper, ULDUAR_FL_CHOPPER_REAR_SEAT)
                                                                 : nullptr;
}

bool IsGunnerless(Unit* demolisher)
{
    return demolisher && demolisher->IsAlive() && demolisher->GetEntry() == NPC_SALVAGED_DEMOLISHER &&
           PassengerOf(demolisher, 0) && GunOf(demolisher) && !GunHolder(demolisher);
}

Seat SeatOf(Player* member)
{
    if (!member || !member->IsAlive())
        return Seat::None;

    Unit* base = member->GetVehicleBase();
    if (!base)
        return Seat::OnFoot;

    int8 const seat = member->GetTransSeat();
    switch (base->GetEntry())
    {
        case NPC_SALVAGED_SIEGE_ENGINE:
            return seat == 0 ? Seat::SiegeDriver : Seat::None;
        case NPC_SALVAGED_SIEGE_ENGINE_TURRET:
            return Seat::SiegeGunner;
        case NPC_SALVAGED_DEMOLISHER:
            if (seat == 0)
                return Seat::DemolisherDriver;
            return seat == ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT ? Seat::Catapult : Seat::None;
        case NPC_SALVAGED_DEMOLISHER_TURRET:
            return Seat::DemolisherGunner;
        case NPC_VEHICLE_CHOPPER:
            if (seat == 0)
                return Seat::ChopperDriver;
            return seat == ULDUAR_FL_CHOPPER_REAR_SEAT ? Seat::ChopperPassenger : Seat::None;
        case NPC_FL_SEAT:
            return Seat::LeviathanSeat;
        default:
            return Seat::None;
    }
}

Unit* HullOf(Player* member)
{
    Unit* base = member->GetVehicleBase();
    if (!base || base->GetEntry() == NPC_FL_SEAT)
        return nullptr;

    return base->GetVehicleBase() ? base->GetVehicleBase() : base;
}

bool IsDriver(Player* member)
{
    Unit* base = member->GetVehicleBase();
    if (!base || (base->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE && base->GetEntry() != NPC_VEHICLE_CHOPPER &&
                  base->GetEntry() != NPC_SALVAGED_DEMOLISHER))
        return false;

    VehicleSeatEntry const* seat = member->GetVehicle()->GetSeatForPassenger(member);
    return seat && seat->CanControl();
}

Unit* DrivenHull(Player* member, uint32 entry)
{
    Unit* base = member->GetVehicleBase();
    return base && base->GetEntry() == entry && IsDriver(member) ? base : nullptr;
}

bool IsPursued(Player* member)
{
    Unit* base = member->GetVehicleBase();
    Unit* parent = base ? base->GetVehicleBase() : nullptr;
    return (base && base->HasAura(SPELL_FL_PURSUED)) || (parent && parent->HasAura(SPELL_FL_PURSUED));
}

bool IsCrewUsable(Player* member)
{
    Unit* hull = member->IsAlive() ? HullOf(member) : nullptr;
    return hull && !hull->HasUnitState(UNIT_STATE_NOT_MOVE) && !member->HasUnitState(UNIT_STATE_STUNNED);
}

bool CanRide(Player* member) { return PlayerbotAI::IsRangedDps(member, true) && member->getClass() != CLASS_HUNTER; }

bool RidesAsSpare(Player* bot) { return IsRaid25Man(bot) && Boss(bot) && CanRide(bot); }

bool LeaveVehicle(Player* bot)
{
    WorldPacket packet;
    bot->GetSession()->HandleRequestVehicleExit(packet);
    return !bot->GetVehicle();
}

bool InConeRange(Unit* caster, Unit* target, float radius)
{
    return caster->GetExactDist(target) <= radius + target->GetObjectSize();
}

bool InCone(Unit* vehicle, Unit* target, float halfAngle, float radius)
{
    return InConeRange(vehicle, target, radius) && vehicle->HasInArc(halfAngle * 2.0f, target);
}

bool FaceForCone(Unit* vehicle, Unit* target, float halfAngle, float radius)
{
    bool const aimed = InCone(vehicle, target, halfAngle, radius);
    if (!aimed && InConeRange(vehicle, target, radius))
        vehicle->SetFacingToObject(target);

    return aimed;
}

bool OnGlobalCooldown(Unit* vehicle, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info && vehicle->GetCharmInfo() && vehicle->GetSpellHistory()->HasGlobalCooldown(info);
}

void StartCooldown(Unit* vehicle, uint32 spellId, uint32 cooldownMs)
{
    vehicle->GetSpellHistory()->AddCooldown(spellId, 0, Milliseconds(cooldownMs));
}

bool Shoot(Player* bot, uint32 spellId, Unit* target, uint32 cooldownMs)
{
    PlayerbotAI* botAI = AiOf(bot);
    Unit* vehicle = bot->GetVehicleBase();
    if (!target || !botAI->CanCastVehicleSpell(spellId, target) || !botAI->CastVehicleSpell(spellId, target))
        return false;

    StartCooldown(vehicle, spellId, cooldownMs);
    return true;
}

bool CastOnSelf(Player* bot, uint32 spellId, uint32 cost, uint32 cooldownMs)
{
    Unit* vehicle = bot->GetVehicleBase();
    uint32 const before = vehicle->GetPower(POWER_ENERGY);
    if (vehicle->GetSpellHistory()->HasCooldown(spellId) || before < cost || OnGlobalCooldown(vehicle, spellId) ||
        !AiOf(bot)->CastVehicleSpell(spellId, vehicle) || (cost && vehicle->GetPower(POWER_ENERGY) >= before))
        return false;

    StartCooldown(vehicle, spellId, cooldownMs);
    return true;
}
}
