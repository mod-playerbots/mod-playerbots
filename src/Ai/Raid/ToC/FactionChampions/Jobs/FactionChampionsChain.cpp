/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsChain.h"

#include <string>
#include <vector>

#include "Creature.h"
#include "FactionChampionsDefenceCommon.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsGripChain.h"
#include "FactionChampionsTargets.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "PlayerbotTextMgr.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCRaidWide.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
bool GripCanLand(Unit* target)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_DEATH_GRIP);
    return info && !target->IsImmunedToSpell(info);
}

Player* ChainDk(Player* bot, uint64 guid)
{
    Player* dk = ObjectAccessor::GetPlayer(*bot, ObjectGuid(guid));
    return dk && dk->IsInWorld() && dk->FindMap() == bot->FindMap() ? dk : nullptr;
}
}

void CloseChain(GripChainState& chain)
{
    chain.target = ObjectGuid::Empty;
    chain.turns = FactionChampionsGripChain::Chain();

    std::vector<ObjectGuid> links;
    for (auto const& post : chain.posts)
        links.push_back(post.first);

    for (ObjectGuid const& link : links)
        chain.posts.erase(link);
}

void AdvanceChain(Player* bot, GripChainState& chain, uint32 now)
{
    using namespace FactionChampionsGripChain;
    auto const stateOf = [bot](uint64 guid)
    {
        Player* dk = ChainDk(bot, guid);
        LinkState link;
        link.present = dk && dk->IsAlive() && InControl(dk);
        link.gripCooldownMs = link.present ? dk->GetSpellHistory()->GetRemainingCooldown(SPELL_DEATH_GRIP) : 0;
        return link;
    };

    for (Skipped const& skip : Advance(chain.turns, now, stateOf))
    {
        Player* dk = ChainDk(bot, skip.guid);
        if (!dk)
            continue;

        PlayerbotAI* dkAI = skip.reason == Skip::Cooldown ? GET_PLAYERBOT_AI(dk) : nullptr;
        if (dkAI)
        {
            uint32 const cooldown = dk->GetSpellHistory()->GetRemainingCooldown(SPELL_DEATH_GRIP);
            dkAI->TellMaster(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "toc_death_grip_skip", "Death Grip ready in %seconds s, skipping my grip",
                {{"%seconds", std::to_string((cooldown + 999) / 1000)}}));
        }
    }
}

void StartChain(Player* bot, GripChainState& chain, Unit* target)
{
    std::vector<FactionChampionsGripChain::Dk> dks;
    for (Member const& member : MembersOnMap(bot))
    {
        Player* player = member.player;
        if (player->getClass() == CLASS_DEATH_KNIGHT && GET_PLAYERBOT_AI(player) &&
            player->HasSpell(SPELL_DEATH_GRIP) && InControl(player))
            dks.push_back({player->GetGUID().GetRawValue(), PlayerbotAI::IsTank(player)});
    }

    uint32 const now = getMSTime();
    CloseChain(chain);
    chain.target = target->GetGUID();
    chain.turns = FactionChampionsGripChain::Open(FactionChampionsGripChain::OrderLinks(dks), now);
    for (std::size_t post = 0; post < chain.turns.links.size(); ++post)
        chain.posts[ObjectGuid(chain.turns.links[post])] = static_cast<uint32>(post + 1);

    if (FactionChampionsGripChain::Closed(chain.turns))
    {
        chain.lastTarget = target->GetGUID();
        chain.lastLinkMs = now;
    }
}

Creature* OpenChainOf(Player* bot, GripChainState const*& chain)
{
    chain = ChainOf(bot);
    if (!chain || chain->target.IsEmpty())
        return nullptr;

    Map* map = bot->FindMap();
    Creature* target = map ? map->GetCreature(chain->target) : nullptr;
    if (!target || !target->IsAlive() || FactionChampionsGripChain::Closed(chain->turns))
        return nullptr;

    return target;
}

bool FactionChampionsChainGuarded(Player* bot, Unit* champion)
{
    if (!bot || !champion)
        return false;

    if (MidJump(champion))
        return true;

    GripChainState const* chain = nullptr;
    Creature* chained = OpenChainOf(bot, chain);
    if (chained && chained->GetGUID() == champion->GetGUID())
        return true;

    return chain && chain->lastTarget == champion->GetGUID() &&
           getMSTimeDiff(chain->lastLinkMs, getMSTime()) < GRIP_GUARD_TAIL_MS;
}

bool FactionChampionsChainLink(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    GripChainState const* chain = nullptr;
    return bot && OpenChainOf(bot, chain) &&
           FactionChampionsGripChain::Pending(chain->turns, bot->GetGUID().GetRawValue());
}

bool FactionChampionsChainGripDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    GripChainState const* chain = nullptr;
    Creature* target = bot ? OpenChainOf(bot, chain) : nullptr;
    return target &&
           FactionChampionsGripChain::Due(chain->turns, bot->GetGUID().GetRawValue(), getMSTime(), MidJump(target));
}

Unit* FactionChampionsChainGripTarget(PlayerbotAI* botAI, Position& stand, bool& walkOnly)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    GripChainState const* chain = nullptr;
    Creature* target = bot ? OpenChainOf(bot, chain) : nullptr;
    uint64 const self = bot ? bot->GetGUID().GetRawValue() : 0;
    if (!target || !FactionChampionsGripChain::Pending(chain->turns, self))
        return nullptr;

    uint32 const index = static_cast<uint32>(FactionChampionsGripChain::PostOf(chain->turns, self));
    Position const post = GetFactionChampionsChainPost(bot, index, PlayerbotAI::IsTank(bot));
    walkOnly = !FactionChampionsGripChain::Due(chain->turns, self, getMSTime(), MidJump(target));
    if (walkOnly)
    {
        if (IsToCStagingHeld(botAI))
            return nullptr;

        stand = post;
        return target;
    }

    if (!GripCanLand(target))
        return nullptr;

    Position anchor;
    Position centre = GetFactionChampionsLandingCentre(bot);
    FactionChampionsPack(botAI, anchor, centre);
    bool const away = !target->IsInCombat() ||
                      bot->GetExactDist2d(&centre) >= target->GetExactDist2d(&centre) + GRIP_MIN_GAIN;
    if (away && bot->IsWithinCombatRange(target, GRIP_RANGE) && bot->IsWithinLOSInMap(target))
    {
        stand = bot->GetPosition();
        return target;
    }

    float const span = target->GetExactDist2d(&post);
    float const share = span > GRIP_STAND_DIST ? GRIP_STAND_DIST / span : 1.0f;
    stand.Relocate(target->GetPositionX() + (post.GetPositionX() - target->GetPositionX()) * share,
                   target->GetPositionY() + (post.GetPositionY() - target->GetPositionY()) * share,
                   post.GetPositionZ());
    Position fallback;
    if (ARENA_CENTER.GetExactDist2d(stand) > ARENA_FLOOR_RADIUS && DeriveGripStand(target, centre, fallback))
        stand = fallback;

    return target;
}

ObjectGuid FactionChampionsChainTarget(Player* bot)
{
    GripChainState const* chain = nullptr;
    Creature* target = OpenChainOf(bot, chain);
    return target ? target->GetGUID() : ObjectGuid::Empty;
}
}
