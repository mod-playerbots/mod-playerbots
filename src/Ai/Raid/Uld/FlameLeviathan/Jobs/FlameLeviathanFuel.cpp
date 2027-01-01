/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanFuel.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanRam.h"
#include "SpellAuras.h"
#include <algorithm>
#include <tuple>

namespace UldFlameLeviathan
{
namespace
{
uint32 EnergyDue(FlameLeviathanState const& state, Unit* demolisher)
{
    auto const crate = state.pull.crateFlights.find(demolisher->GetGUID());
    bool const flying = crate != state.pull.crateFlights.end() && crate->second.Flying();
    return demolisher->GetPower(POWER_ENERGY) + (flying ? ULDUAR_FL_CRATE_CREDIT : 0);
}

uint32 ThrowEnergy(Unit* demolisher)
{
    uint32 const pool = demolisher->GetMaxPower(POWER_ENERGY);
    return pool - std::min(pool, ULDUAR_FL_CATAPULT_FUEL_SLACK);
}
}

bool IsFuelledForThrow(Unit* demolisher)
{
    return demolisher && demolisher->GetPower(POWER_ENERGY) >= ThrowEnergy(demolisher);
}

bool HasCrateRoom(FlameLeviathanState const& state, Player* gunner, Unit* demolisher)
{
    uint32 const due = EnergyDue(state, demolisher);
    return due + ULDUAR_FL_CRATE_CREDIT <= demolisher->GetMaxPower(POWER_ENERGY) ||
           ((state.shutdown || state.catapultSlots) && due < ThrowEnergy(demolisher) &&
            IsNextToThrow(state, gunner));
}

bool WantsCrate(FlameLeviathanState const& state, Player* driver)
{
    Unit* demolisher = driver->GetVehicleBase();
    Player* gunner = PlayerIn(GunOf(demolisher), 0);
    return gunner && (demolisher->GetPower(POWER_ENERGY) <= ULDUAR_FL_STAND_LOW_FUEL ||
                      (state.catapultSlots && IsNextToThrow(state, gunner) &&
                       HasCrateRoom(state, gunner, demolisher)));
}

std::vector<Player*> CratesOwedTo(FlameLeviathanState const& state, Player* bot, Unit* demolisher)
{
    auto const rank = [&state](Player* gunner, Unit* hull)
    { return std::tuple(!IsNextToThrow(state, gunner), EnergyDue(state, hull), hull->GetGUID()); };

    auto const mine = rank(bot, demolisher);
    std::vector<Player*> owed = Raiders(bot);
    std::erase_if(owed, [&](Player* member)
                  {
                      if (member == bot || SeatOf(member) != Seat::DemolisherGunner || !IsCrewUsable(member))
                          return true;

                      Unit* hull = HullOf(member);
                      return !hull->IsAlive() || !HasCrateRoom(state, member, hull) || !(rank(member, hull) < mine);
                  });
    return owed;
}

uint32 PyriteReserve(Unit* demolisher, Unit* boss)
{
    if (IsShutdown(boss))
        return 0;

    return IsGunnerless(demolisher) ? ULDUAR_FL_PYRITE_REFRESH_RESERVE : ULDUAR_FL_PYRITE_GUNNER_RESERVE;
}

Aura* TrackBarrels(Player* driver, Unit* boss)
{
    FlameLeviathanBarrels& barrels = Mine(driver).barrels;
    std::vector<uint32>& inFlight = barrels.inFlight;
    Aura* own = boss->GetAura(SPELL_FL_BLUE_PYRITE_DOT, driver->GetVehicleBase()->GetGUID());
    uint8 const stacks = own ? own->GetStackAmount() : 0;
    int32 const duration = own ? own->GetDuration() : 0;
    uint32 const now = getMSTime();

    if (own && !inFlight.empty() &&
        (stacks > barrels.lastStacks || duration > barrels.lastDurationMs + ULDUAR_FL_PYRITE_LANDING_JUMP_MS))
    {
        barrels.leadMs = std::clamp<uint32>(getMSTimeDiff(inFlight.front(), now), ULDUAR_FL_PYRITE_FLIGHT_MIN_MS,
                                            ULDUAR_FL_PYRITE_FLIGHT_TIMEOUT_MS);
        std::size_t const landed =
            std::min<std::size_t>(std::max(int(stacks) - int(barrels.lastStacks), 1), inFlight.size());
        inFlight.erase(inFlight.begin(), inFlight.begin() + landed);
    }

    std::erase_if(inFlight,
                  [now](uint32 cast) { return getMSTimeDiff(cast, now) >= ULDUAR_FL_PYRITE_FLIGHT_TIMEOUT_MS; });

    barrels.lastStacks = stacks;
    barrels.lastDurationMs = duration;
    return own;
}

bool PyriteRunsOut(Player* driver, Aura* own)
{
    FlameLeviathanBarrels const& barrels = Mine(driver).barrels;
    return own && barrels.inFlight.empty() &&
           own->GetDuration() <= int32(barrels.leadMs + ULDUAR_FL_PYRITE_REFRESH_SLACK_MS);
}

bool IsBarrelReady(Unit* demolisher)
{
    return !demolisher->GetSpellHistory()->HasCooldown(SPELL_FL_HURL_PYRITE_BARREL) &&
           !OnGlobalCooldown(demolisher, SPELL_FL_HURL_PYRITE_BARREL);
}

bool BarrelCostsBoost(Player* driver)
{
    Player* gunner = PlayerIn(GunOf(driver->GetVehicleBase()), 0);
    if (!gunner || !IsChased(driver))
        return false;

    // a barrel drains the gunner's own bar too, and that one pays for the speed boost
    uint32 const energy = gunner->GetVehicleBase()->GetPower(POWER_ENERGY);
    return energy >= ULDUAR_FL_INCREASED_SPEED_COST &&
           energy < ULDUAR_FL_INCREASED_SPEED_COST + ULDUAR_FL_PYRITE_BARREL_COST;
}
}
