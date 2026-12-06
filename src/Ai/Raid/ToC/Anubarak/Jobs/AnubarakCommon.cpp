/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakCommon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ToCData.h"
#include "ToCEncounterGate.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
Creature* GripPending(AnubarakState const& state, std::vector<Creature*> const& spheres, uint8 side)
{
    GripCast const& cast = state.grips[side];
    if (cast.valid && cast.landed)
        if (Creature* sphere = FindSphere(spheres, cast.sphere); IsFrostSphereFlying(sphere))
            return sphere;

    for (auto const& [guid, gripped] : state.grippedFor)
        if (gripped == side)
            if (Creature* sphere = FindSphere(spheres, guid); IsFrostSphereFalling(sphere))
                return sphere;

    return nullptr;
}

bool ServesSide(Unit* sphere, Position const& spot, Position const& otherSpot)
{
    float const dist = Dist2d(sphere->GetPosition(), spot);
    return dist <= ANUBARAK_TANK_PATCH_LATCH && dist <= Dist2d(sphere->GetPosition(), otherSpot);
}
}

const Position ANUBARAK_ROOM_CENTER = {745.0f, 135.0f, 142.6f};

Vec2 Delta(Position const& from, Position const& to)
{
    return {to.GetPositionX() - from.GetPositionX(), to.GetPositionY() - from.GetPositionY()};
}

float Length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

Vec2 Rotate(Vec2 v, float angle)
{
    float const c = std::cos(angle);
    float const s = std::sin(angle);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

Position Offset(Position const& from, Vec2 dir, float distance)
{
    return Position(from.GetPositionX() + dir.x * distance, from.GetPositionY() + dir.y * distance,
                    from.GetPositionZ());
}

float Dist2d(Position const& a, Position const& b) { return a.GetExactDist2d(b.GetPositionX(), b.GetPositionY()); }

float SegmentDistance2d(Position const& a, Position const& b, Position const& point)
{
    Vec2 const ab = Delta(a, b);
    Vec2 const ap = Delta(a, point);
    float const lengthSq = ab.x * ab.x + ab.y * ab.y;
    float t = lengthSq > 0.0f ? (ap.x * ab.x + ap.y * ab.y) / lengthSq : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    return point.GetExactDist2d(a.GetPositionX() + ab.x * t, a.GetPositionY() + ab.y * t);
}

bool InToCInstance(Player* bot)
{
    return bot && bot->IsInWorld() && bot->GetMapId() == TRIAL_OF_THE_CRUSADER_MAP_ID && bot->GetInstanceId();
}

bool AnubarakHeroic(Player* bot)
{
    Map* map = bot->GetMap();
    return map && map->IsHeroic();
}

Creature* ResolveCreature(Player* bot, ObjectGuid guid)
{
    if (guid.IsEmpty())
        return nullptr;

    Map* map = bot->GetMap();
    return map ? map->GetCreature(guid) : nullptr;
}

std::vector<Creature*> ResolveSpheres(Player* bot, AnubarakState const& state)
{
    return ResolveAlive<std::vector<Creature*>>(bot, state.spheres);
}

Creature* FindSphere(std::vector<Creature*> const& spheres, ObjectGuid guid)
{
    if (guid.IsEmpty())
        return nullptr;

    for (Creature* sphere : spheres)
        if (sphere->GetGUID() == guid)
            return sphere;

    return nullptr;
}

bool AnyBurrower(Player* bot, AnubarakState const& state) { return !ResolveAlive(bot, state.burrowers).empty(); }

bool BurrowerOn(Player* bot, AnubarakState const& state, ObjectGuid const& tank)
{
    if (tank.IsEmpty())
        return false;

    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
        if (Unit* victim = burrower->GetVictim();
            victim && victim->GetGUID() == tank && !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            return true;

    return false;
}

bool OnFloor(Player* bot, Position const& raw, Position& valid)
{
    valid = ValidateFloorPoint(bot, raw);
    return Dist2d(valid, raw) <= ANUBARAK_FLOOR_XY_TOLERANCE &&
           std::fabs(valid.GetPositionZ() - raw.GetPositionZ()) <= ANUBARAK_FLOOR_Z_TOLERANCE;
}

std::array<AnubarakPursuit::Point, 2> PairSpotsOf(Position const& north, Position const& south)
{
    return AnubarakPursuit::PairSpots({north.GetPositionX(), north.GetPositionY()},
                                      {south.GetPositionX(), south.GetPositionY()}, ANUBARAK_REFILL_MAX,
                                      {ANUBARAK_ROOM_CENTER.GetPositionX(), ANUBARAK_ROOM_CENTER.GetPositionY()},
                                      ANUBARAK_REFILL_FLOOR);
}

std::array<AnubarakPursuit::Point, 2> HeroicPairSpots()
{
    return PairSpotsOf(ANUBARAK_SPHERE_HOMES[ANUBARAK_TANK_HOME_NORTH],
                       ANUBARAK_SPHERE_HOMES[ANUBARAK_TANK_HOME_SOUTH]);
}

Position SideSpot(AnubarakState const& state, std::vector<Creature*> const& spheres, ObjectGuid const held[2],
                  uint8 side)
{
    Creature* own = FindSphere(spheres, held[side]);
    if (IsPermafrostPatch(own))
        return own->GetPosition();

    if (state.refillValid[side])
        return state.refill[side];

    Position const point = GetAnubarakTankSidePoint(side);
    Creature* other = FindSphere(spheres, held[1 - side]);
    if (!IsPermafrostPatch(other))
        other = GripPending(state, spheres, side) ? nullptr : GripPending(state, spheres, 1 - side);

    if (!other)
        return point;

    Position const otherPoint = GetAnubarakTankSidePoint(1 - side);
    return Position(other->GetPositionX() + point.GetPositionX() - otherPoint.GetPositionX(),
                    other->GetPositionY() + point.GetPositionY() - otherPoint.GetPositionY(), point.GetPositionZ());
}

int8 GrippedSide(AnubarakState const& state, ObjectGuid const& guid)
{
    auto const it = state.grippedFor.find(guid);
    return it == state.grippedFor.end() ? -1 : static_cast<int8>(it->second);
}

bool PatchFor(AnubarakState const& state, Unit* sphere, uint8 side, Position const& spot, Position const& otherSpot)
{
    int8 const gripped = GrippedSide(state, sphere->GetGUID());
    if (gripped >= 0)
        return gripped == side && (state.farGripped.count(sphere->GetGUID()) ||
                                   Dist2d(sphere->GetPosition(), spot) <= ANUBARAK_TANK_PATCH_LATCH);

    return ServesSide(sphere, spot, otherSpot);
}

bool FallingFor(AnubarakState const& state, std::vector<Creature*> const& spheres, uint8 side, Position const& spot,
                Position const& otherSpot)
{
    return std::any_of(spheres.begin(), spheres.end(), [&](Creature* sphere)
                       { return IsFrostSphereFalling(sphere) && PatchFor(state, sphere, side, spot, otherSpot); });
}

Creature* PatchToBe(AnubarakState const& state, std::vector<Creature*> const& spheres, ObjectGuid const held[2],
                    uint8 side)
{
    if (Creature* patch = FindSphere(spheres, held[side]); IsPermafrostPatch(patch))
        return patch;

    if (Creature* gripped = GripPending(state, spheres, side))
        return gripped;

    Position const spot = SideSpot(state, spheres, held, side);
    Position const otherSpot = SideSpot(state, spheres, held, 1 - side);
    for (Creature* sphere : spheres)
        if (IsFrostSphereFalling(sphere) && PatchFor(state, sphere, side, spot, otherSpot))
            return sphere;

    return nullptr;
}

Creature* LatchedTankPatch(Player* bot, AnubarakState const& state, uint8 side)
{
    Creature* patch = ResolveCreature(bot, side == 0 ? state.patch0 : state.patch1);
    return IsPermafrostPatch(patch) ? patch : nullptr;
}

std::vector<Position> LatchedTankSpots(Player* bot, AnubarakState const& state)
{
    std::vector<Position> tanks;
    for (uint8 side = 0; side < 2; ++side)
        if (Creature* patch = LatchedTankPatch(bot, state, side))
            tanks.push_back(patch->GetPosition());

    return tanks;
}

bool NearTankPatch(Position const& patch, std::vector<Position> const& tankSpots)
{
    return std::any_of(tankSpots.begin(), tankSpots.end(), [&patch](Position const& tank)
                       { return Dist2d(patch, tank) < ANUBARAK_SUBMERGE_PATCH_CLEARANCE_MIN; });
}

std::vector<Position> PatchPositions(Player* bot, AnubarakState const& state)
{
    std::vector<Position> patches;
    for (Creature* sphere : ResolveAlive(bot, state.spheres))
        if (IsPermafrostPatch(sphere))
            patches.push_back(sphere->GetPosition());

    return patches;
}

bool GatherCentre(Player* bot, AnubarakState const& state, Position& out)
{
    if (state.phaseValue != AnubarakPhase::Submerged || !state.raidPointValid || !AnubarakHeroic(bot))
        return false;

    out = state.raidPoint;
    return true;
}

AnubarakPursuit::Point ToPoint(Position const& pos) { return {pos.GetPositionX(), pos.GetPositionY()}; }

bool ReadyInstant(Player* player, uint32 spellId)
{
    SpellInfo const* info = spellId && player->HasSpell(spellId) ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || player->GetSpellHistory()->HasCooldown(spellId) || info->CalcCastTime(player) ||
        info->PowerType >= static_cast<uint32>(MAX_POWERS))
        return false;

    return info->CalcPowerCost(player, info->GetSchoolMask()) <=
           static_cast<int32>(player->GetPower(Powers(info->PowerType)));
}

uint32 SurfacedSpanMs(AnubarakState const& state)
{
    return state.submerges ? ANUBARAK_SURFACED_MS : ANUBARAK_FIRST_SURFACED_MS;
}

int32 SurfacedLeftMs(AnubarakState const& state, uint32 now)
{
    return static_cast<int32>(state.surfacedMs + SurfacedSpanMs(state) - now);
}

float SurfacedLeftS(AnubarakState const& state, uint32 now)
{
    return static_cast<float>(SurfacedLeftMs(state, now)) / IN_MILLISECONDS;
}

bool AnubarakLateWaveLanded(AnubarakState const& state)
{
    return state.waveSeen && static_cast<int32>(state.lastWaveMs - state.surfacedMs) >= 0 &&
           SurfacedLeftMs(state, state.lastWaveMs) <= ANUBARAK_LATE_WAVE_LEFT_MS;
}

ObjectGuid FirstBotSideTank(Player* bot, ObjectGuid const sides[2])
{
    for (uint8 side = 0; side < 2; ++side)
        if (Player* tank = sides[side].IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, sides[side]))
            if (tank->IsAlive() && GET_PLAYERBOT_AI(tank))
                return sides[side];

    return sides[0].IsEmpty() ? sides[1] : sides[0];
}

ObjectGuid PickupGuid(Player* bot, AnubarakState const& state)
{
    Player* main = state.mainTank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.mainTank);
    if (main && main->IsAlive())
        return state.mainTank;

    Creature* boss = GetAnubarak(bot);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    if (victim && (victim->GetGUID() == state.sideTanks[0] || victim->GetGUID() == state.sideTanks[1]))
        return victim->GetGUID();

    return FirstBotSideTank(bot, state.sideTanks);
}

ObjectGuid SideHolderGuid(AnubarakState const& state, uint8 side)
{
    return state.standIn == static_cast<int>(side) ? state.mainTank : state.sideTanks[side];
}

Player* UsableTank(Player* bot, AnubarakState const& state, ObjectGuid const& guid)
{
    Player* tank = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
    if (!tank || !tank->IsAlive() || tank->HasAura(SPELL_MARK))
        return nullptr;

    bool const holdsHim = state.phaseValue != AnubarakPhase::Submerged && tank->GetGUID() == PickupGuid(bot, state);
    return holdsHim ? nullptr : tank;
}

Player* UsableSideTank(Player* bot, AnubarakState const& state, uint8 side)
{
    return UsableTank(bot, state, SideHolderGuid(state, side));
}

bool AnubarakSpellInReach(PlayerbotAI* botAI, Player* bot, Unit* target, char const* spell, float& stop)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);

    if (!info || !info->RangeEntry || info->RangeEntry->ID == 1 || (info->RangeEntry->Flags & SPELL_RANGE_MELEE))
    {
        stop = CONTACT_DISTANCE;
        return bot->IsWithinMeleeRange(target);
    }

    float const range = bot->GetSpellMaxRangeForTarget(target, info);
    stop = std::max(range - ANUBARAK_SPELL_REACH_MARGIN, CONTACT_DISTANCE);
    return bot->IsWithinCombatRange(target, range) && bot->IsWithinLOSInMap(target);
}

Creature* GetAnubarak(Player* bot)
{
    if (!InToCInstance(bot))
        return nullptr;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return nullptr;

    Creature* anubarak = ResolveCreature(bot, instance->GetGuidData(TOC_DATA_ANUBARAK));
    return anubarak && anubarak->IsAlive() ? anubarak : nullptr;
}

bool AnubarakEngaged(PlayerbotAI* botAI) { return ToCEncounterIsLive(botAI, ToCEncounter::Anubarak); }

Creature* GetPursuingSpike(Player* bot)
{
    AnubarakState const* state = SweepOf(bot);
    Creature* spike = state ? ResolveCreature(bot, state->spikeGuid) : nullptr;
    return spike && spike->IsAlive() ? spike : nullptr;
}

Player* GetSpikeTarget(Player* bot)
{
    if (!InToCInstance(bot))
        return nullptr;

    thread_local ToCGroupMemo<ObjectGuid> markedMemo;
    ObjectGuid const guid = markedMemo.Get(bot, [bot](ObjectGuid& marked)
    {
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (member->IsAlive() && member->HasAura(SPELL_MARK))
                marked = member->GetGUID();

            return !marked.IsEmpty();
        });
    });

    return guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
}

bool IsFrostSphereFlying(Unit* sphere)
{
    return sphere && sphere->IsAlive() && sphere->GetEntry() == static_cast<uint32>(ToCNpcs::NPC_FROST_SPHERE) &&
           sphere->HasAura(SPELL_FROST_SPHERE) && !sphere->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
}

bool IsFrostSphereFalling(Unit* sphere)
{
    return sphere && sphere->IsAlive() && sphere->GetEntry() == static_cast<uint32>(ToCNpcs::NPC_FROST_SPHERE) &&
           sphere->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && !sphere->HasAura(SPELL_FROST_SPHERE) &&
           !sphere->HasAura(SPELL_PERMAFROST_MODEL);
}

bool IsPermafrostPatch(Unit* sphere)
{
    return sphere && sphere->IsAlive() && sphere->GetEntry() == static_cast<uint32>(ToCNpcs::NPC_FROST_SPHERE) &&
           !sphere->HasAura(SPELL_FROST_SPHERE) && sphere->HasAura(SPELL_PERMAFROST_MODEL);
}

std::vector<Creature*> GetFrostSpheres(Player* bot)
{
    AnubarakState const* state = SweepOf(bot);
    return state ? ResolveSpheres(bot, *state) : std::vector<Creature*>();
}

bool UnitOnPermafrost(Unit* unit)
{
    return unit && unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PERMAFROST, unit));
}

Position GetAnubarakTankSidePoint(uint8 side)
{
    float const offset = side == 0 ? ANUBARAK_TANK_PATCH_OFFSET : -ANUBARAK_TANK_PATCH_OFFSET;
    return Position(ANUBARAK_ROOM_CENTER.GetPositionX(), ANUBARAK_ROOM_CENTER.GetPositionY() + offset,
                    ANUBARAK_ROOM_CENTER.GetPositionZ());
}

int8 GetAnubarakBurrowerTankSide(Player* player)
{
    AnubarakState const* state = LatchesOf(player);
    if (!state)
        return -1;

    for (uint8 side = 0; side < 2; ++side)
        if (state->sideTanks[side] == player->GetGUID())
            return side;

    int const standIn = state->standIn;
    return standIn >= 0 && state->mainTank == player->GetGUID() ? static_cast<int8>(standIn) : -1;
}

bool IsAnubarakPickupTank(Player* bot)
{
    AnubarakState const* state = bot && bot->IsAlive() ? LatchesOf(bot) : nullptr;
    return state && PickupGuid(bot, *state) == bot->GetGUID();
}

bool IsAnubarakTankPlayer(Player* player)
{
    return player && (PlayerbotAI::IsTank(player) || PlayerbotAI::IsTank(player, true));
}

std::vector<Creature*> GetAnubarakBurrowers(Player* bot)
{
    AnubarakState const* state = SweepOf(bot);
    return state ? ResolveAlive<std::vector<Creature*>>(bot, state->burrowers) : std::vector<Creature*>();
}

bool AnubarakKiterImmune(Unit* kiter)
{
    if (!kiter)
        return false;

    for (uint32 spell : ANUBARAK_KITE_IMMUNITIES)
        if (kiter->HasAura(spell))
            return true;

    return false;
}

bool IsAnubarakSurfaced(AnubarakPhase phase)
{
    return phase == AnubarakPhase::Surface || phase == AnubarakPhase::Swarm;
}
}
