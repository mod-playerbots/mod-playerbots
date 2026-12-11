/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaHealing.h"

#include "FreyaHazards.h"
#include "FreyaLashers.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <unordered_map>
#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
namespace
{
float FreyaTankHealReach() { return sPlayerbotAIConfig.HealDistance - ULDUAR_FREYA_TANK_HEAL_REACH_MARGIN; }

bool ClearOfFreyaTankHealHazards(Position const& spot, std::vector<HazardCircle> const& hazards)
{
    for (HazardCircle const& hazard : hazards)
        if (hazard.first.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < hazard.second)
            return false;

    return true;
}

bool FreyaTankHealWalkClear(Position const& from, Position const& spot, std::vector<HazardCircle> const& hazards)
{
    for (HazardCircle const& hazard : hazards)
    {
        float const start = hazard.first.GetExactDist2d(from.GetPositionX(), from.GetPositionY());
        float const keep = start < hazard.second ? std::max(0.0f, start - CONTACT_DISTANCE) : hazard.second;
        if (SegmentCrossesCircle(from, spot, HazardCircle(hazard.first, keep)))
            return false;
    }

    return true;
}
}

bool IsFreyaTankHealer(Player* player)
{
    return player && PlayerbotAI::IsHeal(player) && !PlayerbotAI::IsTank(player);
}

void UpdateFreyaTankHeal(FreyaTankHealState& heal, Player* bot, FreyaWaveState const& wave)
{
    uint32 const now = getMSTime();
    if (heal.scanMs == now)
        return;

    heal.scanMs = now;

    std::vector<Player*> tanks;
    std::vector<Player*> healers;
    Group* group = bot->GetGroup();
    if (group && !wave.detonatingLashers.empty())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
                continue;

            if (PlayerbotAI::IsTank(member))
                tanks.push_back(member);
            else if (PlayerbotAI::IsHeal(member))
                healers.push_back(member);
        }
    }

    for (Player* tank : tanks)
    {
        for (Unit* lasher : wave.detonatingLashers)
        {
            if (lasher->GetVictim() == tank)
            {
                heal.lasherMs[tank->GetGUID()] = now;
                break;
            }
        }
    }

    for (auto it = heal.lasherMs.begin(); it != heal.lasherMs.end();)
        it = getMSTimeDiff(it->second, now) > ULDUAR_FREYA_TANK_HEAL_GRACE_MS ? heal.lasherMs.erase(it)
                                                                             : std::next(it);

    std::vector<Player*> held;
    for (Player* tank : tanks)
        if (heal.lasherMs.count(tank->GetGUID()))
            held.push_back(tank);

    std::sort(held.begin(), held.end(), [](Player* a, Player* b) { return a->GetGUID() < b->GetGUID(); });

    float const range = sPlayerbotAIConfig.HealDistance;
    std::unordered_map<ObjectGuid, ObjectGuid> picks;
    for (Player* tank : held)
    {
        Player* nearest = nullptr;
        float nearestGap = 0.0f;
        for (Player* healer : healers)
        {
            if (!GET_PLAYERBOT_AI(healer) || FreyaBotCannotWalk(healer) || picks.count(healer->GetGUID()))
                continue;

            float const gap = healer->GetExactDist2d(tank);
            if (!nearest || gap < nearestGap || (gap == nearestGap && healer->GetGUID() < nearest->GetGUID()))
            {
                nearest = healer;
                nearestGap = gap;
            }
        }

        if (!nearest)
            continue;

        bool const covered = std::any_of(healers.begin(), healers.end(), [nearest, tank, range](Player* healer)
                                         { return healer != nearest && healer->GetExactDist2d(tank) <= range; });
        if (!covered)
            picks[nearest->GetGUID()] = tank->GetGUID();
    }

    std::vector<ObjectGuid> released;
    for (auto const& entry : heal.healers)
        if (!picks.count(entry.first))
            released.push_back(entry.first);

    for (ObjectGuid const& healer : released)
        heal.healers.erase(healer);

    for (auto const& [healer, tank] : picks)
        heal.healers[healer] = tank;
}

Player* GetFreyaTankToHeal(PlayerbotAI* botAI, Player* bot)
{
    if (!IsFreyaTankHealer(bot))
        return nullptr;

    FreyaTankHealState const* heal = FreyaTankHealStateOf(botAI);
    if (!heal)
        return nullptr;

    auto const pick = heal->healers.find(bot->GetGUID());
    if (pick == heal->healers.end())
        return nullptr;

    Player* tank = ObjectAccessor::GetPlayer(*bot, pick->second);
    return tank && tank->IsAlive() && tank->IsInMap(bot) ? tank : nullptr;
}

std::vector<HazardCircle> GetFreyaTankHealHazards(PlayerbotAI* botAI, Player* tank)
{
    Player* bot = botAI->GetBot();
    float const search = bot->GetExactDist2d(tank) + FreyaTankHealReach();

    std::vector<HazardCircle> hazards =
        BuildFreyaEscapeHazards(GetFreyaNatureBombPositions(bot, search), GetFreyaSunBeamPositions(botAI, search));

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);
    for (Unit* lasher : state.detonatingLashers)
        if (lasher->GetVictim() != bot)
            hazards.emplace_back(lasher->GetPosition(), ULDUAR_FREYA_LASHER_CAMP_STANDOFF);

    return hazards;
}

bool IsFreyaTankHealSpotUsable(Player* bot, Player* tank, Position const& spot,
                               std::vector<HazardCircle> const& hazards)
{
    return tank->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) <= FreyaTankHealReach() + CONTACT_DISTANCE &&
           ClearOfFreyaTankHealHazards(spot, hazards) && FreyaTankHealWalkClear(bot->GetPosition(), spot, hazards);
}

Position GetFreyaTankHealSpot(PlayerbotAI* botAI, Player* tank, std::vector<HazardCircle> const& hazards)
{
    Player* bot = botAI->GetBot();
    float const bearing = tank->GetAngle(bot->GetPositionX(), bot->GetPositionY());
    int const steps = static_cast<int>(std::lround(static_cast<float>(M_PI) / ULDUAR_FREYA_SWEEP_ANGLE_STEP));

    for (float radius = FreyaTankHealReach(); radius >= ULDUAR_FREYA_LASHER_CAMP_STANDOFF;
         radius -= ULDUAR_FREYA_TANK_HEAL_RING_STEP)
    {
        for (int step = 0; step <= steps; ++step)
        {
            for (int const side : {1, -1})
            {
                if (side < 0 && (step == 0 || step == steps))
                    continue;

                float const angle = bearing + static_cast<float>(side * step) * ULDUAR_FREYA_SWEEP_ANGLE_STEP;
                Position const raw(tank->GetPositionX() + std::cos(angle) * radius,
                                   tank->GetPositionY() + std::sin(angle) * radius, tank->GetPositionZ(), 0.0f);
                if (!ClearOfFreyaTankHealHazards(raw, hazards))
                    continue;

                Position const spot = ValidateFloorPoint(bot, raw);
                if (!IsFreyaTankHealSpotUsable(bot, tank, spot, hazards) ||
                    !tank->IsWithinLOS(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()))
                    continue;

                return spot;
            }
        }
    }

    return Position();
}

bool IsFreyaTankHealWalkDue(PlayerbotAI* botAI, Player* bot)
{
    if (FreyaBotCannotWalk(bot))
        return false;

    Player* tank = GetFreyaTankToHeal(botAI, bot);
    if (!tank || bot->GetExactDist2d(tank) <= sPlayerbotAIConfig.HealDistance)
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    return GetFreyaLowLasherPositions(botAI, state, ULDUAR_FREYA_LASHER_BAIL_PCT, ULDUAR_FREYA_DETONATE_RADIUS).empty();
}
}
