/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GormokSnobolds.h"

#include <list>
#include <string>
#include <utility>
#include <vector>

#include "Creature.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Unit.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float SNOBOLD_SEARCH_RADIUS = 200.0f;
constexpr float SNOBOLD_PICK_REACH_MARGIN = 2.0f;

enum class SnoboldRider : uint8
{
    Heal,
    Ranged,
    Melee,
    Tank
};

struct SnoboldCache
{
    uint32 instanceId = 0;
    uint32 memoMs = 0;
    bool memoValid = false;
    std::vector<ObjectGuid> guids;
};

std::vector<std::pair<Creature*, Player*>> GetRidingSnobolds(Player* bot)
{
    std::vector<std::pair<Creature*, Player*>> riding;
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return riding;

    thread_local SnoboldCache cache;
    uint32 const now = getMSTime();
    if (!cache.memoValid || cache.memoMs != now || cache.instanceId != bot->GetInstanceId())
    {
        cache.instanceId = bot->GetInstanceId();
        cache.memoMs = now;
        cache.memoValid = true;
        cache.guids.clear();

        std::list<Creature*> snobolds;
        bot->GetCreatureListWithEntryInGrid(snobolds, static_cast<uint32>(ToCNpcs::NPC_SNOBOLD_VASSAL),
                                            SNOBOLD_SEARCH_RADIUS);
        for (Creature const* snobold : snobolds)
            cache.guids.push_back(snobold->GetGUID());
    }

    for (ObjectGuid const& guid : cache.guids)
    {
        Creature* snobold = map->GetCreature(guid);
        if (!snobold || !snobold->IsAlive())
            continue;

        Unit* base = snobold->GetVehicleBase();
        Player* rider = base ? base->ToPlayer() : nullptr;
        if (rider && rider->IsAlive())
            riding.emplace_back(snobold, rider);
    }

    return riding;
}

SnoboldRider ClassifyRider(Player* rider)
{
    if (IsBeastsTank(rider))
        return SnoboldRider::Tank;
    if (PlayerbotAI::IsHeal(rider))
        return SnoboldRider::Heal;
    return PlayerbotAI::IsRanged(rider) ? SnoboldRider::Ranged : SnoboldRider::Melee;
}

bool IsRangedDpsOrHealer(PlayerbotAI* /*botAI*/, Player* bot)
{
    return !IsBeastsTank(bot) && (PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsRanged(bot));
}
}

bool IsCarryingSnobold(Player* bot)
{
    if (bot->HasAura(SPELL_SNOBOLLED))
        return true;

    for (auto const& [snobold, rider] : GetRidingSnobolds(bot))
        if (rider == bot)
            return true;

    return false;
}

Unit* GetGormokSnoboldPick(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (IsBeastsTank(bot) || PlayerbotAI::IsHeal(bot))
        return nullptr;

    bool const melee = !PlayerbotAI::IsRanged(bot);
    bool const gormokEngaged = GetEngagedBeast(botAI, NorthrendBeast::Gormok) != nullptr;
    bool const reachGated = gormokEngaged && !melee;
    float const range = botAI->GetRange("spell");
    Unit* current = reachGated ? botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;

    Creature* pick = nullptr;
    SnoboldRider pickRank = SnoboldRider::Tank;
    for (auto const& [snobold, rider] : GetRidingSnobolds(bot))
    {
        SnoboldRider const rank = ClassifyRider(rider);
        bool const meleeOnly = rank == SnoboldRider::Melee || rank == SnoboldRider::Tank;
        if (meleeOnly && reachGated)
            continue;

        if (reachGated &&
            !bot->IsWithinCombatRange(snobold, snobold == current ? range : range - SNOBOLD_PICK_REACH_MARGIN))
            continue;

        if (!pick || rank < pickRank || (rank == pickRank && snobold->GetGUID() < pick->GetGUID()))
        {
            pick = snobold;
            pickRank = rank;
        }
    }

    return pick;
}

Unit* GetGormokForSnoboldCarrier(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsRangedDpsOrHealer(botAI, bot))
        return nullptr;

    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    return gormok && IsCarryingSnobold(bot) ? gormok : nullptr;
}

Unit* GetGormokStompThreat(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsRangedDpsOrHealer(botAI, bot))
        return nullptr;

    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    if (!gormok || bot->GetExactDist2d(gormok) >= GORMOK_STOMP_TRIGGER)
        return nullptr;

    return IsCarryingSnobold(bot) ? nullptr : gormok;
}

Unit* GetGormokForStompCaster(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!IsRangedDpsOrHealer(botAI, bot))
        return nullptr;

    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    return gormok && !IsCarryingSnobold(bot) ? gormok : nullptr;
}
}
