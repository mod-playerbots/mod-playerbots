/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirTargets.h"

#include <algorithm>
#include <list>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "TemporarySummon.h"
#include "HodirCommon.h"
#include "HodirState.h"
#include "UldScripts.h"

namespace UldHodir
{
bool IsHodirTrappedAllyBreaker(Player* bot, Unit* block)
{
    if (!block)
        return false;

    bool breaker = false;
    Group* group = bot->GetGroup();
    if (!group)
        breaker = true;
    else
    {
        std::vector<Player*> candidates;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
                continue;

            PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
            if (!memberAI || PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member))
                continue;

            if (member->GetExactDist2d(block) > ULDUAR_HODIR_TRAPPED_ALLY_RANGE)
                continue;

            candidates.push_back(member);
        }

        std::sort(candidates.begin(), candidates.end(),
                  [](Player* left, Player* right) { return left->GetGUID() < right->GetGUID(); });

        size_t const total = candidates.size();
        size_t const offset = total ? block->GetGUID().GetCounter() % total : 0;

        for (size_t i = 0; i < total && i < ULDUAR_HODIR_TRAPPED_ALLY_BREAKERS; ++i)
            if (candidates[(offset + i) % total] == bot)
            {
                breaker = true;
                break;
            }
    }

    return breaker;
}

enum class HodirHelperKind : uint8
{
    Mage,
    Shaman,
    Druid,
    Priest,
    None
};

static HodirHelperKind GetHodirHelperKind(Unit* block)
{
    if (!block || block->GetEntry() != NPC_HODIR_FLASH_FREEZE_BLOCK)
        return HodirHelperKind::None;

    TempSummon* summon = block->ToTempSummon();
    Unit* helper = summon ? summon->GetSummonerUnit() : nullptr;
    switch (helper ? helper->GetEntry() : 0)
    {
        case NPC_HODIR_MAGE_ALLIANCE_10:
        case NPC_HODIR_MAGE_ALLIANCE_25:
        case NPC_HODIR_MAGE_HORDE_10:
        case NPC_HODIR_MAGE_HORDE_25:
            return HodirHelperKind::Mage;
        case NPC_HODIR_DRUID_ALLIANCE_10:
        case NPC_HODIR_DRUID_ALLIANCE_25:
        case NPC_HODIR_DRUID_HORDE_10:
        case NPC_HODIR_DRUID_HORDE_25:
            return HodirHelperKind::Druid;
        case NPC_HODIR_SHAMAN_ALLIANCE_10:
        case NPC_HODIR_SHAMAN_ALLIANCE_25:
        case NPC_HODIR_SHAMAN_HORDE_10:
        case NPC_HODIR_SHAMAN_HORDE_25:
            return HodirHelperKind::Shaman;
        case NPC_HODIR_PRIEST_ALLIANCE_10:
        case NPC_HODIR_PRIEST_ALLIANCE_25:
        case NPC_HODIR_PRIEST_HORDE_10:
        case NPC_HODIR_PRIEST_HORDE_25:
            return HodirHelperKind::Priest;
        default:
            return HodirHelperKind::None;
    }
}

static bool CollectHodirBreakers(PlayerbotAI* botAI, Player* bot, std::vector<Player*>& candidates,
                                 std::vector<Creature*>& blocks)
{
    Unit* boss = GetHodir(botAI);
    if (!bot || !boss)
        return false;

    if (boss->GetHealthPct() < ULDUAR_HODIR_LAST_WAVE_HEALTH_PCT)
        return false;

    Aura const* cacheTimer = boss->GetAura(SPELL_HODIR_SHATTER_CHEST_TIMER);
    if (cacheTimer && cacheTimer->GetDuration() < static_cast<int32>(ULDUAR_HODIR_LAST_WAVE_CACHE_MS))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> ranged;
    std::vector<Player*> rest;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member))
            continue;

        if (PlayerbotAI::IsRanged(member))
            ranged.push_back(member);
        else
            rest.push_back(member);
    }

    candidates = ranged.empty() ? rest : ranged;

    if (std::find(candidates.begin(), candidates.end(), bot) == candidates.end())
        return false;

    std::list<Creature*> found;
    boss->GetCreatureListWithEntryInGrid(found, NPC_HODIR_FLASH_FREEZE_BLOCK, ULDUAR_HODIR_TRAPPED_ALLY_RANGE);

    for (Creature* candidate : found)
        if (candidate && candidate->IsAlive())
            blocks.push_back(candidate);

    return true;
}

void RankHodirBreakers(HodirState& state, PlayerbotAI* botAI, Player* bot)
{
    std::vector<Player*> candidates;
    std::vector<Creature*> blocks;
    if (!CollectHodirBreakers(botAI, bot, candidates, blocks))
        return;

    if (blocks.empty())
    {
        state.blockRank.clear();
        return;
    }

    for (Player* candidate : candidates)
        state.blockRank.try_emplace(candidate->GetGUID(), candidate->GetPosition());
}

Unit* GetHodirAssignedHelperBlock(PlayerbotAI* botAI, Player* bot)
{
    std::vector<Player*> candidates;
    std::vector<Creature*> blocks;
    if (!CollectHodirBreakers(botAI, bot, candidates, blocks) || blocks.empty())
        return nullptr;

    HodirState const* state = HodirStateOf(bot);

    std::sort(candidates.begin(), candidates.end(),
              [](Player* left, Player* right) { return left->GetGUID() < right->GetGUID(); });
    std::sort(blocks.begin(), blocks.end(),
              [](Creature* left, Creature* right)
              {
                  HodirHelperKind const leftKind = GetHodirHelperKind(left);
                  HodirHelperKind const rightKind = GetHodirHelperKind(right);
                  if (leftKind != rightKind)
                      return leftKind < rightKind;
                  return left->GetGUID() < right->GetGUID();
              });

    bool const mageIced = std::any_of(blocks.begin(), blocks.end(), [](Creature* block)
                                      { return GetHodirHelperKind(block) == HodirHelperKind::Mage; });
    bool const earlyIced = mageIced || std::any_of(blocks.begin(), blocks.end(), [](Creature* block)
                                                   { return GetHodirHelperKind(block) == HodirHelperKind::Shaman; });

    std::vector<Creature*> seats;
    size_t shamanSeats = 0;
    for (Creature* block : blocks)
    {
        HodirHelperKind const kind = GetHodirHelperKind(block);
        uint32 const want = kind == HodirHelperKind::Mage     ? ULDUAR_HODIR_MAGE_BLOCK_BREAKERS
                            : kind == HodirHelperKind::Shaman ? ULDUAR_HODIR_SHAMAN_BLOCK_BREAKERS
                            : kind == HodirHelperKind::Priest ? (earlyIced ? 1 : 0)
                                                              : 1;
        for (uint32 i = 0; i < want; ++i)
            seats.push_back(block);

        if (kind == HodirHelperKind::Shaman)
            shamanSeats += want;
    }

    size_t const total = candidates.size();
    size_t const floorBudget =
        total > ULDUAR_HODIR_HELPER_BLOCK_MIN_FREE ? total - ULDUAR_HODIR_HELPER_BLOCK_MIN_FREE : 1;
    size_t budget = std::min<size_t>(
        earlyIced ? ULDUAR_HODIR_HELPER_BLOCK_BREAKERS : ULDUAR_HODIR_LATE_BLOCK_BREAKERS, seats.size());
    if (!earlyIced || !PlayerbotAI::IsRanged(bot))
        budget = std::min(budget, floorBudget);
    else if (!mageIced)
        budget = std::min(budget, std::max(floorBudget, shamanSeats));

    std::vector<Position> spots(total);
    for (size_t i = 0; i < total; ++i)
    {
        spots[i] = candidates[i]->GetPosition();
        if (state)
            if (auto const known = state->blockRank.find(candidates[i]->GetGUID()); known != state->blockRank.end())
                spots[i] = known->second;
    }

    std::vector<bool> taken(total, false);
    for (size_t i = 0; i < budget; ++i)
    {
        size_t best = total;
        float bestDist = 0.0f;
        for (size_t j = 0; j < total; ++j)
        {
            if (taken[j])
                continue;

            float const dist = seats[i]->GetExactDist2d(&spots[j]);
            if (best == total || dist < bestDist)
            {
                best = j;
                bestDist = dist;
            }
        }

        if (best == total)
            break;

        taken[best] = true;
        if (candidates[best] == bot)
            return seats[i];
    }

    return nullptr;
}

bool IsHodirDpsPriorityDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsHodirEngaged(botAI))
        return false;

    return !PlayerbotAI::IsHeal(bot);
}

Unit* GetHodirDpsTarget(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* hodir = GetHodir(botAI);
    if (!hodir)
        return nullptr;

    if (PlayerbotAI::IsTank(bot))
        return hodir;

    Unit* trappedAlly = nullptr;

    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest npcs"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        if (unit->GetEntry() != NPC_HODIR_FLASH_FREEZE_PLAYER)
            continue;

        if (bot->GetExactDist2d(unit) > ULDUAR_HODIR_TRAPPED_ALLY_RANGE)
            continue;

        if (!IsHodirTrappedAllyBreaker(bot, unit))
            continue;

        if (!trappedAlly ||
            bot->GetExactDist2d(unit) + ULDUAR_HODIR_TRAPPED_ALLY_SWITCH_MARGIN < bot->GetExactDist2d(trappedAlly))
            trappedAlly = unit;
    }

    Unit* helperBlock = trappedAlly ? nullptr : GetHodirAssignedHelperBlock(botAI, bot);

    std::vector<std::pair<uint32, Unit*>> const priority = {
        {static_cast<uint32>(NPC_HODIR_FLASH_FREEZE_PLAYER), trappedAlly},
        {static_cast<uint32>(NPC_HODIR_FLASH_FREEZE_BLOCK), helperBlock},
        {static_cast<uint32>(NPC_HODIR), hodir}};

    Unit* target = nullptr;
    for (auto const& candidate : priority)
    {
        if (candidate.second)
        {
            target = candidate.second;
            break;
        }
    }

    if (!target)
        target = AI_VALUE(Unit*, "dps target");

    return target;
}
}
