/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsState.h"

#include <algorithm>
#include <iterator>
#include <list>
#include <string>
#include <utility>
#include <vector>

#include "Creature.h"
#include "Group.h"
#include "IcehowlCharge.h"
#include "JormungarsBile.h"
#include "JormungarsCure.h"
#include "JormungarsMoves.h"
#include "JormungarsStateWrite.h"
#include "JormungarsThreat.h"
#include "JormungarsToxin.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float POOL_SEARCH_RADIUS = 200.0f;
constexpr uint32 POOL_SEARCH_INTERVAL_MS = 500;
constexpr uint32 ROLE_REFRESH_MS = 1000;

void ReadWorm(Unit* worm, uint32 spewCast, WormRead& read)
{
    read = WormRead();
    if (!worm)
        return;

    read.guid = worm->GetGUID();
    read.pos = worm->GetPosition();
    read.submerged = IsWormSubmerged(worm);
    read.mobile = IsWormMobile(worm);
    if (!read.submerged)
    {
        read.spewing = worm->FindCurrentSpellBySpellId(spewCast) != nullptr || worm->HasAura(spewCast);
        read.sweeping =
            worm->FindCurrentSpellBySpellId(sSpellMgr->GetSpellIdForDifficulty(SPELL_SWEEP, worm)) != nullptr;
    }
}

void ClockWorm(Unit* worm, WormRead& read, WormSlotClock& clock, uint32 now)
{
    if (!worm)
        return;

    bool const fresh = clock.guid != read.guid;
    if (fresh)
    {
        clock = WormSlotClock();
        clock.guid = read.guid;
    }

    auto const markSpew = [&clock, now](uint32 delayMs)
    {
        clock.spewMarkMs = now;
        clock.spewDelayMs = delayMs;
    };

    if (fresh || (clock.submerged && !read.submerged))
        markSpew(WORM_SPEW_FIRST_MS);
    if (read.spewing && !clock.spewing)
        markSpew(WORM_SPEW_REPEAT_MS);

    clock.submerged = read.submerged;
    clock.spewing = read.spewing;

    if (fresh || worm->isMoving() || read.pos.GetExactDist2d(clock.motionPos) > WORM_SETTLE_MOVE ||
        TurnBetween(clock.motionPos.GetOrientation(), read.pos.GetOrientation()) > WORM_SETTLE_TURN_DEG * DEG_TO_RAD)
    {
        clock.motionMs = now;
        clock.motionPos = read.pos;
    }

    read.settled = getMSTimeDiff(clock.motionMs, now) >= WORM_SETTLE_MS;
    read.spewArmed =
        read.spewing || getMSTimeDiff(clock.spewMarkMs, now) + WORM_SPEW_LEAD_MS >= clock.spewDelayMs;
}

void ReadSpray(Unit* worm, WormRead const& read, uint32 sprayId, bool burning, WormSpray& spray)
{
    if (!worm || !IsUp(read) || read.mobile)
        return;

    Spell* cast = worm->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!cast || cast->getState() != SPELL_STATE_PREPARING || cast->m_spellInfo->Id != sprayId)
        return;

    ObjectGuid const targetGuid = cast->m_targets.GetUnitTargetGUID();
    Unit* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*worm, targetGuid);
    if (!target)
        return;

    spray.target = targetGuid;
    spray.targetPos = target->GetPosition();
    spray.worm = read.guid;
    spray.burning = burning;
}

void RefreshPools(Player* bot, Map* map, JormungarsState& state, uint32 now)
{
    if (!state.poolSearched || getMSTimeDiff(state.poolSearchMs, now) >= POOL_SEARCH_INTERVAL_MS)
    {
        state.poolSearched = true;
        state.poolSearchMs = now;
        state.poolGuids.clear();

        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, static_cast<uint32>(ToCNpcs::NPC_SLIME_POOL), POOL_SEARCH_RADIUS);
        for (Creature const* pool : found)
            if (pool->IsAlive())
                state.poolGuids.push_back(pool->GetGUID());
    }

    state.pools.clear();
    for (ObjectGuid const& guid : state.poolGuids)
    {
        Creature* pool = map->GetCreature(guid);
        if (!pool || !pool->IsAlive())
            continue;

        Aura* aura = pool->GetAura(SPELL_SLIME_POOL_AURA);
        AuraEffect* grow = aura ? aura->GetEffect(EFFECT_0) : nullptr;
        if (!grow)
            continue;

        int32 left = aura->GetDuration();
        if (TempSummon* summon = pool->ToTempSummon())
            left = std::min(left, static_cast<int32>(summon->GetTimer()));

        WormPool read;
        read.pos = pool->GetPosition();
        read.tick = grow->GetTickNumber();
        read.lastTick = read.tick + PoolTicksIn(static_cast<uint32>(std::max(left, 0)));
        read.radius = PoolRadius(read.tick);
        read.radiusSoon = PoolRadiusIn(read, WORM_POOL_SOON_TICKS);
        state.pools.push_back(read);
    }
}

void ClearPools(JormungarsState& state)
{
    state.poolSearched = false;
    state.poolGuids.clear();
    state.pools.clear();
}

template <typename ByGuid>
void EraseDeparted(JormungarsState const& state, ByGuid& byGuid)
{
    for (auto entry = byGuid.begin(); entry != byGuid.end();)
        entry = FindMember(state, entry->first) ? std::next(entry) : byGuid.erase(entry);
}

void RefreshRoster(PlayerbotAI* botAI, Player* bot, JormungarsState& state, uint32 now)
{
    state.roster.clear();
    if (!state.rolesRead || getMSTimeDiff(state.rolesMs, now) >= ROLE_REFRESH_MS)
    {
        state.roles.clear();
        state.rolesMs = now;
        state.rolesRead = true;
    }

    uint32 const toxinId = sSpellMgr->GetSpellIdForDifficulty(SPELL_PARALYTIC_TOXIN, bot);
    Player* mobileHolder = GetBeastsDutyHolder(botAI, BeastsTankDuty::WormMobile);
    Player* stationaryHolder = GetBeastsDutyHolder(botAI, BeastsTankDuty::WormStationary);
    Unit* mobileWorm = GetBeastOfDuty(botAI, BeastsTankDuty::WormMobile);
    Unit* stationaryWorm = GetBeastOfDuty(botAI, BeastsTankDuty::WormStationary);
    uint32 const instanceId = bot->GetInstanceId();

    auto const add = [&](Player* member)
    {
        if (!member || !member->IsInWorld() || !member->IsAlive() ||
            member->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID || member->GetInstanceId() != instanceId)
            return;

        WormMember entry;
        entry.guid = member->GetGUID();
        entry.pos = member->GetPosition();
        entry.bot = GET_PLAYERBOT_AI(member) != nullptr;

        auto role = state.roles.find(entry.guid);
        if (role == state.roles.end())
            role = state.roles.emplace(entry.guid, RoleOf(member)).first;
        entry.role = role->second;

        if (Aura* toxin = member->GetAura(toxinId))
        {
            entry.toxin = true;
            if (AuraEffect* slow = toxin->GetEffect(EFFECT_0))
                entry.snare = slow->GetAmount();
        }

        if (Aura* bile = member->GetAura(SPELL_BURNING_BILE))
        {
            entry.bile = true;
            entry.bileAgeMs = static_cast<uint32>(std::max(bile->GetMaxDuration() - bile->GetDuration(), 0));
        }

        Unit* dutyWorm = nullptr;
        if (member == mobileHolder)
            dutyWorm = mobileWorm;
        else if (member == stationaryHolder)
            dutyWorm = stationaryWorm;

        entry.holder = member == mobileHolder || member == stationaryHolder;
        entry.stationaryHolder = member == stationaryHolder;
        entry.stuck = entry.toxin && !entry.bile && (entry.holder || entry.snare <= WORM_TOXIN_STUCK_SLOW);
        entry.runner = entry.bile && entry.bot && (!entry.holder || (dutyWorm && IsWormSubmerged(dutyWorm)));
        state.roster.push_back(entry);
    };

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            add(ref->GetSource());
    }
    else
        add(bot);

    EraseDeparted(state, state.holds);
    EraseDeparted(state, state.bileScatter);
    EraseDeparted(state, state.bileScatterTried);
    EraseDeparted(state, state.mine);
}

void Disengage(JormungarsState& state)
{
    state.worms.fill(WormRead());
    state.clocks.fill(WormSlotClock());
    state.spray = WormSpray();
    state.roster.clear();
    state.runnerOf.clear();
    state.carrierOf.clear();
    state.roles.clear();
    state.rolesRead = false;
    state.holds.clear();
    state.bileScatter.clear();
    state.bileScatterTried.clear();
    state.mine.clear();

    std::vector<ObjectGuid> braked;
    for (auto const& entry : state.brake)
        if (entry.second)
            braked.push_back(entry.first);
    for (ObjectGuid const& guid : braked)
        state.brake[guid] = 0;
    state.brakeReadMs.clear();
}

WormForm FormOf(PlayerbotAI* botAI, JormungarsState const& state, Unit* acidmaw, Unit* dreadscale)
{
    if ((acidmaw && state.worms[SLOT_ACIDMAW].submerged) || (dreadscale && state.worms[SLOT_DREADSCALE].submerged))
        return WormForm::Submerged;

    if (acidmaw && dreadscale)
        return GetBeastOfDuty(botAI, BeastsTankDuty::WormMobile) == dreadscale ? WormForm::DreadscaleMobile
                                                                                 : WormForm::AcidmawMobile;

    return dreadscale ? WormForm::LoneDreadscale : WormForm::LoneAcidmaw;
}

void BreakPinnedCasts(PlayerbotAI* botAI, Map* map, JormungarsState const& state)
{
    Position chargeStart;
    Position chargeEnd;
    if (IcehowlChargeLatched(botAI, chargeStart, chargeEnd))
        return;

    float const halfArc = WormSpewHalfArc(botAI);
    for (WormMember const& member : state.roster)
    {
        if (member.holder && !state.carrierOf.count(member.guid))
            continue;

        Player* player = ObjectAccessor::GetPlayer(map, member.guid);
        PlayerbotAI* memberAI = player ? GET_PLAYERBOT_AI(player) : nullptr;
        Spell* cast = player ? player->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
        if (!memberAI || !cast || cast->getState() != SPELL_STATE_PREPARING || !player->IsMovementPreventedByCasting())
            continue;

        uint32 const remaining = static_cast<uint32>(std::max(cast->GetCastTimeRemaining(), 0));
        if (UrgentAt(state, member.guid, member.pos.GetPositionX(), member.pos.GetPositionY(), member.toxin,
                     member.stationaryHolder, true, halfArc, remaining))
            memberAI->RequestSpellInterrupt();
    }
}

void BreakPoolCasts(PlayerbotAI* botAI, Map* map, JormungarsState const& state)
{
    Group* group = botAI->GetBot()->GetGroup();
    Position chargeStart;
    Position chargeEnd;
    if (state.pools.empty() || !group || IcehowlChargeLatched(botAI, chargeStart, chargeEnd))
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != map)
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!memberAI || !cast || cast->getState() != SPELL_STATE_PREPARING || !member->IsMovementPreventedByCasting())
            continue;

        uint32 const ticks = PoolTicksIn(static_cast<uint32>(std::max(cast->GetCastTimeRemaining(), 0)));
        for (WormPool const& pool : state.pools)
        {
            if (pool.pos.GetExactDist2d(member) < PoolRadiusIn(pool, ticks))
            {
                memberAI->RequestSpellInterrupt();
                break;
            }
        }
    }
}

void Refresh(PlayerbotAI* botAI, Player* bot, Map* map, JormungarsState& state)
{
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;
    state.live = ToCEncounterIsLive(botAI, ToCEncounter::NorthrendBeasts);

    Unit* acidmaw = state.live ? GetEngagedBeast(botAI, NorthrendBeast::Acidmaw) : nullptr;
    Unit* dreadscale = state.live ? GetEngagedBeast(botAI, NorthrendBeast::Dreadscale) : nullptr;
    state.engaged = acidmaw || dreadscale;
    if (!state.engaged)
    {
        Disengage(state);
        if (state.live || state.worm != static_cast<uint8>(WormForm::None))
            state.worm = static_cast<uint8>(WormForm::None);

        if (ToCEncounterGateOpen(botAI, ToCEncounter::NorthrendBeasts))
        {
            RefreshPools(bot, map, state, now);
            BreakPoolCasts(botAI, map, state);
        }
        else
            ClearPools(state);

        return;
    }

    ReadWorm(acidmaw, SPELL_ACIDIC_SPEW, state.worms[SLOT_ACIDMAW]);
    ReadWorm(dreadscale, SPELL_MOLTEN_SPEW, state.worms[SLOT_DREADSCALE]);
    ClockWorm(acidmaw, state.worms[SLOT_ACIDMAW], state.clocks[SLOT_ACIDMAW], now);
    ClockWorm(dreadscale, state.worms[SLOT_DREADSCALE], state.clocks[SLOT_DREADSCALE], now);
    state.spray = WormSpray();
    ReadSpray(acidmaw, state.worms[SLOT_ACIDMAW], sSpellMgr->GetSpellIdForDifficulty(SPELL_PARALYTIC_SPRAY, bot),
              false, state.spray);
    ReadSpray(dreadscale, state.worms[SLOT_DREADSCALE], sSpellMgr->GetSpellIdForDifficulty(SPELL_BURNING_SPRAY, bot),
              true, state.spray);
    RefreshPools(bot, map, state, now);
    RefreshRoster(botAI, bot, state, now);
    PairRunners(state);
    DealBileScatter(botAI, map, state, now);
    BreakPinnedCasts(botAI, map, state);
    state.worm = static_cast<uint8>(FormOf(botAI, state, acidmaw, dreadscale));
}
}

void TickJormungars(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return;

    JormungarsState& state = jormungarsStates.For(bot->GetInstanceId());
    Refresh(botAI, bot, map, state);
    UpdateWormBrake(botAI, state);

    ObjectGuid const self = bot->GetGUID();
    WormMovePlan plan;
    if (PlanWormMove(botAI, &state, plan))
        state.mine[self].plan = std::move(plan);
    else if (auto const mine = state.mine.find(self); mine != state.mine.end())
        mine->second.plan.reset();
}

void TickJormungarsToxinHeals(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId() || !bot->IsAlive() ||
        (!PlayerbotAI::IsHeal(bot) && IsBeastsTank(bot)))
        return;

    RefreshToxinHeals(botAI, toxinHealStates.For(bot->GetInstanceId()));
}
}
