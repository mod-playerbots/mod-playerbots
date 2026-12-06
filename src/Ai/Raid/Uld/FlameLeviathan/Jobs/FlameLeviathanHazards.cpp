/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanHazards.h"

#include <algorithm>

#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
namespace
{
uint32 FlameLeviathanHazardTower(uint32 entry)
{
    switch (entry)
    {
        case NPC_FL_THORIM_HAMMER_TARGET:
            return FL_TOWER_STORM;
        case NPC_FL_MIMIRONS_INFERNO_TARGET:
        case NPC_FL_MIMIRONS_INFERNO:
            return FL_TOWER_FLAMES;
        case NPC_FL_HODIRS_FURY_TARGET:
            return FL_TOWER_FROST;
        default:
            return 0;
    }
}

bool IsFlameLeviathanTowerHazard(uint32 entry, uint32 towerMask)
{
    return ((towerMask & FL_TOWER_STORM) && entry == NPC_FL_THORIM_HAMMER_TARGET) ||
           ((towerMask & FL_TOWER_FLAMES) &&
            (entry == NPC_FL_MIMIRONS_INFERNO_TARGET || entry == NPC_FL_MIMIRONS_INFERNO)) ||
           ((towerMask & FL_TOWER_FROST) && entry == NPC_FL_HODIRS_FURY_TARGET);
}

template <typename Visit>
void ForEachTowerHazard(FlameLeviathanSight& sight, uint32 towerMask, Visit visit)
{
    PlayerbotAI* botAI = sight.BotAI();
    Player* bot = botAI->GetBot();
    for (auto const& guid : sight.NearestNpcs())
    {
        if (!IsFlameLeviathanTowerHazard(guid.GetEntry(), towerMask))
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !IsFlameLeviathanTowerHazard(unit->GetEntry(), towerMask))
            continue;

        if (unit->GetEntry() == NPC_FL_HODIRS_FURY_TARGET && !FlameLeviathanFuryArmed(bot, unit))
            continue;

        visit(unit);
    }
}
}

void TickHodirsFury(FlameLeviathanState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!botAI)
        return;

    if (state.furyReticles.size() < 2)
    {
        for (auto const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get())
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit->GetEntry() == NPC_FL_HODIRS_FURY_TARGET &&
                std::find(state.furyReticles.begin(), state.furyReticles.end(), guid) == state.furyReticles.end())
                state.furyReticles.push_back(guid);
        }
    }

    Map* map = bot->GetMap();
    uint32 const now = getMSTime();
    for (ObjectGuid const& guid : state.furyReticles)
    {
        Creature* reticle = map ? map->GetCreature(guid) : nullptr;
        if (!reticle || !reticle->IsAlive() || !reticle->HasUnitState(UNIT_STATE_STUNNED))
        {
            state.furyStunnedMs.erase(guid);
            state.furyArmed.erase(guid);
            continue;
        }

        auto const [it, fresh] = state.furyStunnedMs.try_emplace(guid, now);
        if (!fresh && getMSTimeDiff(it->second, now) >= ULDUAR_FL_FURY_STUN_MS)
            it->second = now;

        if (getMSTimeDiff(it->second, now) >= ULDUAR_FL_FURY_ARMED_MS)
        {
            state.furyArmed.erase(guid);
            continue;
        }

        if (state.furyArmed.count(guid))
            continue;

        state.furyArmed.insert(guid);
    }
}

bool LegClearOfHazards(Unit* vehicle, Position const& from, Position const& to, std::vector<Unit*> const& hazards,
                       float margin)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;

    for (Unit* hazard : hazards)
    {
        float const safe = FlameLeviathanHazardReach(hazard, vehicle) + margin;
        float const start = hazard->GetExactDist2d(from.GetPositionX(), from.GetPositionY());
        if (start < safe)
        {
            if (hazard->GetExactDist2d(to.GetPositionX(), to.GetPositionY()) <= start)
                return false;
            continue;
        }

        float along = 0.0f;
        if (lengthSq > 0.0f)
            along = std::clamp(((hazard->GetPositionX() - from.GetPositionX()) * dx +
                                (hazard->GetPositionY() - from.GetPositionY()) * dy) / lengthSq,
                               0.0f, 1.0f);

        if (hazard->GetExactDist2d(from.GetPositionX() + along * dx, from.GetPositionY() + along * dy) < safe)
            return false;
    }

    return true;
}

float FlameLeviathanHazardReach(Unit* hazard, Unit* vehicle)
{
    switch (hazard->GetEntry())
    {
        case NPC_FL_MIMIRONS_INFERNO:
        case NPC_FL_MIMIRONS_INFERNO_TARGET:
            return ULDUAR_FL_INFERNO_RADIUS + DEFAULT_WORLD_OBJECT_SIZE + (vehicle ? vehicle->GetObjectSize() : 0.0f);
        case NPC_FL_HODIRS_FURY_TARGET:
            return ULDUAR_FL_FURY_RADIUS;
        default:
            return ULDUAR_FL_HAMMER_RADIUS;
    }
}

bool FlameLeviathanFuryArmed(Player* bot, Unit* reticle)
{
    FlameLeviathanState const* state = bot ? FlameLeviathanStateOf(bot) : nullptr;
    return state && reticle && state->furyArmed.count(reticle->GetGUID());
}

Unit* GetFlameLeviathanNearestTowerHazard(PlayerbotAI* botAI, Unit* from, uint32 towerMask, float margin,
                                          uint32 strictMask)
{
    if (!botAI || !from)
        return nullptr;

    FlameLeviathanSight sight(botAI);
    return GetFlameLeviathanNearestTowerHazard(sight, from, towerMask, margin, strictMask);
}

void GetFlameLeviathanTowerHazards(PlayerbotAI* botAI, Unit* from, uint32 towerMask, float radius,
                                   std::vector<Unit*>& out)
{
    out.clear();
    if (!botAI || !from)
        return;

    FlameLeviathanSight sight(botAI);
    GetFlameLeviathanTowerHazards(sight, from, towerMask, radius, out);
}

Unit* GetFlameLeviathanNearestTowerHazard(FlameLeviathanSight& sight, Unit* from, uint32 towerMask, float margin,
                                          uint32 strictMask)
{
    if (!from)
        return nullptr;

    Unit* nearest = nullptr;
    float best = 0.0f;

    ForEachTowerHazard(sight, towerMask,
                       [&](Unit* hazard)
                       {
                           float const gap = from->GetExactDist2d(hazard) - FlameLeviathanHazardReach(hazard, from);
                           float const pad =
                               (strictMask & FlameLeviathanHazardTower(hazard->GetEntry())) ? 0.0f : margin;
                           if (gap < pad && (!nearest || gap < best))
                           {
                               best = gap;
                               nearest = hazard;
                           }
                       });

    return nearest;
}

void GetFlameLeviathanTowerHazards(FlameLeviathanSight& sight, Unit* from, uint32 towerMask, float radius,
                                   std::vector<Unit*>& out)
{
    out.clear();
    if (!from)
        return;

    ForEachTowerHazard(sight, towerMask,
                       [&](Unit* hazard)
                       {
                           if (from->GetExactDist2d(hazard) <= radius)
                               out.push_back(hazard);
                       });
}
}
