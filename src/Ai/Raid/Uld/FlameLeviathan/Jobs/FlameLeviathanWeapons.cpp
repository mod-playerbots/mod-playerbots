/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanWeapons.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanCrew.h"
#include "FlameLeviathanFuel.h"
#include "FlameLeviathanPosts.h"
#include "FlameLeviathanRam.h"
#include "FlameLeviathanStations.h"
#include "FlameLeviathanTargets.h"
#include "FlameLeviathanVents.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "UldScripts.h"
#include <algorithm>

namespace UldFlameLeviathan
{
namespace
{
bool ThrowPassenger(Player* bot)
{
    Unit* boss = Boss(bot);
    Unit* hull = bot->GetVehicleBase();
    if (!boss || !boss->IsInCombat() || IsShutdown(boss) || IsChased(bot))
        return false;

    if (hull->IsNonMeleeSpellCast(false, true, true))
        return true;

    Player* passenger = CatapultPassenger(hull);
    Position const aim = ThrowAim(boss);
    float const dist = hull->GetExactDist2d(aim);
    if (!passenger || dist > ULDUAR_FL_THROW_MAX_RANGE)
        return false;

    if (hull->isMoving())
    {
        hull->StopMoving();
        return true;
    }

    if (!hull->HasInArc(ULDUAR_FL_THROW_FACING_ARC, &aim))
    {
        hull->SetFacingTo(hull->GetAngle(&aim));
        return true;
    }

    if (!AiOf(bot)->CastVehicleSpell(SPELL_FL_THROW_PASSENGER, aim.GetPositionX(), aim.GetPositionY(),
                                     aim.GetPositionZ()))
        return false;

    Spell* throwing = hull->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return throwing && throwing->m_spellInfo->Id == SPELL_FL_THROW_PASSENGER;
}

bool FireDemolisher(Player* bot, Unit* target)
{
    Unit* hull = bot->GetVehicleBase();
    bool const onBoss = target && target->GetEntry() == NPC_FLAME_LEVIATHAN;
    Aura* own = onBoss ? TrackBarrels(bot, target) : nullptr;
    if (hull->HasAura(SPELL_FL_PASSENGER_LOADED))
        return ThrowPassenger(bot);

    if (!target)
        return false;

    if (Shoot(bot, SPELL_FL_HURL_BOULDER,
              FrozenVehicle(bot, ULDUAR_FL_HURL_BOULDER_MIN_RANGE, ULDUAR_FL_HURL_BOULDER_MAX_RANGE)))
        return true;

    std::vector<uint32>& inFlight = Mine(bot).barrels.inFlight;
    uint32 const landed = own ? own->GetStackAmount() : 0;
    bool wantBarrel = false;
    if (onBoss)
    {
        uint32 const energy = hull->GetPower(POWER_ENERGY);
        uint32 const stacks = std::min<uint32>(landed + inFlight.size(), ULDUAR_FL_PYRITE_MAX_STACKS);
        uint32 const reserve = stacks ? PyriteReserve(hull, target) : 0;
        bool const burst =
            stacks < ULDUAR_FL_PYRITE_MAX_STACKS && energy >= reserve + ULDUAR_FL_PYRITE_BARREL_COST;
        wantBarrel = energy >= ULDUAR_FL_PYRITE_BARREL_COST && (burst || PyriteRunsOut(bot, own));
    }

    if (wantBarrel && IsBarrelReady(hull) && Shoot(bot, SPELL_FL_HURL_PYRITE_BARREL, target))
    {
        inFlight.push_back(getMSTime());
        return true;
    }

    Unit* add = AddInCone(bot, ULDUAR_FL_RAM_CONE_RADIUS);
    if (add && FaceForCone(hull, add, ULDUAR_FL_RAM_CONE_HALF_ANGLE, ULDUAR_FL_RAM_CONE_RADIUS) &&
        Shoot(bot, SPELL_FL_DEMOLISHER_RAM, add, ULDUAR_FL_DEMOLISHER_RAM_COOLDOWN_MS))
        return true;

    if (!wantBarrel &&
        Shoot(bot, SPELL_FL_HURL_BOULDER, BestAdd(bot, ULDUAR_FL_HURL_BOULDER_MIN_RANGE,
                                                  ULDUAR_FL_HURL_BOULDER_MAX_RANGE, ULDUAR_FL_CANNON_SPLASH)))
        return true;

    return Shoot(bot, SPELL_FL_HURL_BOULDER, target);
}

bool WaitInCatapult(Player* bot)
{
    uint32& sinceMs = Mine(bot).catapultSinceMs;
    if (!sinceMs)
        sinceMs = getMSTime();

    bool const engaged = Engaged(bot);
    bool const stunned = IsShutdown(Boss(bot));
    bool const chased = IsChased(bot);
    if (engaged && !stunned && chased && PassengerOf(GunOf(bot->GetVehicleBase()), 0))
    {
        sinceMs = getMSTime();
        return false;
    }

    if (engaged && !stunned && !chased && getMSTimeDiff(sinceMs, getMSTime()) < ULDUAR_FL_CATAPULT_WAIT_MS)
        return false;

    sinceMs = 0;
    Unit* demolisher = bot->GetVehicleBase();
    if (!LeaveVehicle(bot))
        return false;

    if (engaged)
        demolisher->HandleSpellClick(bot);

    return true;
}

bool IsGrabInFlight(Player* bot)
{
    FlameLeviathanMine& mine = Mine(bot);
    if (!mine.grabMs)
        return false;

    uint32 const since = getMSTimeDiff(mine.grabMs, getMSTime());
    if (since < mine.grabFlightMs)
        return true;

    Unit* crate = since < ULDUAR_FL_GRAB_HOLD_MAX_MS ? AiOf(bot)->GetUnit(mine.grabbedCrate) : nullptr;
    if (crate && crate->IsAlive() && !crate->GetVehicle())
        return true;

    mine.grabMs = 0;
    return false;
}

bool LoadIntoCatapult(Player* bot, bool& held)
{
    CatapultCall const call = CatapultTurn(bot);
    uint32& waitMs = Mine(bot).turnWaitMs;
    uint32 const now = getMSTime();
    if (call != CatapultCall::Wait)
        waitMs = 0;
    else if (!waitMs)
        waitMs = now;

    if (call == CatapultCall::No ||
        (call == CatapultCall::Wait && getMSTimeDiff(waitMs, now) < ULDUAR_FL_CATAPULT_TURN_WAIT_MS))
        return false;

    Unit* demolisher = HullOf(bot);
    held = IsGrabInFlight(bot);
    if (held || !AiOf(bot)->CastVehicleSpell(SPELL_FL_LOAD_INTO_CATAPULT, bot->GetVehicleBase()) ||
        !demolisher->HasAura(SPELL_FL_LOAD_INTO_CATAPULT, bot->GetGUID()))
        return false;

    ClaimSeat(bot, demolisher);
    return true;
}

bool GrabCrate(Player* bot)
{
    FlameLeviathanMine& mine = Mine(bot);
    FlameLeviathanState const* state = StateOf(bot);
    Unit* gun = bot->GetVehicleBase();
    Unit* demolisher = HullOf(bot);
    auto const onCooldown = [gun] { return !gun->GetCharmInfo() || OnGlobalCooldown(gun, SPELL_FL_GRAB_CRATE); };

    bool contested = false;
    if (state && HasCrateRoom(*state, bot, demolisher) && !onCooldown())
    {
        uint32 const now = getMSTime();
        bool const yielded = mine.crateYieldMs && getMSTimeDiff(mine.crateYieldMs, now) >= ULDUAR_FL_CRATE_YIELD_MS;
        std::vector<Player*> const owed = CratesOwedTo(*state, bot, demolisher);
        for (Unit* crate : FreeCrates(bot))
        {
            auto const inReach = [crate](Player* gunner)
            { return crate->GetDistance(gunner) < ULDUAR_FL_CRATE_GRAB_RANGE; };
            if (!inReach(bot))
                continue;

            bool const theirs = std::ranges::any_of(owed, inReach);
            contested |= theirs;
            uint32 const flightMs =
                static_cast<uint32>(crate->GetExactDist(bot) / ULDUAR_FL_GRAB_CRATE_SPEED * IN_MILLISECONDS);
            if ((theirs && !yielded) || !Shoot(bot, SPELL_FL_GRAB_CRATE, crate))
                continue;

            mine.grabbedCrate = crate->GetGUID();
            mine.grabMs = getMSTime();
            mine.grabFlightMs = flightMs + ULDUAR_FL_GRAB_LAND_SLACK_MS;
            mine.crateYieldMs = 0;
            if (onCooldown())
                TakeCrate(bot, demolisher, crate, flightMs);

            return true;
        }

        if (contested && !mine.crateYieldMs)
            mine.crateYieldMs = now;
    }

    if (!contested)
        mine.crateYieldMs = 0;

    return false;
}

bool ShootLift(Player* bot)
{
    if (bot->GetVehicleBase()->GetSpellHistory()->HasCooldown(SPELL_FL_ANTI_AIR_ROCKET))
        return false;

    std::optional<FlameLeviathanLiftShot> const shot = Mechanolift(bot);
    PlayerbotAI* botAI = AiOf(bot);
    if (!shot || !botAI->CanCastVehicleSpell(SPELL_FL_ANTI_AIR_ROCKET, shot->lift) ||
        !botAI->CastVehicleSpell(SPELL_FL_ANTI_AIR_ROCKET, shot->aim.GetPositionX(), shot->aim.GetPositionY(),
                                 shot->aim.GetPositionZ()))
        return false;

    ObjectGuid const guid = shot->lift->GetGUID();
    StartCooldown(bot->GetVehicleBase(), SPELL_FL_ANTI_AIR_ROCKET, ULDUAR_FL_ANTI_AIR_ROCKET_COOLDOWN_MS);
    Mine(bot).rockets[guid] = {getMSTime(), shot->flightMs + ULDUAR_FL_ANTI_AIR_ROCKET_LAND_SLACK_MS};
    return true;
}

bool FireDemolisherGun(Player* bot, Unit* target)
{
    if (IsToldToLeave(bot))
        return LeaveVehicle(bot);

    Unit* demolisher = HullOf(bot);
    if (IsChased(bot) && !demolisher->HasAura(SPELL_FL_INCREASED_SPEED) &&
        CastOnSelf(bot, SPELL_FL_INCREASED_SPEED, ULDUAR_FL_INCREASED_SPEED_COST, ULDUAR_FL_SPEED_RECAST_MS) &&
        demolisher->HasAura(SPELL_FL_INCREASED_SPEED))
        return true;

    bool loadHeld = false;
    if (LoadIntoCatapult(bot, loadHeld))
        return true;

    if (loadHeld)
        Mine(bot).crateYieldMs = 0;
    else if (GrabCrate(bot))
        return true;

    return Shoot(bot, SPELL_FL_MORTAR, FrozenVehicle(bot, 0.0f, ULDUAR_FL_MORTAR_MAX_RANGE),
                 ULDUAR_FL_MORTAR_COOLDOWN_MS) ||
           ShootLift(bot) ||
           Shoot(bot, SPELL_FL_MORTAR, BestAdd(bot, 0.0f, ULDUAR_FL_MORTAR_MAX_RANGE, ULDUAR_FL_MORTAR_SPLASH),
                 ULDUAR_FL_MORTAR_COOLDOWN_MS) ||
           Shoot(bot, SPELL_FL_MORTAR, target, ULDUAR_FL_MORTAR_COOLDOWN_MS);
}

bool RamAhead(Player* bot, Unit* target)
{
    Unit* hull = bot->GetVehicleBase();
    bool const reserve = IsVentReserve(bot);
    uint32 needed = ULDUAR_FL_RAM_COST;
    if (!IsShutdown(Boss(bot)))
    {
        if (IsVentInterrupter(bot))
            needed += ULDUAR_FL_ELECTROSHOCK_COST;
        if (reserve || IsPursued(bot))
            needed += ULDUAR_FL_STEAM_RUSH_COST;
    }

    if (hull->GetPower(POWER_ENERGY) < needed)
        return false;

    Unit* add = AddInCone(bot, ULDUAR_FL_RAM_CONE_RADIUS);
    Unit* shot = add ? add : target;
    if (!shot)
        return false;

    auto const aim = reserve || (!add && CornerPost(bot)) ? InCone : FaceForCone;
    return aim(hull, shot, ULDUAR_FL_RAM_CONE_HALF_ANGLE, ULDUAR_FL_RAM_CONE_RADIUS) && Shoot(bot, SPELL_FL_RAM, shot);
}

bool FireSiegeCannon(Player* bot, Unit* target)
{
    Unit* cannon = bot->GetVehicleBase();
    Unit* siege = HullOf(bot);
    if (IsPursued(bot) && !siege->HasAura(SPELL_FL_SHIELD_GENERATOR) &&
        CastOnSelf(bot, SPELL_FL_SHIELD_GENERATOR, 0, ULDUAR_FL_SHIELD_GENERATOR_COOLDOWN_MS) &&
        siege->HasAura(SPELL_FL_SHIELD_GENERATOR))
        return true;

    uint32 const energy = cannon->GetPower(POWER_ENERGY);
    if (energy < ULDUAR_FL_FIRE_CANNON_COST)
        return false;

    auto const shootAdd = [bot](std::optional<Position> const& post)
    {
        Unit* add = BestAdd(bot, ULDUAR_FL_FIRE_CANNON_MIN_RANGE, ULDUAR_FL_FIRE_CANNON_MAX_RANGE,
                            ULDUAR_FL_CANNON_SPLASH, post);
        return Shoot(bot, SPELL_FL_FIRE_CANNON, add);
    };
    Player* driver = PlayerIn(siege, 0);
    std::optional<uint8> const corner = driver ? CornerPost(driver) : std::nullopt;
    if ((corner && shootAdd(CornerPostPoint(*corner))) || shootAdd(std::nullopt))
        return true;

    FlameLeviathanState const* state = StateOf(bot);
    bool const pooling = target && target->GetEntry() == NPC_FLAME_LEVIATHAN && state && state->pull.shutdownSoon &&
                         energy < ULDUAR_FL_FIRE_CANNON_POOL;
    return !pooling && Shoot(bot, SPELL_FL_FIRE_CANNON, target);
}

bool HealPassenger(Player* bot)
{
    Unit* chopper = bot->GetVehicleBase();
    Player* passenger = ChopperPassenger(chopper);
    if (!passenger || !passenger->IsAlive() || passenger->HasAura(SPELL_FL_FIRST_AID_KIT) ||
        passenger->GetHealthPct() >= ULDUAR_FL_FIRST_AID_KIT_HEALTH_PCT ||
        chopper->GetSpellHistory()->HasCooldown(SPELL_FL_FIRST_AID_KIT))
        return false;

    bool const healed = AiOf(bot)->CastVehicleSpell(SPELL_FL_FIRST_AID_KIT, chopper) &&
                        passenger->HasAura(SPELL_FL_FIRST_AID_KIT);
    StartCooldown(chopper, SPELL_FL_FIRST_AID_KIT,
                  healed ? ULDUAR_FL_FIRST_AID_KIT_COOLDOWN_MS : ULDUAR_FL_FIRST_AID_KIT_RETRY_MS);
    return healed;
}

bool FireChopper(Player* bot, Unit* target)
{
    Unit* chopper = bot->GetVehicleBase();
    if (HealPassenger(bot))
        return true;

    if (target && !chopper->HasInArc(float(M_PI) / 2.0f, target) &&
        CastOnSelf(bot, SPELL_FL_TAR, 0, ULDUAR_FL_TAR_COOLDOWN_MS))
        return true;

    if (chopper->GetPower(POWER_ENERGY) < ULDUAR_FL_SONIC_HORN_COST)
        return false;

    Unit* add = IsTarLead(bot) ? nullptr : AddInCone(bot, ULDUAR_FL_SONIC_HORN_CONE_RADIUS);
    Unit* shot = add ? add : target;
    return shot &&
           FaceForCone(chopper, shot, ULDUAR_FL_SONIC_HORN_CONE_HALF_ANGLE, ULDUAR_FL_SONIC_HORN_CONE_RADIUS) &&
           Shoot(bot, SPELL_FL_SONIC_HORN, shot);
}

bool RideChopper(Player* bot)
{
    if (!Engaged(bot))
        return !RidesAsSpare(bot) && LeaveVehicle(bot);

    if (IsToldToLeave(bot))
        return LeaveVehicle(bot);

    Unit* demolisher = FerryTarget(bot);
    if (!demolisher || !IsGunnerless(demolisher) ||
        bot->GetVehicleBase()->GetExactDist2d(demolisher) > ULDUAR_FL_FERRY_HOP_DIST || !LeaveVehicle(bot))
        return false;

    demolisher->HandleSpellClick(bot);
    return true;
}
}

bool UseVehicle(Player* bot)
{
    Unit* base = bot->GetVehicleBase();
    if (!base)
        return false;

    Seat const seat = SeatOf(bot);
    if (seat != Seat::Catapult)
        Mine(bot).catapultSinceMs = 0;

    if (seat != Seat::DemolisherGunner)
    {
        Mine(bot).turnWaitMs = 0;
        Mine(bot).crateYieldMs = 0;
    }

    Unit* target = WeaponTarget(bot);
    switch (base->GetEntry())
    {
        case NPC_SALVAGED_DEMOLISHER:
            return IsDriver(bot) ? FireDemolisher(bot, target) : seat == Seat::Catapult && WaitInCatapult(bot);
        case NPC_SALVAGED_DEMOLISHER_TURRET:
            return FireDemolisherGun(bot, target);
        case NPC_SALVAGED_SIEGE_ENGINE:
            return RamAhead(bot, target);
        case NPC_SALVAGED_SIEGE_ENGINE_TURRET:
            return FireSiegeCannon(bot, target);
        case NPC_VEHICLE_CHOPPER:
            return IsDriver(bot) ? FireChopper(bot, target) : RideChopper(bot);
        default:
            return false;
    }
}
}
