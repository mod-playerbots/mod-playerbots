/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaCommon.h"
#include "AttackersValue.h"
#include "PlayerbotAIConfig.h"
#include "UldScripts.h"
#include <algorithm>

namespace UldAuriaya
{
const Position ULDUAR_AURIAYA_MAINTANK_SPOTS[ULDUAR_AURIAYA_STATION_COUNT] = {
    Position(1951.42f, 50.79f, 411.36f), Position(1941.87f, 53.75f, 411.36f),
    Position(1932.32f, 56.71f, 411.36f)};

namespace
{
constexpr float PATROL_LIST_RADIUS = 400.0f;

RaidTickViews<AuriayaView> tickViews;
RaidCreatureList patrolCreatures(ULDUAR_AURIAYA_MAINTANK_SPOTS[0], PATROL_LIST_RADIUS,
                                 {NPC_AURIAYA, NPC_AURIAYA_SANCTUM_SENTRY, NPC_AURIAYA_FERAL_DEFENDER,
                                  NPC_AURIAYA_SEEPING_FERAL_ESSENCE});

bool MayAttack(Player* bot, Creature* creature)
{
    return bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.SightDistance) && !bot->IsFriendlyTo(creature) &&
           AttackersValue::IsPossibleTarget(creature, bot, sPlayerbotAIConfig.SightDistance);
}

Creature* FindAbove(Player* bot)
{
    if (bot->GetPositionZ() >= ULDUAR_AURIAYA_AXIS_Z_PATHING_ISSUE_DETECT)
        return nullptr;

    // Vezax's room is right below hers, without the combat check a raid in there gets teleported up
    std::vector<Creature*> const found = patrolCreatures.Near(bot, {NPC_AURIAYA}, ULDUAR_AURIAYA_ROOM_SEARCH_RADIUS);
    auto const boss = std::ranges::find_if(found, [](Creature* creature) { return creature->IsInCombat(); });
    return boss != found.end() ? *boss : nullptr;
}

AuriayaView Look(Player* bot)
{
    AuriayaView view;
    std::vector<Creature*> pools = RoomCreatures(bot, {NPC_AURIAYA, NPC_AURIAYA_SEEPING_FERAL_ESSENCE});
    std::erase_if(pools,
                  [&](Creature* creature)
                  {
                      if (creature->GetEntry() != NPC_AURIAYA)
                          return false;

                      if (!view.boss && MayAttack(bot, creature))
                          view.boss = creature;

                      return true;
                  });
    if (!view.boss)
        view.boss = FindAbove(bot);

    if (!view.boss)
        return view;

    view.engaged = view.boss->IsInCombat();
    std::erase_if(pools, [&](Creature* pool)
                  { return !view.boss->IsWithinDist(pool, ULDUAR_AURIAYA_ROOM_SEARCH_RADIUS, false); });
    view.pools = std::move(pools);
    return view;
}
}

AuriayaView& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

bool Engaged(Player* bot) { return ViewOf(bot).engaged; }

std::vector<Creature*> RoomCreatures(Player* bot, std::vector<uint32> const& entries)
{
    return patrolCreatures.All(bot, entries);
}

std::vector<Creature*> InSight(Player* bot, std::vector<uint32> const& entries)
{
    std::vector<Creature*> found = patrolCreatures.All(bot, entries);
    std::erase_if(found, [bot](Creature* creature)
                  { return !bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.SightDistance); });
    return found;
}

std::vector<Creature*> Sentries(Player* bot)
{
    std::vector<Creature*> sentries = patrolCreatures.All(bot, {NPC_AURIAYA_SANCTUM_SENTRY});
    std::erase_if(sentries, [bot](Creature* sentry) { return !MayAttack(bot, sentry); });
    return sentries;
}
}
