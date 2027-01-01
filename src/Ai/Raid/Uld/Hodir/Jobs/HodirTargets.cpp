/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirTargets.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "TemporarySummon.h"
#include "UldScripts.h"
#include <algorithm>
#include <array>
#include <list>
#include <tuple>
#include <utility>

namespace UldHodir
{
namespace
{
enum HelperKind : uint8
{
    Mage,
    Shaman,
    Druid,
    Priest,
    None
};

struct Helper
{
    std::array<uint32, 4> entries;
    uint32 openingSeats;
    uint32 lateSeats;
};

constexpr std::array<Helper, 5> HELPERS = {{
    {{NPC_HODIR_MAGE_ALLIANCE_10, NPC_HODIR_MAGE_ALLIANCE_25, NPC_HODIR_MAGE_HORDE_10, NPC_HODIR_MAGE_HORDE_25},
     ULDUAR_HODIR_MAGE_BLOCK_BREAKERS, ULDUAR_HODIR_MAGE_BLOCK_BREAKERS},
    {{NPC_HODIR_SHAMAN_ALLIANCE_10, NPC_HODIR_SHAMAN_ALLIANCE_25, NPC_HODIR_SHAMAN_HORDE_10,
      NPC_HODIR_SHAMAN_HORDE_25},
     ULDUAR_HODIR_SHAMAN_BLOCK_BREAKERS, ULDUAR_HODIR_SHAMAN_BLOCK_BREAKERS},
    {{NPC_HODIR_DRUID_ALLIANCE_10, NPC_HODIR_DRUID_ALLIANCE_25, NPC_HODIR_DRUID_HORDE_10, NPC_HODIR_DRUID_HORDE_25},
     ULDUAR_HODIR_OPENING_DRUID_BREAKERS, 1},
    {{NPC_HODIR_PRIEST_ALLIANCE_10, NPC_HODIR_PRIEST_ALLIANCE_25, NPC_HODIR_PRIEST_HORDE_10,
      NPC_HODIR_PRIEST_HORDE_25},
     0, 1},
    {{}, 0, 1},
}};

HelperKind KindOf(Unit* block)
{
    TempSummon* summon = block->GetEntry() == NPC_HODIR_FLASH_FREEZE_BLOCK ? block->ToTempSummon() : nullptr;
    Unit* helper = summon ? summon->GetSummonerUnit() : nullptr;
    uint8 kind = Mage;
    while (kind < None && !(helper && std::ranges::count(HELPERS[kind].entries, helper->GetEntry())))
        ++kind;

    return static_cast<HelperKind>(kind);
}

std::vector<Player*> DealerBots(Player* bot)
{
    std::vector<Player*> dealers = LivingRaiders(bot);
    std::erase_if(dealers, [](Player* member)
                  { return !AiOf(member) || PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member); });
    std::ranges::sort(dealers, {}, [](Player* member) { return member->GetGUID().GetRawValue(); });
    return dealers;
}

bool BreaksTrappedAlly(Player* bot, Unit* block)
{
    std::vector<Player*> inReach = DealerBots(bot);
    std::erase_if(inReach, [block](Player* member)
                  { return member->GetExactDist2d(block) > ULDUAR_HODIR_TRAPPED_ALLY_RANGE; });
    auto const self = std::ranges::find(inReach, bot);
    if (self == inReach.end())
        return !bot->GetGroup();

    size_t const total = inReach.size();
    size_t const first = block->GetGUID().GetCounter() % total;
    return (self - inReach.begin() + total - first) % total < ULDUAR_HODIR_TRAPPED_ALLY_BREAKERS;
}

Creature* OpeningBlockOf(HodirState const& state, Player* bot)
{
    auto const mine = state.openingBreaker.find(bot->GetGUID());
    Creature* block =
        mine != state.openingBreaker.end() ? ObjectAccessor::GetCreature(*bot, mine->second) : nullptr;
    return block && block->IsAlive() ? block : nullptr;
}

bool IsOpeningBlock(Player* bot, Unit* block)
{
    HodirState const& state = StateOf(bot);
    return state.openingBlocks && state.openingBlocks->contains(block->GetGUID());
}

std::optional<HodirBlockWave> FindLateWave(Player* bot)
{
    Unit* hodir = ViewOf(bot).hodir;
    if (hodir->GetHealthPct() < ULDUAR_HODIR_LAST_WAVE_HEALTH_PCT)
        return std::nullopt;

    Aura const* cacheTimer = hodir->GetAura(SPELL_HODIR_SHATTER_CHEST_TIMER);
    if (cacheTimer && cacheTimer->GetDuration() < static_cast<int32>(ULDUAR_HODIR_LAST_WAVE_CACHE_MS))
        return std::nullopt;

    HodirBlockWave wave{DealerBots(bot), IceBlocks(bot, NPC_HODIR_FLASH_FREEZE_BLOCK)};
    auto const isRanged = [](Player* member) { return PlayerbotAI::IsRanged(member); };
    if (std::ranges::any_of(wave.breakers, isRanged))
        std::erase_if(wave.breakers, [&](Player* member) { return !isRanged(member); });

    if (!std::ranges::count(wave.breakers, bot))
        return std::nullopt;

    std::erase_if(wave.blocks,
                  [&](Creature* block)
                  {
                      return !hodir->IsWithinDist(block, ULDUAR_HODIR_TRAPPED_ALLY_RANGE, false) ||
                             IsOpeningBlock(bot, block);
                  });
    return wave;
}

std::optional<HodirBlockWave> const& LateWaveOf(Player* bot)
{
    return Once(ViewOf(bot).lateWave, [bot] { return FindLateWave(bot); });
}

Unit* HelperBlockFor(Player* bot)
{
    HodirState const& state = StateOf(bot);
    if (Creature* opening = OpeningBlockOf(state, bot))
        return opening;

    std::optional<HodirBlockWave> const& wave = LateWaveOf(bot);
    if (!wave || wave->blocks.empty())
        return nullptr;

    std::vector<std::pair<HelperKind, Creature*>> blocks;
    for (Creature* block : wave->blocks)
        blocks.emplace_back(KindOf(block), block);
    std::ranges::sort(blocks, {}, [](auto const& block)
                      { return std::make_pair(block.first, block.second->GetGUID().GetRawValue()); });

    bool const mageIced = blocks.front().first == Mage;
    bool const earlyIced = blocks.front().first <= Shaman;
    std::vector<Creature*> seats;
    size_t shamanSeats = 0;
    for (auto const& [kind, block] : blocks)
    {
        uint32 const want = kind == Priest && !earlyIced ? 0 : HELPERS[kind].lateSeats;
        seats.insert(seats.end(), want, block);
        shamanSeats += kind == Shaman ? want : 0;
    }

    size_t const total = wave->breakers.size();
    size_t const floorBudget =
        total > ULDUAR_HODIR_HELPER_BLOCK_MIN_FREE ? total - ULDUAR_HODIR_HELPER_BLOCK_MIN_FREE : 1;
    size_t budget = std::min<size_t>(
        earlyIced ? ULDUAR_HODIR_HELPER_BLOCK_BREAKERS : ULDUAR_HODIR_LATE_BLOCK_BREAKERS, seats.size());
    if (!earlyIced || !ViewOf(bot).ranged)
        budget = std::min(budget, floorBudget);
    else if (!mageIced)
        budget = std::min(budget, std::max(floorBudget, shamanSeats));

    std::vector<std::pair<Player*, Position>> waiting;
    for (Player* breaker : wave->breakers)
    {
        auto const known = state.blockRank.find(breaker->GetGUID());
        waiting.emplace_back(breaker, known != state.blockRank.end() ? known->second : breaker->GetPosition());
    }

    for (size_t seat = 0; seat < budget && !waiting.empty(); ++seat)
    {
        auto const nearest = std::ranges::min_element(
            waiting, {}, [&](auto const& breaker) { return seats[seat]->GetExactDist2d(&breaker.second); });
        if (nearest->first == bot)
            return seats[seat];

        waiting.erase(nearest);
    }
    return nullptr;
}

Unit* TrappedAllyFor(Player* bot)
{
    if (IceBlocks(bot, NPC_HODIR_FLASH_FREEZE_PLAYER).empty())
        return nullptr;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* pick = nullptr;
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest npcs"))
    {
        Unit* unit = AiOf(bot)->GetUnit(guid);
        if (unit && unit->IsAlive() && unit->GetEntry() == NPC_HODIR_FLASH_FREEZE_PLAYER &&
            bot->GetExactDist2d(unit) <= ULDUAR_HODIR_TRAPPED_ALLY_RANGE && BreaksTrappedAlly(bot, unit) &&
            (!pick || bot->GetExactDist2d(unit) + ULDUAR_HODIR_TRAPPED_ALLY_SWITCH_MARGIN < bot->GetExactDist2d(pick)))
            pick = unit;
    }
    return pick;
}

Unit* FightTarget(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.hodir || view.tank)
        return view.hodir;

    Unit* ally = TrappedAllyFor(bot);
    Unit* ice = ally ? ally : HelperBlockFor(bot);
    return ice ? ice : view.hodir;
}
}

bool IsIceBlock(Unit const* unit)
{
    return unit &&
           (unit->GetEntry() == NPC_HODIR_FLASH_FREEZE_BLOCK || unit->GetEntry() == NPC_HODIR_FLASH_FREEZE_PLAYER);
}

void AssignOpeningBlock(HodirState& state, Player* bot)
{
    if (!state.openingBlocks)
    {
        std::list<Creature*> found;
        ViewOf(bot).hodir->GetCreatureListWithEntryInGrid(found, NPC_HODIR_FLASH_FREEZE_BLOCK,
                                                          ULDUAR_HODIR_ROOM_SEARCH_RADIUS);
        state.openingBlocks.emplace();
        for (Creature* block : found)
            state.openingBlocks->insert(block->GetGUID());
    }

    if (OpeningBlockOf(state, bot))
        return;

    state.openingBreaker.erase(bot->GetGUID());

    std::vector<Creature*> blocks;
    for (ObjectGuid const& guid : *state.openingBlocks)
    {
        Creature* block = ObjectAccessor::GetCreature(*bot, guid);
        if (block && block->IsAlive() && HELPERS[KindOf(block)].openingSeats)
            blocks.push_back(block);
    }

    if (blocks.empty())
        return;

    std::unordered_map<ObjectGuid, uint32> crowd;
    for (Player* member : LivingRaiders(bot))
        if (auto const taken = state.openingBreaker.find(member->GetGUID()); taken != state.openingBreaker.end())
            ++crowd[taken->second];

    auto const rank = [&](Creature* block)
    {
        HelperKind const kind = KindOf(block);
        uint32 const breakers = crowd[block->GetGUID()];
        bool const full = breakers >= HELPERS[kind].openingSeats;
        return std::make_tuple(full, kind, full ? breakers : 0, bot->GetExactDist2d(block));
    };
    state.openingBreaker[bot->GetGUID()] = (*std::ranges::min_element(blocks, {}, rank))->GetGUID();
}

void RankBreakers(HodirState& state, Player* bot)
{
    std::optional<HodirBlockWave> const& wave = LateWaveOf(bot);
    if (!wave)
        return;

    if (wave->blocks.empty())
        state.blockRank.clear();
    else
        for (Player* breaker : wave->breakers)
            state.blockRank.try_emplace(breaker->GetGUID(), breaker->GetPosition());
}

bool PicksTargets(Player* bot) { return ViewOf(bot).engaged && !ViewOf(bot).heal; }

bool AttackFightTarget(RaidTankAction& act, Player* bot)
{
    HodirView const& view = ViewOf(bot);
    Unit* target = FightTarget(bot);
    if (!target)
        return false;

    if (target == view.hodir)
        AiOf(bot)->GetAiObjectContext()->GetValue<bool>("neglect threat")->Set(true);

    bool const swings = view.ranged || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
    return (CurrentTargetOf(bot) != target || !swings) && act.Attack(target);
}

bool VetoAoeOnIce(Player* bot, Action* action, RaidSplashCache& splash)
{
    RaidSplashCache::Facts const& facts = splash.Of(action);
    Unit* target = facts.aoeThreat && !facts.heal ? CurrentTargetOf(bot) : nullptr;
    return IsIceBlock(target) && !IsOpeningBlock(bot, target);
}
}
