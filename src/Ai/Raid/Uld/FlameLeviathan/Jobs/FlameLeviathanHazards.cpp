/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanHazards.h"
#include "Creature.h"
#include "Map.h"
#include <algorithm>

namespace UldFlameLeviathan
{
namespace
{
uint32 TowerOf(Unit* hazard)
{
    switch (hazard->GetEntry())
    {
        case NPC_FL_THORIM_HAMMER_TARGET:
            return FL_TOWER_STORM;
        case NPC_FL_HODIRS_FURY_TARGET:
            return FL_TOWER_FROST;
        default:
            return FL_TOWER_FLAMES;
    }
}

std::vector<Unit*> Harmful(Player* bot, std::vector<Unit*> hazards, uint32 towers)
{
    FlameLeviathanState const* state = StateOf(bot);
    std::erase_if(hazards, [&](Unit* hazard)
                  {
                      uint32 const tower = TowerOf(hazard);
                      return !hazard->IsAlive() || !(tower & towers) ||
                             (tower == FL_TOWER_FROST && !(state && state->furyArmed.count(hazard->GetGUID())));
                  });
    return hazards;
}

std::vector<Unit*> TowerHazards(Player* bot, uint32 towers)
{
    return Harmful(bot,
                   Listed(bot, HazardsInSight(bot),
                          {NPC_FL_THORIM_HAMMER_TARGET, NPC_FL_MIMIRONS_INFERNO_TARGET, NPC_FL_MIMIRONS_INFERNO,
                           NPC_FL_HODIRS_FURY_TARGET}),
                   towers);
}
}

void TickHodirsFury(FlameLeviathanState& state, Player* bot)
{
    std::vector<ObjectGuid>& reticles = state.pull.furyReticles;
    if (reticles.size() < 2)
        for (Unit* reticle : Listed(bot, HazardsInSight(bot), {NPC_FL_HODIRS_FURY_TARGET}))
            if (!Has(reticles, reticle->GetGUID()))
                reticles.push_back(reticle->GetGUID());

    uint32 const now = getMSTime();
    for (ObjectGuid const& guid : reticles)
    {
        Creature* reticle = bot->GetMap()->GetCreature(guid);
        if (!reticle || !reticle->IsAlive() || !reticle->HasUnitState(UNIT_STATE_STUNNED))
        {
            state.pull.furyStunnedMs.erase(guid);
            state.furyArmed.erase(guid);
            continue;
        }

        uint32& stunnedMs = state.pull.furyStunnedMs.try_emplace(guid, now).first->second;
        if (getMSTimeDiff(stunnedMs, now) >= ULDUAR_FL_FURY_STUN_MS)
            stunnedMs = now;

        if (getMSTimeDiff(stunnedMs, now) >= ULDUAR_FL_FURY_ARMED_MS)
            state.furyArmed.erase(guid);
        else
            state.furyArmed.insert(guid);
    }
}

float HazardReach(Unit* hazard, Unit* hull)
{
    switch (TowerOf(hazard))
    {
        case FL_TOWER_FLAMES:
            return ULDUAR_FL_INFERNO_RADIUS + DEFAULT_WORLD_OBJECT_SIZE + hull->GetObjectSize();
        case FL_TOWER_FROST:
            return ULDUAR_FL_FURY_RADIUS;
        default:
            return ULDUAR_FL_HAMMER_RADIUS;
    }
}

Unit* HazardAtHull(Player* bot, uint32 strictTowers)
{
    Unit* hull = bot->GetVehicleBase();
    auto const gap = [hull](Unit* hazard) { return hull->GetExactDist2d(hazard) - HazardReach(hazard, hull); };
    return Lowest(TowerHazards(bot, FL_TOWER_ALL),
                  [&](Unit* hazard)
                  { return gap(hazard) < (TowerOf(hazard) & strictTowers ? 0.0f : ULDUAR_FL_TOWER_HAZARD_MARGIN); },
                  gap);
}

std::vector<Unit*> ArenaHazards(Player* bot)
{
    std::vector<Creature*> const spotted =
        ArenaCreatures(bot, {NPC_FL_THORIM_HAMMER_TARGET, NPC_FL_MIMIRONS_INFERNO_TARGET, NPC_FL_MIMIRONS_INFERNO,
                             NPC_FL_HODIRS_FURY_TARGET});
    return Harmful(bot, {spotted.begin(), spotted.end()}, FL_TOWER_ALL);
}

std::vector<Unit*> HazardsNear(Player* bot, uint32 towers, float radius)
{
    std::vector<Unit*> hazards = TowerHazards(bot, towers);
    std::erase_if(hazards,
                  [&](Unit* hazard) { return bot->GetVehicleBase()->GetExactDist2d(hazard) > radius; });
    return hazards;
}

bool LegClear(Unit* hull, Position const& from, Position const& to, std::vector<Unit*> const& hazards, float margin)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;
    return std::ranges::all_of(
        hazards,
        [&](Unit* hazard)
        {
            float const safe = HazardReach(hazard, hull) + margin;
            float const start = hazard->GetExactDist2d(from);
            if (start < safe)
                return hazard->GetExactDist2d(to) > start;

            float const along = lengthSq > 0.0f ? ((hazard->GetPositionX() - from.GetPositionX()) * dx +
                                                   (hazard->GetPositionY() - from.GetPositionY()) * dy) / lengthSq
                                                : 0.0f;
            float const at = std::clamp(along, 0.0f, 1.0f);
            return hazard->GetExactDist2d(from.GetPositionX() + at * dx, from.GetPositionY() + at * dy) >= safe;
        });
}

bool AheadClear(Unit* hull, Position const& goal, float upTo, std::vector<Unit*> const& hazards, float margin)
{
    float const yards = std::min(hull->GetExactDist2d(goal), upTo);
    return LegClear(hull, hull->GetPosition(), Toward(hull->GetPosition(), goal, yards), hazards, margin);
}

bool SpotClear(Unit* hull, Position const& spot, std::vector<Unit*> const& hazards, float margin)
{
    return LegClear(hull, spot, spot, hazards, margin);
}
}
