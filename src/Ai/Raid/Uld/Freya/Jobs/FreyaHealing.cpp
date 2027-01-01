/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaHealing.h"
#include "FreyaHazards.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_TANK_HEAL_REACH_MARGIN = 3.0f;
constexpr float ULDUAR_FREYA_TANK_HEAL_RING_STEP = 6.0f;
constexpr uint32 ULDUAR_FREYA_TANK_HEAL_GRACE_MS = 5000;
constexpr int RING_TURNS = 8;

float HealReach() { return sPlayerbotAIConfig.HealDistance - ULDUAR_FREYA_TANK_HEAL_REACH_MARGIN; }

std::unordered_map<ObjectGuid, ObjectGuid> PickHealers(std::vector<Player*> const& held,
                                                       std::vector<Player*> const& healers)
{
    std::unordered_map<ObjectGuid, ObjectGuid> picks;
    for (Player* tank : held)
    {
        Player* nearest = Lowest(
            healers,
            [&](Player* healer) { return AiOf(healer) && !CannotWalk(healer) && !picks.count(healer->GetGUID()); },
            [tank](Player* healer)
            { return std::pair(healer->GetExactDist2d(tank), healer->GetGUID().GetRawValue()); });
        bool const covered = std::ranges::any_of(
            healers, [&](Player* healer)
            { return healer != nearest && healer->GetExactDist2d(tank) <= sPlayerbotAIConfig.HealDistance; });
        if (nearest && !covered)
            picks[nearest->GetGUID()] = tank->GetGUID();
    }
    return picks;
}

bool Usable(Player* bot, Player* tank, Position const& spot, Hazards const& hazards)
{
    return tank->GetExactDist2d(spot) <= HealReach() + CONTACT_DISTANCE && Clear(spot, hazards) &&
           WalkKeepsOff(*bot, spot, hazards);
}

Position HealStand(Player* bot, Player* tank, Hazards const& hazards)
{
    float const bearing = tank->GetAngle(bot);
    for (float radius = HealReach(); radius >= ULDUAR_FREYA_LASHER_CAMP_STANDOFF;
         radius -= ULDUAR_FREYA_TANK_HEAL_RING_STEP)
        for (int step = 0; step <= RING_TURNS; ++step)
            for (int const side : {1, -1})
            {
                if (side < 0 && step % RING_TURNS == 0)
                    continue;

                Point const at = Ahead(At(tank), bearing + side * step * RAID_PI / RING_TURNS, radius);
                Position const raw(at.x, at.y, tank->GetPositionZ());
                if (!Clear(raw, hazards))
                    continue;

                Position const spot = EncounterHelpers::ValidateFloorPoint(bot, raw);
                if (Usable(bot, tank, spot, hazards) &&
                    tank->IsWithinLOS(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()))
                    return spot;
            }

    return Position();
}
}

bool IsTankHealer(Player* bot) { return ViewOf(bot).heal && !ViewOf(bot).tank; }

void UpdateTankHeal(FreyaTankHealState& heal, Player* bot)
{
    uint32 const now = getMSTime();
    if (heal.scanMs == now)
        return;

    heal.scanMs = now;
    std::vector<Player*> held;
    std::vector<Player*> healers;
    if (!Lashers(bot).empty())
        for (Player* member : LivingRaiders(bot))
        {
            if (PlayerbotAI::IsTank(member))
                held.push_back(member);
            else if (PlayerbotAI::IsHeal(member))
                healers.push_back(member);
        }

    for (Player* tank : held)
        if (std::ranges::any_of(Lashers(bot), [tank](Unit* lasher) { return lasher->GetVictim() == tank; }))
            heal.lasherMs[tank->GetGUID()] = now;

    std::erase_if(heal.lasherMs, [now](auto const& seen)
                  { return getMSTimeDiff(seen.second, now) > ULDUAR_FREYA_TANK_HEAL_GRACE_MS; });
    std::erase_if(held, [&heal](Player* tank) { return !heal.lasherMs.count(tank->GetGUID()); });
    std::ranges::sort(held, {}, [](Player* tank) { return tank->GetGUID().GetRawValue(); });

    std::unordered_map<ObjectGuid, ObjectGuid> const picks = PickHealers(held, healers);
    std::vector<ObjectGuid> released;
    for (auto const& entry : heal.healers)
        if (!picks.count(entry.first))
            released.push_back(entry.first);

    for (ObjectGuid const& healer : released)
        heal.healers.erase(healer);

    for (auto const& [healer, tank] : picks)
        heal.healers[healer] = tank;
}

Player* TankToHeal(Player* bot)
{
    FreyaTankHealState const* heal = IsTankHealer(bot) ? TankHealStateOf(bot) : nullptr;
    if (!heal)
        return nullptr;

    auto const pick = heal->healers.find(bot->GetGUID());
    Player* tank = pick != heal->healers.end() ? ObjectAccessor::GetPlayer(*bot, pick->second) : nullptr;
    return tank && tank->IsAlive() && tank->IsInMap(bot) ? tank : nullptr;
}

Player* TankOutOfHealReach(Player* bot)
{
    Player* tank = CannotWalk(bot) ? nullptr : TankToHeal(bot);
    return tank && bot->GetExactDist2d(tank) > sPlayerbotAIConfig.HealDistance &&
                   LowLashers(bot, ULDUAR_FREYA_DETONATE_RADIUS, ULDUAR_FREYA_DETONATE_RADIUS).empty()
               ? tank
               : nullptr;
}

bool WalkToTank(RaidWalkAction& walk, Player* bot)
{
    Player* tank = TankOutOfHealReach(bot);
    if (!tank)
        return false;

    FreyaHop& hop = MemoryOf(bot).tankHeal;
    if (bot->IsMovementPreventedByCasting())
        return Drop(hop);

    Hazards hazards = Pools(bot, bot->GetExactDist2d(tank) + HealReach());
    for (Unit* lasher : Lashers(bot))
        if (lasher->GetVictim() != bot)
            hazards.emplace_back(lasher->GetPosition(), ULDUAR_FREYA_LASHER_CAMP_STANDOFF);

    bool const usable = Latched(hop) && Booked(walk, hop) && Usable(bot, tank, hop.spot, hazards);
    return WalkOn(walk, bot, hop, usable, [&] { return HealStand(bot, tank, hazards); });
}
}
