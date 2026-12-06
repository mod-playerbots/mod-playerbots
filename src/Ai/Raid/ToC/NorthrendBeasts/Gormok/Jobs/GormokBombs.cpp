/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GormokBombs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <vector>

#include "Creature.h"
#include "GormokSnobolds.h"
#include "GormokState.h"
#include "InstanceScript.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "TemporarySummon.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float FIRE_BOMB_SEARCH_RADIUS = 200.0f;

constexpr std::array<NorthrendBeast, 4> ALL_BEASTS = {
    NorthrendBeast::Gormok, NorthrendBeast::Acidmaw, NorthrendBeast::Dreadscale, NorthrendBeast::Icehowl};

uint32 FireBombAge(Creature* bomb, FireBomb const& entry, uint32 now)
{
    if (TempSummon* summon = bomb->ToTempSummon())
    {
        uint32 const left = summon->GetTimer();
        return left < FIRE_BOMB_LIFETIME_MS ? FIRE_BOMB_LIFETIME_MS - left : 0;
    }

    return getMSTimeDiff(entry.firstSeenMs, now);
}

uint32 ModelFireBombImpact(Map* map, Creature* bomb)
{
    Unit* source = nullptr;
    if (TempSummon* summon = bomb->ToTempSummon())
    {
        ObjectGuid const summoner = summon->GetSummonerGUID();
        if (!summoner.IsEmpty())
            source = ObjectAccessor::GetUnit(*bomb, summoner);
    }

    if (!source)
    {
        if (InstanceScript* instance = bomb->GetInstanceScript())
        {
            ObjectGuid const gormok = instance->GetGuidData(TOC_DATA_GORMOK);
            if (!gormok.IsEmpty())
                source = map->GetCreature(gormok);
        }
    }

    if (!source)
        return FIRE_BOMB_FALLBACK_IMPACT_MS;

    float const flightMs = 1000.0f * source->GetExactDist2d(bomb) / FIRE_BOMB_MISSILE_SPEED;
    return FIRE_BOMB_CAST_MS + static_cast<uint32>(std::lround(flightMs)) + FIRE_BOMB_IMPACT_SLACK_MS;
}

bool IsEngagedBeastVictim(PlayerbotAI* botAI, Player* bot)
{
    return std::any_of(ALL_BEASTS.begin(), ALL_BEASTS.end(),
                       [botAI, bot](NorthrendBeast beast)
                       {
                           Unit* engaged = GetEngagedBeast(botAI, beast);
                           return engaged && engaged->GetVictim() == bot;
                       });
}

bool IsYoungFireBomb(Creature* bomb, FireBomb const& entry, uint32 now)
{
    return FireBombAge(bomb, entry, now) < entry.impactAgeMs;
}
}

void ScanFireBombs(PlayerbotAI* botAI, Map* map, FireBombCache& cache)
{
    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();
    cache.readMs = now;
    cache.read = true;

    bool anyYoung = false;
    std::vector<FireBomb>& bombs = cache.bombs;
    for (auto itr = bombs.begin(); itr != bombs.end();)
    {
        Creature* bomb = map->GetCreature(itr->guid);
        if (!bomb)
        {
            itr = bombs.erase(itr);
            continue;
        }

        anyYoung = anyYoung || IsYoungFireBomb(bomb, *itr, now);
        ++itr;
    }

    bool const scanDue = !cache.scanned || getMSTimeDiff(cache.scanMs, now) >= FIRE_BOMB_SCAN_MS;
    if (scanDue && (anyYoung || GetEngagedBeast(botAI, NorthrendBeast::Gormok)))
    {
        cache.scanMs = now;
        cache.scanned = true;

        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, NPC_FIRE_BOMB, FIRE_BOMB_SEARCH_RADIUS);
        for (Creature* bomb : found)
        {
            ObjectGuid const guid = bomb->GetGUID();
            bool const known = std::any_of(bombs.begin(), bombs.end(),
                                           [&guid](FireBomb const& entry) { return entry.guid == guid; });
            if (known)
                continue;

            FireBomb entry;
            entry.guid = guid;
            entry.firstSeenMs = now;
            entry.impactAgeMs = ModelFireBombImpact(map, bomb);
            bombs.push_back(entry);
        }
    }
}

bool ClearsBombs(Position const& spot, std::vector<Position> const& bombs, float clearance)
{
    return std::none_of(bombs.begin(), bombs.end(),
                        [&spot, clearance](Position const& bomb) { return bomb.GetExactDist2d(spot) < clearance; });
}

bool GetFireBombDodgeAnchor(PlayerbotAI* botAI, Position& anchor)
{
    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    if (!gormok)
        return false;

    Player* bot = botAI->GetBot();
    bool const meleeDps = !IsBeastsTank(bot) && !PlayerbotAI::IsHeal(bot) && !PlayerbotAI::IsRanged(bot);
    if (meleeDps || IsCarryingSnobold(bot))
    {
        anchor = gormok->GetPosition();
        return true;
    }

    Unit* victim = gormok->GetVictim();
    if (!victim)
        return false;

    anchor = victim->GetPosition();
    return true;
}

void GetFireBombs(PlayerbotAI* botAI, std::vector<Position>& young, std::vector<Position>& old)
{
    young.clear();
    old.clear();

    Map* map = nullptr;
    FireBombCache const* cache = FireBombsOf(botAI, map);
    if (!cache)
        return;

    uint32 const now = getMSTime();
    for (FireBomb const& entry : cache->bombs)
    {
        Creature* bomb = map->GetCreature(entry.guid);
        if (!bomb)
            continue;

        if (IsYoungFireBomb(bomb, entry, now))
            young.push_back(bomb->GetPosition());
        else
            old.push_back(bomb->GetPosition());
    }
}

bool IsInFireBombImpact(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive())
        return false;

    std::vector<Position> young;
    std::vector<Position> old;
    GetFireBombs(botAI, young, old);

    bool const inside = std::any_of(young.begin(), young.end(), [bot](Position const& bomb)
                                    { return bot->GetExactDist2d(bomb) <= FIRE_BOMB_TRIGGER; });
    return inside && !IsEngagedBeastVictim(botAI, bot);
}
}
