/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Formation.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <string>
#include <utility>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldHardMode.h"
#include "XT002Hazards.h"
#include "XT002Healing.h"
#include "XT002State.h"
#include "XT002Tanks.h"

using namespace EncounterHelpers;

namespace UldXT002
{
static bool BuildXT002FormationMembers(Player* bot, std::vector<Player*>& ring, std::vector<Player*>& hunters)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    ring.clear();
    hunters.clear();

    std::vector<std::pair<bool, Player*>> ranked;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != bot->GetMapId())
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || PlayerbotAI::IsTank(member))
            continue;

        bool const heal = PlayerbotAI::IsHeal(member);
        if (!heal && !PlayerbotAI::IsRangedDps(member))
            continue;

        if (!heal && member->getClass() == CLASS_HUNTER)
            hunters.push_back(member);
        else
            ranked.emplace_back(heal, member);
    }

    if (ranked.empty() && hunters.empty())
        return false;

    std::sort(hunters.begin(), hunters.end(),
              [](Player* left, Player* right) { return left->GetGUID() < right->GetGUID(); });

    std::sort(ranked.begin(), ranked.end(),
              [](std::pair<bool, Player*> const& left, std::pair<bool, Player*> const& right)
              {
                  if (left.first != right.first)
                      return left.first;
                  return left.second->GetGUID() < right.second->GetGUID();
              });

    for (std::pair<bool, Player*> const& entry : ranked)
        ring.push_back(entry.second);

    return true;
}

static std::list<Creature*> XT002LiveVoidZones(Player* bot, Unit* xt002)
{
    std::list<Creature*> voidZones;
    if (IsXT002HeartbreakActive(bot, xt002))
        bot->GetCreatureListWithEntryInGrid(voidZones, PB_NPC_XT002_VOID_ZONE, ULDUAR_XT002_VOID_ZONE_SEARCH_RADIUS);

    return voidZones;
}

static bool InXT002VoidZone(std::list<Creature*> const& voidZones, Position const& point, float radius)
{
    for (Creature* voidZone : voidZones)
        if (voidZone->GetExactDist2d(point.GetPositionX(), point.GetPositionY()) < radius)
            return true;

    return false;
}

static float XT002HomeLineDrift(Unit* xt002)
{
    float const drift = Position::NormalizeOrientation(xt002->GetAngle(&ULDUAR_XT002_MAINTANK_SPOT) -
                                                       ULDUAR_XT002_SPAWN.GetAngle(&ULDUAR_XT002_MAINTANK_SPOT));
    return drift > static_cast<float>(M_PI) ? 2.0f * static_cast<float>(M_PI) - drift : drift;
}

static Position XT002HunterSlotPoint(size_t index)
{
    float const radius = ULDUAR_XT002_HUNTER_ARC_RADIUS +
                         ULDUAR_XT002_HUNTER_ARC_ROW_STEP * static_cast<float>(index / ULDUAR_XT002_HUNTER_ARC_SLOTS);
    float const bearingDeg = ULDUAR_XT002_HUNTER_ARC_FIRST_BEARING_DEG -
                             ULDUAR_XT002_HUNTER_ARC_BEARING_STEP_DEG *
                                 static_cast<float>(index % ULDUAR_XT002_HUNTER_ARC_SLOTS);
    float const bearing = bearingDeg * static_cast<float>(M_PI) / 180.0f;

    return Position(ULDUAR_XT002_SPAWN.GetPositionX() + std::cos(bearing) * radius,
                    ULDUAR_XT002_SPAWN.GetPositionY() + std::sin(bearing) * radius,
                    ULDUAR_XT002_RANGED_SPOT.GetPositionZ());
}

static Position XT002RingSlotPoint(size_t slot, size_t total)
{
    float const baseAngle =
        std::atan2(ULDUAR_XT002_MAINTANK_SPOT.GetPositionY() - ULDUAR_XT002_RANGED_SPOT.GetPositionY(),
                   ULDUAR_XT002_MAINTANK_SPOT.GetPositionX() - ULDUAR_XT002_RANGED_SPOT.GetPositionX());

    size_t const inner = std::min<size_t>(ULDUAR_XT002_RANGED_RING_INNER_SLOTS, total > 0 ? total - 1 : 0);

    float radiusX = 0.0f;
    float radiusY = 0.0f;
    float angle = baseAngle;

    if (slot && slot <= inner)
    {
        radiusX = ULDUAR_XT002_RANGED_RING_INNER_X;
        radiusY = ULDUAR_XT002_RANGED_RING_INNER_Y;
        angle = baseAngle + 2.0f * static_cast<float>(M_PI) * static_cast<float>(slot - 1) / static_cast<float>(inner);
    }
    else if (slot)
    {
        size_t const outerCount = total - inner - 1;
        size_t const outerSlot = slot - inner - 1;
        radiusX = ULDUAR_XT002_RANGED_RING_OUTER_X;
        radiusY = ULDUAR_XT002_RANGED_RING_OUTER_Y;
        angle = baseAngle +
                2.0f * static_cast<float>(M_PI) * static_cast<float>(outerSlot) / static_cast<float>(outerCount);
    }

    angle = Position::NormalizeOrientation(angle);

    return Position(ULDUAR_XT002_RANGED_SPOT.GetPositionX() + std::cos(angle) * radiusX,
                    ULDUAR_XT002_RANGED_SPOT.GetPositionY() + ULDUAR_XT002_RANGED_RING_OFFSET_Y +
                        std::sin(angle) * radiusY,
                    ULDUAR_XT002_RANGED_SPOT.GetPositionZ());
}

bool GetXT002RangedSlot(Player* bot, Unit* xt002, Position& out)
{
    std::vector<Player*> members;
    std::vector<Player*> hunters;
    if (!BuildXT002FormationMembers(bot, members, hunters))
        return false;

    auto const hunter = std::find(hunters.begin(), hunters.end(), bot);
    auto const member = std::find(members.begin(), members.end(), bot);
    if (hunter == hunters.end() && member == members.end())
        return false;

    std::list<Creature*> const voidZones = XT002LiveVoidZones(bot, xt002);

    auto const inVoidZone = [&voidZones](Position const& point)
    { return InXT002VoidZone(voidZones, point, ULDUAR_XT002_VOID_ZONE_RADIUS); };

    if (hunter != hunters.end())
    {
        size_t const index = static_cast<size_t>(hunter - hunters.begin());

        Position spot = XT002HunterSlotPoint(index);
        if (inVoidZone(spot))
            spot = XT002HunterSlotPoint(index + ULDUAR_XT002_HUNTER_ARC_SLOTS);

        out = ValidateFloorPoint(bot, spot);

        return true;
    }

    size_t const slot = static_cast<size_t>(member - members.begin());
    size_t const total = members.size();

    std::vector<Position> clear;
    for (size_t i = 0; i < total; ++i)
    {
        Position const candidate = XT002RingSlotPoint(i, total);
        if (!inVoidZone(candidate))
            clear.push_back(candidate);
    }

    out = ValidateFloorPoint(bot, slot < clear.size() ? clear[slot] : XT002RingSlotPoint(slot, total));

    return true;
}

std::vector<Position> GetXT002OtherFormationSlots(Player* bot)
{
    std::vector<Position> slots;
    std::vector<Player*> members;
    std::vector<Player*> hunters;
    if (!BuildXT002FormationMembers(bot, members, hunters))
        return slots;

    for (size_t i = 0; i < members.size(); ++i)
        if (members[i] != bot)
            slots.push_back(XT002RingSlotPoint(i, members.size()));

    for (size_t i = 0; i < hunters.size(); ++i)
        if (hunters[i] != bot)
            slots.push_back(XT002HunterSlotPoint(i));

    return slots;
}

bool IsXT002FormationWalkDue(PlayerbotAI* botAI, Player* bot)
{
    bool const tank = PlayerbotAI::IsTank(bot);
    if (!tank && !PlayerbotAI::IsRangedDps(bot) && !PlayerbotAI::IsHeal(bot))
        return false;

    Unit* xt002 = GetXT002(botAI);
    bool const homeWalk = tank && IsXT002HomeWalkDue(bot, xt002);

    if (!xt002 || !xt002->IsInCombat())
        return false;

    if (tank)
    {
        Unit* victim = xt002->GetVictim();
        if (victim ? victim != bot : GetXT002TankRoles(bot, xt002).holder != bot)
            return false;
    }

    if (bot->HasAura(GetXT002SearingLightSpellId(bot)) || bot->HasAura(GetXT002GravityBombSpellId(bot)))
        return false;

    if (IsXT002HazardDodgeDue(botAI, bot) && InsideXT002Hazard(botAI, bot))
        return false;

    if (tank && homeWalk)
    {
        for (Position const& point : GetXT002HomePullPoints(bot, xt002))
            if (bot->GetExactDist(point) <= ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE)
                return false;

        return true;
    }

    if (tank)
        return bot->GetExactDist(ULDUAR_XT002_MAINTANK_SPOT) > ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE;

    if (PlayerbotAI::IsHeal(bot) && GetXT002BombHealLatch(bot).sent)
        return false;

    Position slot;
    if (!GetXT002RangedSlot(bot, xt002, slot))
        return false;

    return bot->GetExactDist(slot) > ULDUAR_XT002_RANGED_SPOT_TOLERANCE;
}

bool IsXT002HomeWalking(Player* bot)
{
    XT002State const* state = XT002StateOf(bot);
    return state && state->homeWalk.count(bot->GetGUID()) != 0;
}

bool IsXT002HomeWalkDue(Player* bot, Unit* xt002)
{
    if (!bot->GetInstanceId())
        return false;

    bool const walking = IsXT002HomeWalking(bot);

    bool due = false;
    if (bot->IsAlive() && xt002 && xt002->IsAlive() && xt002->IsInCombat() && !IsXT002Submerged(xt002) &&
        xt002->GetVictim() == bot &&
        (walking || bot->GetExactDist(ULDUAR_XT002_MAINTANK_SPOT) <= ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE))
    {
        float const limitDeg = walking ? ULDUAR_XT002_HOME_SETTLED_DEG : ULDUAR_XT002_HOME_DRIFT_DEG;
        due = XT002HomeLineDrift(xt002) > limitDeg * static_cast<float>(M_PI) / 180.0f;
    }

    if (due != walking)
        SetXT002HomeWalk(bot, due);

    return due;
}

std::vector<Position> GetXT002HomePullPoints(Player* bot, Unit* xt002)
{
    std::vector<Position> points;

    float const reach = CONTACT_DISTANCE + xt002->GetCombatReach() + bot->GetCombatReach();
    float const bearing = xt002->GetAngle(&ULDUAR_XT002_SPAWN);
    std::list<Creature*> const voidZones = XT002LiveVoidZones(bot, xt002);

    for (int step = 0; step <= 2 * ULDUAR_XT002_HOME_PULL_BEARING_STEPS; ++step)
    {
        int const offset = (step + 1) / 2 * (step % 2 ? 1 : -1);
        float const angle = bearing + static_cast<float>(offset) * ULDUAR_XT002_HOME_PULL_BEARING_STEP_DEG *
                                          static_cast<float>(M_PI) / 180.0f;
        Position const point(ULDUAR_XT002_SPAWN.GetPositionX() + std::cos(angle) * reach,
                             ULDUAR_XT002_SPAWN.GetPositionY() + std::sin(angle) * reach,
                             ULDUAR_XT002_SPAWN.GetPositionZ());

        if (!InXT002VoidZone(voidZones, point, ULDUAR_XT002_VOID_ZONE_RADIUS + ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE))
            points.push_back(point);
    }

    return points;
}
}
