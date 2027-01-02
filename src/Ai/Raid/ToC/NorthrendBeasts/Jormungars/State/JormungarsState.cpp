/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsState.h"

#include <string>

#include "JormungarsCure.h"
#include "JormungarsMoves.h"
#include "JormungarsStateWrite.h"
#include "Map.h"
#include "NorthrendBeastsTanks.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

namespace ToCNorthrendBeasts
{
RaidInstanceState<JormungarsState> jormungarsStates;

RaidInstanceState<ToxinHealState> toxinHealStates;

bool IsUp(WormRead const& worm) { return !worm.guid.IsEmpty() && !worm.submerged; }

WormRole RoleOf(Player* bot)
{
    if (IsBeastsTank(bot))
        return WormRole::Tank;
    if (PlayerbotAI::IsHeal(bot))
        return WormRole::Heal;
    return PlayerbotAI::IsRangedDps(bot) ? WormRole::Ranged : WormRole::Melee;
}

bool IsCaster(WormRole role) { return role == WormRole::Ranged || role == WormRole::Heal; }

WormMember const* FindMember(JormungarsState const& state, ObjectGuid const& guid)
{
    for (WormMember const& member : state.roster)
        if (member.guid == guid)
            return &member;

    return nullptr;
}

namespace
{
JormungarsState* FindState(Player* bot)
{
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    JormungarsState* state = jormungarsStates.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}
}

JormungarsState const* JormungarsStateOf(Player* bot) { return FindState(bot); }

ToxinHealState const* ToxinHealsOf(Player* bot)
{
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    ToxinHealState const* state = toxinHealStates.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}

JormungarsMine* Mine(Player* self)
{
    JormungarsState* state = FindState(self);
    return state ? &state->mine[self->GetGUID()] : nullptr;
}

JormungarsMine const* MineOf(Player* self)
{
    JormungarsState const* state = FindState(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

WormRead const* FindWorm(JormungarsState const& state, ObjectGuid const& guid)
{
    if (guid.IsEmpty())
        return nullptr;

    for (WormRead const& worm : state.worms)
        if (worm.guid == guid)
            return &worm;

    return nullptr;
}

WormRead const* UpWorm(JormungarsState const& state, bool mobile)
{
    for (WormRead const& worm : state.worms)
        if (IsUp(worm) && worm.mobile == mobile)
            return &worm;

    return nullptr;
}

WormRead const* AnchorWorm(JormungarsState const& state)
{
    WormRead const* mobile = UpWorm(state, true);
    return mobile ? mobile : UpWorm(state, false);
}

bool IsFresh(WormHold const& hold, uint32 now) { return getMSTimeDiff(hold.checkedMs, now) < WORM_HOLD_FRESH_MS; }

Position HeldSpotOf(JormungarsState const& state, WormMember const& member, uint32 now)
{
    auto const scatter = state.bileScatter.find(member.guid);
    if (scatter != state.bileScatter.end())
        return scatter->second.spot;

    auto const hold = state.holds.find(member.guid);
    return hold != state.holds.end() && IsFresh(hold->second, now) ? hold->second.view.spot : member.pos;
}

void SetWormHold(PlayerbotAI* botAI, Position const& spot, WormMoveReason reason, WormSpotTier tier, bool parked)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return;

    JormungarsState* state = FindState(bot);
    if (!state || !state->engaged)
        return;

    ObjectGuid const self = bot->GetGUID();
    uint32 const now = getMSTime();
    auto existing = state->holds.find(self);

    bool const same = existing != state->holds.end() && existing->second.view.reason == reason &&
                      existing->second.view.tier == tier &&
                      existing->second.view.spot.GetExactDist2d(spot) <= WALK_SPOT_TOLERANCE;
    if (!same)
    {
        WormHold fresh;
        Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        fresh.target = target ? target->GetGUID() : ObjectGuid::Empty;
        fresh.worm = state->worm;
        if (WormRead const* anchor = AnchorWorm(*state))
        {
            fresh.anchor = anchor->guid;
            fresh.anchorPos = anchor->pos;
        }

        WormMember const* me = FindMember(*state, self);
        WormRole const role = me ? me->role : RoleOf(bot);
        fresh.melee = role == WormRole::Melee || role == WormRole::Tank;
        if (IsWormCureReason(reason))
        {
            CurePairing const pairing = PairingOf(*state, bot, me, GetBeastsTankDuty(botAI));
            WormMember const* partner = pairing.carrier ? pairing.carrier : pairing.nearestBile;
            if (partner)
                fresh.partner = partner->guid;
        }

        existing = state->holds.insert_or_assign(self, fresh).first;
    }

    WormHold& hold = existing->second;
    hold.view.spot = spot;
    hold.view.reason = reason;
    hold.view.tier = tier;
    hold.view.issuedMs = now;
    hold.view.parked = parked;
    hold.checkedMs = now;
}

void BackOffWormSearch(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (JormungarsMine* mine = bot ? Mine(bot) : nullptr)
        mine->backoffMs = getMSTime();
}
}
