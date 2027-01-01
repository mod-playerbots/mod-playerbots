/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BTVALUECONTEXT_H
#define PLAYERBOTS_BTVALUECONTEXT_H

#include "BTHelpers.h"
#include "NamedObjectContext.h"
#include "ObjectGuid.h"
#include "Value.h"
#include <vector>

// Trash

class SistersOfPleasureValue : public CalculatedValue<GuidVector>
{
public:
    SistersOfPleasureValue(PlayerbotAI* botAI)
        : CalculatedValue<GuidVector>(
            botAI, "sisters of pleasure", BtHelpers::SISTER_OF_PLEASURE_CACHE_INTERVAL_MS) {}

protected:
    GuidVector Calculate() override { return BtHelpers::FindSisterOfPleasureGuids(bot); }
};

class ShadowmoonReaversValue : public CalculatedValue<GuidVector>
{
public:
    ShadowmoonReaversValue(PlayerbotAI* botAI)
        : CalculatedValue<GuidVector>(
            botAI, "shadowmoon reavers", BtHelpers::SHADOWMOON_REAVER_CACHE_INTERVAL_MS) {}

protected:
    GuidVector Calculate() override { return BtHelpers::FindShadowmoonReaverGuids(botAI); }
};

// Supremus

class SupremusHazardsValue : public CalculatedValue<std::vector<BtHelpers::SupremusHazard>>
{
public:
    SupremusHazardsValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<BtHelpers::SupremusHazard>>(
            botAI, "supremus hazards", BtHelpers::SUPREMUS_HAZARD_CACHE_INTERVAL_MS) {}

protected:
    std::vector<BtHelpers::SupremusHazard> Calculate() override
    {
        return BtHelpers::FindSupremusHazards(bot);
    }
};

// Gurtogg Bloodboil

class GurtoggBloodboilSecondTankThreatValue : public FloatCalculatedValue
{
public:
    GurtoggBloodboilSecondTankThreatValue(PlayerbotAI* botAI)
        : FloatCalculatedValue(
            botAI, "gurtogg bloodboil second tank threat",
            BtHelpers::GURTOGG_TANK_THREAT_CACHE_INTERVAL_MS) {}

protected:
    float Calculate() override { return BtHelpers::FindGurtoggSecondTankThreat(bot); }
};

// Illidan Stormrage <The Betrayer>

class IllidanStormrageInfectedPlayersValue : public CalculatedValue<GuidVector>
{
public:
    IllidanStormrageInfectedPlayersValue(PlayerbotAI* botAI)
        : CalculatedValue<GuidVector>(
            botAI, "illidan stormrage infected players",
            BtHelpers::ILLIDAN_INFECTED_PLAYER_CACHE_INTERVAL_MS) {}

protected:
    GuidVector Calculate() override { return BtHelpers::FindInfectedPlayerGuids(bot); }
};

class IllidanStormrageTrapHuntersValue : public CalculatedValue<GuidVector>
{
public:
    IllidanStormrageTrapHuntersValue(PlayerbotAI* botAI)
        : CalculatedValue<GuidVector>(
            botAI, "illidan stormrage trap hunters",
            BtHelpers::ILLIDAN_TRAP_HUNTER_CACHE_INTERVAL_MS) {}

protected:
    GuidVector Calculate() override { return BtHelpers::FindIllidanTrapHunterGuids(bot); }
};

class RaidBlackTempleValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidBlackTempleValueContext()
    {
        Register<SistersOfPleasureValue>("sisters of pleasure");
        Register<ShadowmoonReaversValue>("shadowmoon reavers");
        Register<SupremusHazardsValue>("supremus hazards");
        Register<GurtoggBloodboilSecondTankThreatValue>("gurtogg bloodboil second tank threat");
        Register<IllidanStormrageInfectedPlayersValue>("illidan stormrage infected players");
        Register<IllidanStormrageTrapHuntersValue>("illidan stormrage trap hunters");
    }
};

#endif
