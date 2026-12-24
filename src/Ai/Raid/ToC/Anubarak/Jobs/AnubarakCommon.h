/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKCOMMON_H
#define PLAYERBOTS_TOCANUBARAKCOMMON_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include <boost/container/small_vector.hpp>

#include "AnubarakState.h"
#include "Creature.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

class Unit;

namespace ToCAnubarak
{
inline constexpr uint32 SPELL_FROST_SPHERE = 67539;
inline constexpr uint32 SPELL_PERMAFROST = 66193;
inline constexpr uint32 SPELL_PERMAFROST_MODEL = 66185;
inline constexpr uint32 SPELL_PENETRATING_COLD = 66013;
inline constexpr uint32 SPELL_SHADOW_STRIKE = 66134;
inline constexpr uint32 SPELL_BURROWER_SUBMERGE = 67322;
inline constexpr uint32 SPELL_EXPOSE_WEAKNESS = 67721;
inline constexpr uint32 SPELL_DEATH_GRIP = 49576;

inline constexpr float ANUBARAK_ROOM_RADIUS = 120.0f;
inline constexpr float ANUBARAK_TANK_PATCH_OFFSET = 12.0f;
inline constexpr float ANUBARAK_TANK_PATCH_LATCH = 30.0f;
inline constexpr float ANUBARAK_TANK_PATCH_ARRIVE = 2.0f;
inline constexpr float ANUBARAK_PERMAFROST_SLOW_REACH = 7.5f;
inline constexpr float ANUBARAK_TANK_KEEPOUT = ANUBARAK_PERMAFROST_SLOW_REACH + 1.0f;
inline constexpr float ANUBARAK_PICKUP_STAND_OFFSET = 10.0f;

inline constexpr float ANUBARAK_SIDE_SHOOT_NEAR = 12.0f;
inline constexpr float ANUBARAK_SIDE_SHOOT_FAR = 20.0f;
inline constexpr uint32 ANUBARAK_SIDE_SHOOT_WAIT_MS = 10000;
inline constexpr float ANUBARAK_TANK_PATCH_GAP = 20.0f;

inline constexpr float ANUBARAK_GRIP_RANGE = 28.0f;
inline constexpr float ANUBARAK_GRIP_LANDED = 3.0f;
inline constexpr float ANUBARAK_GRIP_LANDED_HEIGHT = 4.0f;
inline constexpr uint32 ANUBARAK_GRIP_JUDGE_MS = 3000;
inline constexpr uint32 ANUBARAK_GRIP_COOLDOWN_WAIT_MS = 3000;
inline constexpr float ANUBARAK_GRIP_STEP_OUT = 16.0f;
inline constexpr float ANUBARAK_GRIP_REACH_MARGIN = 3.0f;

inline constexpr float ANUBARAK_SIDE_TANK_RIM = 7.0f;
inline constexpr float ANUBARAK_SIDE_BACKUP_REACH = 8.0f;
inline constexpr float ANUBARAK_SIDE_HELD_REACH = 12.0f;
inline constexpr float ANUBARAK_MELEE_BURROWER_REACH = 4.5f;
inline constexpr float ANUBARAK_MELEE_PATCH_CLEARANCE = 8.0f;
inline constexpr float ANUBARAK_SWARM_MELEE_REACH_MARGIN = 0.25f;
inline constexpr float ANUBARAK_SWARM_MELEE_PATCH_CLEARANCE = 7.9f;

inline constexpr uint8 ANUBARAK_BURROWERS_PER_SIDE = 2;
inline constexpr uint32 ANUBARAK_WAVE_FIRST_PULL_MS = 11000;
inline constexpr uint32 ANUBARAK_WAVE_FIRST_EMERGE_MS = 5000;
inline constexpr uint32 ANUBARAK_WAVE_INTERVAL_MS = 45000;
inline constexpr uint32 ANUBARAK_WAVE_GAP_MS = 10000;
inline constexpr uint32 ANUBARAK_WAVE_READY_MS = 8000;
inline constexpr int32 ANUBARAK_LATE_WAVE_LEFT_MS = 35000;
inline constexpr uint32 ANUBARAK_FIRST_SURFACED_MS = 80000;
inline constexpr uint32 ANUBARAK_SURFACED_MS = 74500;
inline constexpr uint32 ANUBARAK_SUBMERGED_MS = 66300;
inline constexpr float ANUBARAK_FOCUS_OFF_FROST_PCT = 10.0f;
inline constexpr uint32 ANUBARAK_FOCUS_SETTLE_MS = 4000;
inline constexpr uint32 ANUBARAK_FOCUS_STACKS = 6;

inline constexpr float ANUBARAK_SEND_FROM_PCT = 22.0f;
inline constexpr float ANUBARAK_SEND_STOP_PCT = 4.5f;
inline constexpr float ANUBARAK_SEND_LINE_PCT = 80.0f;
inline constexpr uint32 ANUBARAK_SEND_UNDER_MS = 33000;

inline constexpr uint32 ANUBARAK_SIDE_DEFENSIVE_STACKS = 5;
inline constexpr float ANUBARAK_SIDE_DEFENSIVE_PCT = 50.0f;
inline constexpr float ANUBARAK_SIDE_EARLY_WAVE_KEEP_PCT = 35.0f;
inline constexpr uint32 ANUBARAK_SIDE_DEFENSIVE_KEEP_COOLDOWN_MS = 120000;
inline constexpr float ANUBARAK_BATTLE_RES_REACH = 28.0f;
inline constexpr float ANUBARAK_LEAD_REACH = 25.0f;
inline constexpr float ANUBARAK_LEAD_STOP = 20.0f;
inline constexpr float ANUBARAK_LEAD_REAIM = 3.0f;
inline constexpr float ANUBARAK_TAUNT_ARRIVE = 40.0f;
inline constexpr float ANUBARAK_TAUNT_RESCUE_PCT = 50.0f;
inline constexpr float ANUBARAK_SPIKE_PATCH_REACH = 11.5f;
inline constexpr float ANUBARAK_KITE_STAND_OFFSET = 8.5f;
inline constexpr float ANUBARAK_KITE_ARRIVE = 2.0f;
inline constexpr float ANUBARAK_KITE_RING_RADIUS = 40.0f;
inline constexpr float ANUBARAK_KITE_BOOST_RANGE = 15.0f;
inline constexpr float ANUBARAK_KITE_BOOST_CLOSE = 10.0f;
inline constexpr float ANUBARAK_SPIKE_ROUTE_CLEARANCE = 14.5f;
inline constexpr float ANUBARAK_IMPALE_REACH = 7.5f;
inline constexpr float ANUBARAK_CIRCLE_TELEPORT_GAIN = 15.0f;
inline constexpr int32 ANUBARAK_CIRCLE_REFRESH_MS = 100000;
inline constexpr float ANUBARAK_CIRCLE_CENTRE_SLACK = 2.0f;
inline constexpr int32 ANUBARAK_CIRCLE_PREPULL_MS = 290000;
inline constexpr float ANUBARAK_BLINK_DISTANCE = 20.0f;
inline constexpr float ANUBARAK_GATHER_ARRIVE = 6.0f;
inline constexpr float ANUBARAK_GATHER_SPREAD = 3.0f;
inline constexpr float ANUBARAK_HEALER_STAND_LEAVE = 6.0f;
inline constexpr float ANUBARAK_GATHER_MELEE_SCARAB = 10.0f;
inline constexpr float ANUBARAK_GATHER_SCARAB_REACH = 10.0f;
inline constexpr float ANUBARAK_SPIKE_DANGER_RADIUS = 10.0f;
inline constexpr float ANUBARAK_SPIKE_CLEARANCE = 13.0f;
inline constexpr float ANUBARAK_SPIKE_LANE_HALF_WIDTH = 7.0f;
inline constexpr float ANUBARAK_SPIKE_LANE_CLEARANCE = 9.0f;
inline constexpr float ANUBARAK_SPIKE_DANGER_RADIUS_FAST = 16.0f;
inline constexpr float ANUBARAK_SPIKE_CLEARANCE_FAST = 19.0f;
inline constexpr float ANUBARAK_SPIKE_LANE_HALF_WIDTH_FAST = 10.0f;
inline constexpr float ANUBARAK_SPIKE_LANE_CLEARANCE_FAST = 12.0f;
inline constexpr float ANUBARAK_SPIKE_DODGE_SEARCH = 30.0f;
inline constexpr float ANUBARAK_INTERRUPT_RANGE = 30.0f;
inline constexpr float ANUBARAK_SPELL_REACH_MARGIN = 2.0f;
inline constexpr int32 ANUBARAK_SUBMERGE_PREP_LEFT_MS = 15000;

inline constexpr float ANUBARAK_DRAG_START = 8.0f;
inline constexpr float ANUBARAK_DRAG_DONE = 4.0f;
inline constexpr uint32 ANUBARAK_DRAG_SETTLE_MS = 500;
inline constexpr uint32 ANUBARAK_DRAG_LEG_MS = 6000;
inline constexpr float ANUBARAK_SUBMERGE_PATCH_CLEARANCE = ANUBARAK_SPIKE_PATCH_REACH + 5.25f + ANUBARAK_DRAG_DONE;
inline constexpr float ANUBARAK_SUBMERGE_PATCH_CLEARANCE_MIN = ANUBARAK_SPIKE_PATCH_REACH + 5.25f;

inline constexpr float ANUBARAK_THREAT_CAP = 0.9f;
inline constexpr float ANUBARAK_THREAT_RELEASE = 0.8f;
inline constexpr float ANUBARAK_SIDE_BOSS_CAP = 0.7f;
inline constexpr float ANUBARAK_SIDE_BOSS_RELEASE = 0.6f;
inline constexpr float ANUBARAK_MELEE_AREA_CAP = 0.6f;
inline constexpr float ANUBARAK_MELEE_AREA_RELEASE = 0.5f;

inline constexpr uint8 ANUBARAK_SHOOTERS_PER_NEED = 2;
inline constexpr uint8 ANUBARAK_SHOOTERS_PER_STOCK_UP = 1;
inline constexpr uint8 ANUBARAK_P2_PATCH_STOCK = 2;
inline constexpr uint8 ANUBARAK_P2_PATCH_STOCK_HEROIC = 2;
inline constexpr float ANUBARAK_SHOOT_MARGIN = 2.0f;

inline constexpr float ANUBARAK_DODGE_ARRIVE = 2.0f;
inline constexpr float ANUBARAK_DODGE_HOLD_TRIGGER = 2.5f;
inline constexpr uint32 ANUBARAK_DODGE_WALK_MS = 3000;
inline constexpr uint32 ANUBARAK_DODGE_HOLD_MS = 8000;
inline constexpr float ANUBARAK_DODGE_TRACK_S = 3.0f;

inline constexpr float ANUBARAK_ESCORT_HOLD = 4.0f;
inline constexpr float ANUBARAK_KITE_IMMUNITY_RANGE = 9.0f;
inline constexpr float ANUBARAK_HOP_RANGE = 30.0f;
inline constexpr uint32 SPELL_FORBEARANCE = 25771;
inline constexpr uint32 ANUBARAK_KITE_HOP_EMERGE_MS = 10000;
inline constexpr uint32 ANUBARAK_KITE_IMMUNITIES[] = {1022, 5599, 10278, 642, 45438};

inline constexpr float ANUBARAK_TANK_RESCUE_PCT = 35.0f;

constexpr float ANUBARAK_SWARM_HEALTH_PCT = 30.0f;
constexpr float ANUBARAK_FLOOR_XY_TOLERANCE = 1.5f;
constexpr float ANUBARAK_FLOOR_Z_TOLERANCE = 3.0f;

constexpr float ANUBARAK_DEG_TO_RAD = static_cast<float>(M_PI) / 180.0f;

constexpr float ANUBARAK_KITE_HAND_LEAD_S = 1.0f;
constexpr float ANUBARAK_KITE_OWN_LEAD_S = 0.6f;

constexpr float ANUBARAK_SCARAB_PICKUP_RANGE = 30.0f;

constexpr float ANUBARAK_PUSH_TARGET_PCT = 29.5f;

constexpr uint32 ANUBARAK_SWARM_TTD_WINDOW_MS = 10000;

constexpr float ANUBARAK_PIT_RADIUS = 60.0f;
constexpr float ANUBARAK_PIT_CEILING_Z = 200.0f;

constexpr float ANUBARAK_TANK_STEP_SEARCH = 15.0f;

const Position ANUBARAK_SPHERE_HOMES[] = {{779.80f, 150.66f, 142.6f}, {736.02f, 113.42f, 142.6f},
                                          {712.57f, 160.99f, 142.6f}, {701.43f, 126.47f, 142.6f},
                                          {747.92f, 155.09f, 142.6f}, {769.63f, 121.10f, 142.6f}};

constexpr uint8 ANUBARAK_TANK_HOME_NORTH = 0;
constexpr uint8 ANUBARAK_TANK_HOME_SOUTH = 5;

constexpr uint32 ANUBARAK_CHAMBER_TRIGGER = 5475;
constexpr uint32 ANUBARAK_CHAMBER_TRIGGER_RESEND_MS = 1000;

constexpr float ANUBARAK_REFILL_MAX = 30.0f;
constexpr float ANUBARAK_REFILL_FLOOR = 45.0f;

constexpr float ANUBARAK_HEALER_PATCH_CLEARANCE = 8.5f;

constexpr uint32 SPELL_DIVINE_SHIELD = 642;

constexpr uint32 SPELL_ICE_BLOCK = 45438;
constexpr uint32 SPELL_HYPOTHERMIA = 41425;

constexpr uint32 ANUBARAK_RING_BEARINGS = 12;
constexpr float ANUBARAK_RING_BEARING_STEP_DEG = 30.0f;

struct Vec2
{
    float x;
    float y;
};

using AliveCreatures = boost::container::small_vector<Creature*, 16>;

extern const Position ANUBARAK_ROOM_CENTER;
Creature* GetAnubarak(Player* bot);
bool AnubarakEngaged(PlayerbotAI* botAI);
Creature* GetPursuingSpike(Player* bot);
Player* GetSpikeTarget(Player* bot);
bool IsFrostSphereFlying(Unit* sphere);
bool IsFrostSphereFalling(Unit* sphere);
bool IsPermafrostPatch(Unit* sphere);
std::vector<Creature*> GetFrostSpheres(Player* bot);
bool UnitOnPermafrost(Unit* unit);
Position GetAnubarakTankSidePoint(uint8 side);
int8 GetAnubarakBurrowerTankSide(Player* player);
bool IsAnubarakPickupTank(Player* bot);
bool IsAnubarakTankPlayer(Player* player);
std::vector<Creature*> GetAnubarakBurrowers(Player* bot);
bool AnubarakKiterImmune(Unit* kiter);
Vec2 Delta(Position const& from, Position const& to);
float Length(Vec2 v);
Vec2 Rotate(Vec2 v, float angle);
Position Offset(Position const& from, Vec2 dir, float distance);
float Dist2d(Position const& a, Position const& b);
float SegmentDistance2d(Position const& a, Position const& b, Position const& point);
bool InToCInstance(Player* bot);
bool AnubarakHeroic(Player* bot);
Creature* ResolveCreature(Player* bot, ObjectGuid guid);
std::vector<Creature*> ResolveSpheres(Player* bot, AnubarakState const& state);
Creature* FindSphere(std::vector<Creature*> const& spheres, ObjectGuid guid);
bool AnyBurrower(Player* bot, AnubarakState const& state);
bool BurrowerOn(Player* bot, AnubarakState const& state, ObjectGuid const& tank);
bool OnFloor(Player* bot, Position const& raw, Position& valid);
std::array<AnubarakPursuit::Point, 2> PairSpotsOf(Position const& north, Position const& south);
std::array<AnubarakPursuit::Point, 2> HeroicPairSpots();
Position SideSpot(AnubarakState const& state, std::vector<Creature*> const& spheres, ObjectGuid const held[2],
                  uint8 side);
int8 GrippedSide(AnubarakState const& state, ObjectGuid const& guid);
bool PatchFor(AnubarakState const& state, Unit* sphere, uint8 side, Position const& spot, Position const& otherSpot);
bool FallingFor(AnubarakState const& state, std::vector<Creature*> const& spheres, uint8 side, Position const& spot,
                Position const& otherSpot);
Creature* PatchToBe(AnubarakState const& state, std::vector<Creature*> const& spheres, ObjectGuid const held[2],
                    uint8 side);
Creature* LatchedTankPatch(Player* bot, AnubarakState const& state, uint8 side);
std::vector<Position> LatchedTankSpots(Player* bot, AnubarakState const& state);
bool NearTankPatch(Position const& patch, std::vector<Position> const& tankSpots);
std::vector<Position> PatchPositions(Player* bot, AnubarakState const& state);
bool GatherCentre(Player* bot, AnubarakState const& state, Position& out);
AnubarakPursuit::Point ToPoint(Position const& pos);
bool ReadyInstant(Player* player, uint32 spellId);
uint32 SurfacedSpanMs(AnubarakState const& state);
int32 SurfacedLeftMs(AnubarakState const& state, uint32 now);
float SurfacedLeftS(AnubarakState const& state, uint32 now);
bool AnubarakLateWaveLanded(AnubarakState const& state);
ObjectGuid FirstBotSideTank(Player* bot, ObjectGuid const sides[2]);
ObjectGuid PickupGuid(Player* bot, AnubarakState const& state);
ObjectGuid SideHolderGuid(AnubarakState const& state, uint8 side);
Player* UsableTank(Player* bot, AnubarakState const& state, ObjectGuid const& guid);
Player* UsableSideTank(Player* bot, AnubarakState const& state, uint8 side);
bool AnubarakSpellInReach(PlayerbotAI* botAI, Player* bot, Unit* target, char const* spell, float& stop);
bool IsAnubarakSurfaced(AnubarakPhase phase);

template <typename Fn>
void ForEachGroupMember(Player* bot, Fn&& fn)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        fn(bot);
        return;
    }

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsInMap(bot) && fn(member))
            return;
    }
}

template <typename Fn>
void ForEachListed(Player* bot, std::vector<ObjectGuid> const& guids, Fn&& fn)
{
    for (ObjectGuid const& guid : guids)
        if (Player* member = ObjectAccessor::GetPlayer(*bot, guid))
            if (fn(member))
                return;
}

template <class List = AliveCreatures>
List ResolveAlive(Player* bot, std::vector<ObjectGuid> const& guids)
{
    List creatures;
    creatures.reserve(guids.size());
    for (ObjectGuid const& guid : guids)
        if (Creature* creature = ResolveCreature(bot, guid))
            if (creature->IsAlive())
                creatures.push_back(creature);

    return creatures;
}

template <size_t N>
uint32 KnownRank(Player* player, uint32 const (&ranks)[N])
{
    for (uint32 rank : ranks)
        if (player->HasSpell(rank))
            return rank;

    return 0;
}
}

#endif
