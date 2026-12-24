/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakSends.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakPhases.h"
#include "AnubarakSendPlanner.h"
#include "AnubarakStands.h"
#include "AnubarakTanks.h"
#include "AnubarakThreat.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr uint32 ANUBARAK_SEND_GRACE_MS = 4500;
constexpr uint32 ANUBARAK_SEND_HOLD_RETRY_MS = 2000;
constexpr float ANUBARAK_SEND_HOLD_PATCH_DRIFT = 3.0f;
constexpr float ANUBARAK_SEND_HOLD_PATCH_CLEAR = 14.0f;
constexpr float ANUBARAK_SEND_LEAD_PATCH_CLEAR = AnubarakSendPlanner::MEET_CLEAR - 0.5f;
constexpr float ANUBARAK_SEND_DEEP_IN_PATCH = 6.0f;
constexpr uint32 ANUBARAK_SEND_ARRIVE_MS = 14000;
constexpr uint32 ANUBARAK_SEND_STANDS_MS = 12000;
constexpr float ANUBARAK_SEND_STANDS_GAIN = 3.0f;
constexpr uint32 ANUBARAK_SEND_TELL_REPEAT_MS = 10000;
constexpr float ANUBARAK_SEND_TELL_REACH = 8.0f;
constexpr uint32 ANUBARAK_SEND_MEMO_MS = 200;

int8 OwnerSide(Player* bot, AnubarakState const& state, Creature* burrower)
{
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, state);
    auto const owner = owners.find(burrower->GetGUID());
    return owner == owners.end() ? -1 : static_cast<int8>(owner->second);
}

bool Selectable(Creature* burrower) { return burrower && !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }

void PruneGone(AnubarakState& state, std::unordered_set<ObjectGuid> const& alive)
{
    std::vector<ObjectGuid> gone;
    for (ObjectGuid const& guid : state.sent)
        if (!alive.count(guid))
            gone.push_back(guid);

    for (ObjectGuid const& guid : gone)
        state.sent.erase(guid);

    gone.clear();
    for (ObjectGuid const& guid : state.sendFrost)
        if (!alive.count(guid))
            gone.push_back(guid);

    for (ObjectGuid const& guid : gone)
        state.sendFrost.erase(guid);

    for (std::unordered_map<ObjectGuid, uint32>* times : {&state.sendUnder, &state.sendBelow})
        for (auto it = times->begin(); it != times->end();)
            it = alive.count(it->first) ? std::next(it) : times->erase(it);

    for (auto it = state.sendStands.begin(); it != state.sendStands.end();)
        it = alive.count(it->first) ? std::next(it) : state.sendStands.erase(it);
}

void TrackSent(Player* bot, AnubarakState& state, uint32 now)
{
    std::unordered_set<ObjectGuid> alive;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        ObjectGuid const guid = burrower->GetGUID();
        alive.insert(guid);
        bool const under = !Selectable(burrower);
        if (under)
            state.sendUnder.try_emplace(guid, now);
        else
            state.sendUnder.erase(guid);

        auto const exit = state.exits.find(guid);
        if (under || (exit != state.exits.end() && static_cast<int32>(exit->second.seenMs - state.sendFromMs) >= 0))
            state.sent.insert(guid);

        if (!under && burrower->GetHealthPct() < ANUBARAK_SEND_LINE_PCT && !UnitOnPermafrost(burrower))
            state.sendBelow.try_emplace(guid, now);
        else
            state.sendBelow.erase(guid);
    }

    for (uint8 side = 0; side < 2; ++side)
        if (Player* tank = UsableSideTank(bot, state, side))
            for (Creature* burrower : ResolveAlive(bot, state.burrowers))
                if (burrower->GetVictim() == tank && Selectable(burrower) &&
                    tank->GetExactDist2d(burrower) <= ANUBARAK_SIDE_BACKUP_REACH)
                    state.sendMet.insert(burrower->GetGUID());

    PruneGone(state, alive);
}

Player* TankOffHold(Player* bot, AnubarakState const& state, Creature* burrower, Position& hold)
{
    int8 const side = OwnerSide(bot, state, burrower);
    Player* tank = side < 0 ? nullptr : UsableSideTank(bot, state, static_cast<uint8>(side));
    if (!tank || !state.sendCalls[side].on || burrower->GetVictim() != tank ||
        tank->GetExactDist2d(burrower) > ANUBARAK_SIDE_BACKUP_REACH)
        return nullptr;

    hold = side == 0 ? state.sendHold0 : state.sendHold1;
    return tank;
}

void TrackFrost(Player* bot, AnubarakState& state, uint32 now)
{
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        ObjectGuid const guid = burrower->GetGUID();
        if (!Selectable(burrower) || !UnitOnPermafrost(burrower))
        {
            state.sendStands.erase(guid);
            state.sendFrost.erase(guid);
        }
        else if (!state.sendFrost.count(guid))
        {
            Position hold;
            Player* tank = TankOffHold(bot, state, burrower, hold);
            if (!tank)
            {
                state.sendStands.erase(guid);
                continue;
            }

            auto const [watch, fresh] = state.sendStands.try_emplace(guid);
            float const gained = Dist2d(watch->second.tankAt, hold) - Dist2d(tank->GetPosition(), hold);
            if (fresh || gained > ANUBARAK_SEND_STANDS_GAIN)
                watch->second = {now, tank->GetPosition()};
            else if (getMSTimeDiff(watch->second.sinceMs, now) >= ANUBARAK_SEND_STANDS_MS)
                state.sendFrost.insert(guid);
        }
    }
}

bool HoldsStand(Player* bot, AnubarakState const& state)
{
    Position const holds[2] = {state.sendHold0, state.sendHold1};
    Position const meets[2] = {state.sendMeet0, state.sendMeet1};
    std::vector<Position> const patches = PatchPositions(bot, state);
    for (uint8 side = 0; side < 2; ++side)
    {
        Creature* patch = LatchedTankPatch(bot, state, side);
        if (patch && Dist2d(patch->GetPosition(), state.sendHoldPatch[side]) > ANUBARAK_SEND_HOLD_PATCH_DRIFT)
            return false;

        for (Position const& at : patches)
            if (Dist2d(at, holds[side]) < ANUBARAK_SEND_HOLD_PATCH_CLEAR ||
                (state.sendMeetValid[side] &&
                 AnubarakPursuit::SegmentDist(ToPoint(meets[side]), ToPoint(holds[side]), ToPoint(at)) <
                     ANUBARAK_SEND_LEAD_PATCH_CLEAR))
                return false;
    }

    return true;
}

void RefreshHolds(Player* bot, AnubarakState& state, Creature* boss, uint32 now)
{
    bool const held = state.sendHoldValid[0] && state.sendHoldValid[1];
    if (held && HoldsStand(bot, state))
        return;

    if (state.sendHoldTried && getMSTimeDiff(state.sendHoldMs, now) < ANUBARAK_SEND_HOLD_RETRY_MS)
        return;

    state.sendHoldTried = true;
    state.sendHoldMs = now;

    AnubarakSendPlanner::World world;
    bool latched[2];
    for (uint8 side = 0; side < 2; ++side)
    {
        Creature* patch = LatchedTankPatch(bot, state, side);
        latched[side] = patch != nullptr;
        state.sendHoldPatch[side] = patch ? patch->GetPosition() : side == 0 ? state.spot0 : state.spot1;
        world.patch[side] = ToPoint(state.sendHoldPatch[side]);
    }

    for (Position const& patch : PatchPositions(bot, state))
        world.patches.push_back(ToPoint(patch));

    Position anchor = boss->GetPosition();
    world.bosses.push_back(ToPoint(anchor));
    if (GetAnubarakDragAnchor(bot, anchor))
        world.bosses.push_back(ToPoint(anchor));

    for (uint8 side = 0; side < 2; ++side)
    {
        Vec2 const toward = Delta(state.sendHoldPatch[side], anchor);
        float const length = std::max(Length(toward), 0.1f);
        world.from[side] = ToPoint(Offset(state.sendHoldPatch[side], {toward.x / length, toward.y / length},
                                          std::min(length, ANUBARAK_SIDE_TANK_RIM)));
    }

    for (auto const& [guid, stand] : state.behindStands)
    {
        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        if (!member || !member->IsAlive())
            continue;

        world.raid.push_back(ToPoint(stand));
        if (PlayerbotAI::IsHeal(member))
            world.healers.push_back(ToPoint(stand));
    }

    if (world.healers.empty())
        world.healers.push_back(ToPoint(state.raidPointValid ? state.raidPoint : boss->GetPosition()));

    world.centre = ToPoint(ANUBARAK_ROOM_CENTER);
    float const z = ANUBARAK_ROOM_CENTER.GetPositionZ();
    Position valid[2];
    auto const onFloor = [&](AnubarakPursuit::Point at)
    {
        Position floor;
        return OnFloor(bot, Position(at.x, at.y, z), floor);
    };

    AnubarakPursuit::Point holds[2];
    bool const found = AnubarakSendPlanner::PickHolds(world, onFloor, holds);
    for (uint8 side = 0; side < 2; ++side)
    {
        state.sendHoldValid[side] = found && OnFloor(bot, Position(holds[side].x, holds[side].y, z), valid[side]);
        (side == 0 ? state.sendHold0 : state.sendHold1) = state.sendHoldValid[side] ? valid[side] : Position();

        AnubarakPursuit::Point meet;
        Position at;
        state.sendMeetValid[side] = state.sendHoldValid[side] && latched[side] &&
                                    AnubarakSendPlanner::PickMeet(world, side, holds[side], onFloor, meet) &&
                                    OnFloor(bot, Position(meet.x, meet.y, z), at);
        (side == 0 ? state.sendMeet0 : state.sendMeet1) = state.sendMeetValid[side] ? at : Position();
    }
}

void RefreshShooters(Player* bot, AnubarakState& state)
{
    state.sendShooters.clear();
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (member->IsAlive() && GET_PLAYERBOT_AI(member) && IsToCDpsBot(member) && !PlayerbotAI::IsMelee(member) &&
            !member->HasAura(SPELL_MARK))
            state.sendShooters.push_back(member->GetGUID());

        return false;
    });

    std::sort(state.sendShooters.begin(), state.sendShooters.end());
}

ObjectGuid RefreshSide(Player* bot, AnubarakState& state, uint8 side, bool stopped, uint32 now)
{
    SendSide& out = state.sendSides[side];
    out = SendSide();
    if (!AnubarakSendsSide(bot, state, side))
        return ObjectGuid::Empty;

    Player* tank = UsableSideTank(bot, state, side);
    ObjectGuid const latched = side == 0 ? state.send0 : state.send1;
    uint8 above = 0;
    uint8 returning = 0;
    Creature* pick = nullptr;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        if (OwnerSide(bot, state, burrower) != static_cast<int8>(side))
            continue;

        auto const under = state.sendUnder.find(burrower->GetGUID());
        if (under != state.sendUnder.end())
        {
            returning +=
                getMSTimeDiff(under->second, now) + AnubarakSendPlanner::RETURN_LEAD_MS >= ANUBARAK_SEND_UNDER_MS;
            continue;
        }

        if (!Selectable(burrower) || AnubarakGoingUnder(bot, state, burrower))
            continue;

        ++out.up;
        if (!state.sent.count(burrower->GetGUID()) || state.sendFrost.count(burrower->GetGUID()) ||
            burrower->GetHealthPct() < ANUBARAK_SEND_LINE_PCT)
            continue;

        ++above;
        if (tank && !BurrowerSettled(bot, state, burrower))
            continue;

        float const pct = burrower->GetHealthPct();
        if (!pick || pick->GetGUID() != latched)
            if (!pick || burrower->GetGUID() == latched || pct < pick->GetHealthPct() ||
                (!(pick->GetHealthPct() < pct) && burrower->GetGUID() < pick->GetGUID()))
                pick = burrower;
    }

    int const landing = AnubarakMsUntilWave(state, now) <= AnubarakSendPlanner::LANDING_LEAD_MS
                            ? static_cast<int>(state.waveCount[side])
                            : 0;
    out.need = stopped ? 0
                       : static_cast<uint8>(
                             AnubarakSendPlanner::Need(out.up, above, returning, landing, tank != nullptr));
    out.allDue = out.need > 0 && out.need >= above;
    return out.need && pick ? pick->GetGUID() : ObjectGuid::Empty;
}

std::string Compass(Vec2 const& to)
{
    static constexpr std::pair<char const*, char const*> NAMES[] = {
        {"toc_compass_north", "north"}, {"toc_compass_northwest", "northwest"},
        {"toc_compass_west", "west"},   {"toc_compass_southwest", "southwest"},
        {"toc_compass_south", "south"}, {"toc_compass_southeast", "southeast"},
        {"toc_compass_east", "east"},   {"toc_compass_northeast", "northeast"}};
    int const eighth = static_cast<int>(std::lround(std::atan2(to.y, to.x) / static_cast<float>(M_PI / 4.0)));
    auto const& [key, name] = NAMES[(eighth + 8) % 8];
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(key, name, {});
}

void TellHumanTank(Player* bot, AnubarakState& state, uint8 side, uint32 now)
{
    Player* tank = UsableSideTank(bot, state, side);
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    SendCall& call = state.sendCalls[side];
    if (!botAI || !tank || GET_PLAYERBOT_AI(tank) ||
        (call.told && getMSTimeDiff(call.toldMs, now) < ANUBARAK_SEND_TELL_REPEAT_MS))
        return;

    Position const hold = side == 0 ? state.sendHold0 : state.sendHold1;
    AliveCreatures const burrowers = ResolveAlive(bot, state.burrowers);
    if (Dist2d(tank->GetPosition(), hold) <= ANUBARAK_SEND_TELL_REACH ||
        std::none_of(burrowers.begin(), burrowers.end(), [&](Creature* burrower)
                     { return Selectable(burrower) && burrower->GetVictim() == tank; }))
        return;

    call.told = true;
    call.toldMs = now;
    Vec2 const off = Delta(state.sendHoldPatch[side], hold);
    botAI->SayToRaid(PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "toc_anubarak_burrower_hold",
        "%name: hold your burrowers %yards yards %direction of your frost patch (pinged), off every patch",
        {{"%name", tank->GetName()},
         {"%yards", std::to_string(static_cast<int>(std::lround(Length(off))))},
         {"%direction", Compass(off)}}));
    botAI->Ping(hold.GetPositionX(), hold.GetPositionY());
}

void RefreshCalls(Player* bot, AnubarakState& state, uint32 now)
{
    for (uint8 side = 0; side < 2; ++side)
    {
        Position stand;
        state.sendCalls[side].on = GetAnubarakSendStand(bot, state, side, stand) == AnubarakSendStand::Hold;
        if (!state.sendCalls[side].on)
            state.sendCalls[side].told = false;
        else
            TellHumanTank(bot, state, side, now);
    }
}
}

bool AnubarakSendsSide(Player* bot, AnubarakState const& state, uint8 side)
{
    if (!state.sending)
        return false;

    return !UsableSideTank(bot, state, side) || state.sendHoldValid[side];
}

bool AnubarakSent(Player* bot, AnubarakState const& state, Creature* burrower)
{
    if (!burrower || !state.sending || !state.sent.count(burrower->GetGUID()) ||
        state.sendFrost.count(burrower->GetGUID()))
        return false;

    int8 const side = OwnerSide(bot, state, burrower);
    return side >= 0 && AnubarakSendsSide(bot, state, static_cast<uint8>(side));
}

bool AnubarakCastsUnder(Player* bot, AnubarakState const& state, Creature* burrower)
{
    if (!burrower || !state.sending || !burrower->FindCurrentSpellBySpellId(SPELL_BURROWER_SUBMERGE))
        return false;

    int8 const side = OwnerSide(bot, state, burrower);
    return side < 0 || AnubarakSendsSide(bot, state, static_cast<uint8>(side));
}

bool AnubarakGoingUnder(Player* bot, AnubarakState const& state, Creature* burrower)
{
    if (!burrower || !state.sending || !Selectable(burrower))
        return false;

    if (AnubarakCastsUnder(bot, state, burrower))
        return true;

    auto const below = state.sendBelow.find(burrower->GetGUID());
    if (below == state.sendBelow.end() || getMSTimeDiff(below->second, getMSTime()) >= ANUBARAK_SEND_GRACE_MS ||
        burrower->FindCurrentSpellBySpellId(SPELL_SHADOW_STRIKE))
        return false;

    int8 const side = OwnerSide(bot, state, burrower);
    return side < 0 || AnubarakSendsSide(bot, state, static_cast<uint8>(side));
}

bool AnubarakGoingUnderNear(Player* bot, Position const& at, float range)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state || !state->sending)
        return false;

    for (Creature* burrower : ResolveAlive(bot, state->burrowers))
        if (Dist2d(burrower->GetPosition(), at) <= range + burrower->GetCombatReach() &&
            AnubarakGoingUnder(bot, *state, burrower))
            return true;

    return false;
}

bool AnubarakSendKept(Player* bot, AnubarakState const& state, Creature* burrower)
{
    if (!AnubarakSent(bot, state, burrower) || burrower->GetHealthPct() < ANUBARAK_SEND_LINE_PCT)
        return false;

    int8 const side = OwnerSide(bot, state, burrower);
    return side >= 0 && !state.sendSides[side].allDue;
}

Creature* GetAnubarakSendTarget(Player* bot, AnubarakState const& state)
{
    if (!state.sending || state.sendOrder.empty())
        return nullptr;

    auto const mine = std::lower_bound(state.sendShooters.begin(), state.sendShooters.end(), bot->GetGUID());
    if (mine == state.sendShooters.end() || *mine != bot->GetGUID())
        return nullptr;

    size_t const index = static_cast<size_t>(std::distance(state.sendShooters.begin(), mine));
    size_t taken = 0;
    for (ObjectGuid const& guid : state.sendOrder)
    {
        Creature* job = ResolveCreature(bot, guid);
        if (!job || !job->IsAlive() || !Selectable(job) || job->GetHealthPct() < ANUBARAK_SEND_LINE_PCT)
            continue;

        taken += AnubarakSendPlanner::Shooters(job->GetHealthPct() - ANUBARAK_SEND_LINE_PCT,
                                               static_cast<float>(job->GetMaxHealth()));
        if (index < taken && !AnubarakBurrowerThreatCapped(bot, job))
            return job;
    }

    return nullptr;
}

AnubarakSendStand GetAnubarakSendStand(Player* bot, AnubarakState const& state, uint8 side, Position& out)
{
    Player* tank = UsableSideTank(bot, state, side);
    if (!tank || !AnubarakSendsSide(bot, state, side))
        return AnubarakSendStand::None;

    uint32 const now = getMSTime();
    bool left = false;
    bool arriving = false;
    bool holding = false;
    bool kept = false;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        if (!Selectable(burrower))
            continue;

        ObjectGuid const guid = burrower->GetGUID();
        bool const onTank = burrower->GetVictim() == tank;
        auto const exit = state.exits.find(guid);
        bool const fresh =
            exit != state.exits.end() && getMSTimeDiff(exit->second.seenMs, now) <= ANUBARAK_SEND_ARRIVE_MS;
        if (!state.sent.count(guid))
            left = left || onTank;
        else if (state.sendMet.count(guid))
        {
            holding = holding || onTank;
            kept = kept || (onTank && !fresh);
        }
        else if (OwnerSide(bot, state, burrower) == static_cast<int8>(side))
            arriving = arriving || fresh;
    }

    bool const ready = AnubarakMsUntilWave(state, now) <= static_cast<int32>(ANUBARAK_WAVE_READY_MS);
    if (!kept && (arriving || (!holding && (left || ready))))
    {
        if (left || !state.sendMeetValid[side])
            return AnubarakSendStand::None;

        out = side == 0 ? state.sendMeet0 : state.sendMeet1;
        return AnubarakSendStand::Meet;
    }

    out = side == 0 ? state.sendHold0 : state.sendHold1;
    return AnubarakSendStand::Hold;
}

bool AnubarakLeadsBurrowers(Player* bot)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    int8 const side = state && state->sending ? GetAnubarakBurrowerTankSide(bot) : -1;
    Position stand;
    return side >= 0 &&
           GetAnubarakSendStand(bot, *state, static_cast<uint8>(side), stand) != AnubarakSendStand::None;
}

Position GetAnubarakSideTankWalk(Player* bot, Position const& hold)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state || !state->sending)
        return hold;

    Position const leg = GetAnubarakPatchSafeLeg(bot, hold);
    int8 const side = GetAnubarakBurrowerTankSide(bot);
    Position stand;
    if (side < 0 || !state->sendMeetValid[side] || Dist2d(leg, hold) < 0.1f ||
        GetAnubarakSendStand(bot, *state, static_cast<uint8>(side), stand) == AnubarakSendStand::None)
        return leg;

    Position const meet = side == 0 ? state->sendMeet0 : state->sendMeet1;
    if (Dist2d(bot->GetPosition(), meet) <= ANUBARAK_TANK_PATCH_ARRIVE)
        return leg;

    return Dist2d(bot->GetPosition(), state->sendHoldPatch[side]) < ANUBARAK_SEND_DEEP_IN_PATCH
               ? meet
               : GetAnubarakPatchSafeLeg(bot, meet);
}

void TrackSends(Player* bot, AnubarakState& state, Creature* boss, uint32 now)
{
    if (!boss || state.phaseValue != AnubarakPhase::Swarm || !AnubarakHeroic(bot))
        return;

    if (!state.sending)
    {
        if (boss->GetHealthPct() > ANUBARAK_SEND_FROM_PCT)
            return;

        state.sending = 1;
        state.sendFromMs = now;
    }
    else if (getMSTimeDiff(state.sendTrackMs, now) < ANUBARAK_SEND_MEMO_MS)
        return;

    state.sendTrackMs = now;
    TrackSent(bot, state, now);
    RefreshHolds(bot, state, boss, now);
    RefreshCalls(bot, state, now);
    TrackFrost(bot, state, now);
    RefreshShooters(bot, state);

    bool const stopped = boss->GetHealthPct() <= ANUBARAK_SEND_STOP_PCT || state.waveLeave;
    ObjectGuid const jobs[2] = {RefreshSide(bot, state, 0, stopped, now), RefreshSide(bot, state, 1, stopped, now)};
    state.send0 = jobs[0];
    state.send1 = jobs[1];

    uint8 const up[2] = {state.sendSides[0].up, state.sendSides[1].up};
    uint8 const first = up[0] != up[1] ? (up[1] > up[0] ? 1 : 0) : AnubarakWeakerSide(bot, state) == 1 ? 1 : 0;
    state.sendOrder.clear();
    for (uint8 side : {first, static_cast<uint8>(1 - first)})
        if (!jobs[side].IsEmpty())
            state.sendOrder.push_back(jobs[side]);
}
}
