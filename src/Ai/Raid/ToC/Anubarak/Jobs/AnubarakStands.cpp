/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakStands.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <unordered_map>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakDodge.h"
#include "AnubarakHands.h"
#include "AnubarakHealing.h"
#include "AnubarakSideTanks.h"
#include "AnubarakSpheres.h"
#include "AnubarakTanks.h"
#include "AnubarakTargets.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCData.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_DETOUR_MARGIN = 0.5f;
constexpr float ANUBARAK_PATH_CLIP_SLACK = 0.1f;

constexpr float ANUBARAK_SCARAB_KITE_REACH = 15.0f;
constexpr float ANUBARAK_SCARAB_KITE_STEP = 10.0f;
constexpr float ANUBARAK_SCARAB_MELEE_REACH = 7.7f;
constexpr float ANUBARAK_SCARAB_KITE_SLACK = 0.5f;
constexpr float ANUBARAK_SCARAB_KITE_BURROWER_CLEARANCE = 8.0f;
constexpr float ANUBARAK_GATHER_SCARAB_STEP_MARGIN = 1.5f;
constexpr int ANUBARAK_SCARAB_KITE_HEADINGS = 16;
constexpr uint32 SPELL_SCARAB_DETERMINATION = 66092;

constexpr uint32 ANUBARAK_HEALER_SLOT_TRIES = 12;
constexpr float ANUBARAK_HEALER_SPLIT_GAP = 40.0f;
constexpr float ANUBARAK_HEALER_SIDE_OFFSET = 17.5f;
constexpr float ANUBARAK_HEALER_MAIN_TANK_REACH = 36.0f;

constexpr float ANUBARAK_GATHER_TANK_EDGE = 6.0f;

bool PathClips(Position const& a, Position const& target, Position const& patch)
{
    float const limit = std::min({ANUBARAK_PERMAFROST_SLOW_REACH + 1.0f, Dist2d(target, patch), Dist2d(a, patch)});
    return SegmentDistance2d(a, target, patch) < limit - ANUBARAK_PATH_CLIP_SLACK;
}

Position DetourWaypoint(Player* kiter, Position const& patch, Position const& stand)
{
    Position const from = kiter->GetPosition();
    Vec2 u = Delta(patch, stand);
    float const length = Length(u);
    u = length > 0.0f ? Vec2{u.x / length, u.y / length} : Vec2{1.0f, 0.0f};
    Vec2 const perp = {-u.y, u.x};
    Vec2 const toKiter = Delta(patch, from);
    float const kiterSide = toKiter.x * perp.x + toKiter.y * perp.y >= 0.0f ? 1.0f : -1.0f;
    float const half = ANUBARAK_PERMAFROST_SLOW_REACH + 1.0f + ANUBARAK_DETOUR_MARGIN;

    for (float side : {kiterSide, -kiterSide})
    {
        Position const across = Offset(patch, perp, side * half);
        for (float along : {half, -half})
        {
            Position const corner = Offset(across, u, along);
            Position valid;
            if (!PathClips(from, corner, patch) && OnFloor(kiter, corner, valid))
                return valid;
        }
    }

    Vec2 out = toKiter;
    float const outLength = Length(out);
    out = outLength > 0.0f ? Vec2{out.x / outLength, out.y / outLength} : Vec2{-u.x, -u.y};
    return ValidateFloorPoint(kiter, Offset(patch, out, half));
}

static bool OutrunsScarab(Position const& from, Position const& to, float botSpeed, Position const& scarabAt,
                          float scarabSpeed, float floorGap)
{
    float const length = Dist2d(from, to);
    if (botSpeed <= 0.0f || length < 0.1f)
        return false;

    constexpr float STEP_S = 0.1f;
    float sx = scarabAt.GetPositionX();
    float sy = scarabAt.GetPositionY();
    int const steps = static_cast<int>(std::ceil(length / botSpeed / STEP_S));
    for (int k = 1; k <= steps; ++k)
    {
        float const share = std::min(1.0f, static_cast<float>(k) * STEP_S * botSpeed / length);
        float const bx = from.GetPositionX() + (to.GetPositionX() - from.GetPositionX()) * share;
        float const by = from.GetPositionY() + (to.GetPositionY() - from.GetPositionY()) * share;
        float const gap = std::hypot(bx - sx, by - sy);
        float const move = std::min(gap, scarabSpeed * STEP_S);
        if (gap > 0.0f)
        {
            sx += (bx - sx) / gap * move;
            sy += (by - sy) / gap * move;
        }

        if (std::hypot(bx - sx, by - sy) < floorGap)
            return false;
    }

    return true;
}

static Position ScarabKiteMeleePoint(Player* bot, AnubarakState const& state)
{
    Position point = bot->GetPosition();
    if (state.phaseValue == AnubarakPhase::Submerged && GatherCentre(bot, state, point))
        return point;

    Creature* boss = GetAnubarak(bot);
    Unit* tank = boss && state.phaseValue != AnubarakPhase::Submerged ? boss->GetVictim() : nullptr;
    if (!tank)
        tank = ObjectAccessor::GetPlayer(*bot, state.mainTank);

    return tank && tank->IsAlive() ? tank->GetPosition() : point;
}

static bool ScarabKiteStep(Player* bot, AnubarakState const& state, Creature* scarab, Position& out)
{
    Position const from = bot->GetPosition();
    Position const melee = ScarabKiteMeleePoint(bot, state);
    std::vector<Position> const patches = PatchPositions(bot, state);
    AliveCreatures const burrowers = ResolveAlive(bot, state.burrowers);
    float const start = bot->GetExactDist2d(scarab);
    float const floorGap = std::min(start, ANUBARAK_SCARAB_MELEE_REACH) - ANUBARAK_SCARAB_KITE_SLACK;
    bool found = false;
    float best = 0.0f;
    for (int i = 0; i < ANUBARAK_SCARAB_KITE_HEADINGS; ++i)
    {
        float const angle = 2.0f * static_cast<float>(M_PI) * static_cast<float>(i) / ANUBARAK_SCARAB_KITE_HEADINGS;
        Position const raw = Offset(from, {std::cos(angle), std::sin(angle)}, ANUBARAK_SCARAB_KITE_STEP);
        Position to;
        if (Dist2d(raw, ANUBARAK_ROOM_CENTER) > ANUBARAK_REFILL_FLOOR || !OnFloor(bot, raw, to) ||
            scarab->GetExactDist2d(to.GetPositionX(), to.GetPositionY()) <= start)
            continue;

        bool const nearPatch = std::any_of(patches.begin(), patches.end(), [&](Position const& patch)
                                           { return SegmentDistance2d(from, to, patch) < ANUBARAK_TANK_KEEPOUT; });
        bool const nearBurrower = std::any_of(burrowers.begin(), burrowers.end(), [&](Creature* burrower)
        {
            return !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
                   SegmentDistance2d(from, to, burrower->GetPosition()) < ANUBARAK_SCARAB_KITE_BURROWER_CLEARANCE;
        });
        if (nearPatch || nearBurrower || AnubarakSpikeDangerAt(bot, to) || !AnubarakWalkClearOfSpike(bot, to) ||
            !OutrunsScarab(from, to, bot->GetSpeed(MOVE_RUN), scarab->GetPosition(), scarab->GetSpeed(MOVE_RUN),
                           floorGap))
            continue;

        float const toMelee = Dist2d(to, melee);
        if (!found || toMelee < best)
        {
            out = to;
            best = toMelee;
            found = true;
        }
    }

    return found;
}

static Creature* ScarabOnBot(Player* bot, AnubarakState const& state)
{
    Creature* scarab = nullptr;
    float gap = ANUBARAK_SCARAB_KITE_REACH;
    for (Creature* candidate : ResolveAlive(bot, state.scarabs))
    {
        float const dist = bot->GetExactDist2d(candidate);
        if (candidate->GetVictim() == bot && !candidate->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && dist <= gap)
        {
            scarab = candidate;
            gap = dist;
        }
    }

    return scarab;
}

static AnubarakState const* GatherState(Player* bot)
{
    PlayerbotAI* botAI = bot && AnubarakHeroic(bot) ? GET_PLAYERBOT_AI(bot) : nullptr;
    AnubarakState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state || state->phaseValue != AnubarakPhase::Submerged || !state->submergePosValid ||
        bot->HasAura(SPELL_MARK) || (GetAnubarakBurrowerTankSide(bot) >= 0 && GetAnubarakBurrowerPick(botAI)) ||
        IsAnubarakEscort(botAI))
        return nullptr;

    if (bot->GetGUID() == state->mainTank && BurrowerOn(bot, *state, state->mainTank))
        return nullptr;

    if (AnubarakSideMeleeFocus(bot) && !ScarabOnBot(bot, *state))
        return nullptr;

    return state;
}

static AnubarakState const* HealerStandState(Player* bot)
{
    PlayerbotAI* botAI = bot && bot->IsAlive() && PlayerbotAI::IsHeal(bot) ? GET_PLAYERBOT_AI(bot) : nullptr;
    AnubarakState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state || !state->raidPointValid || bot->HasAura(SPELL_MARK) ||
        (state->phaseValue != AnubarakPhase::Surface && state->phaseValue != AnubarakPhase::Swarm))
        return nullptr;

    return state;
}

constexpr float ANUBARAK_BURROW_EXITS[][2] = {{740.2f, 193.4f}, {694.5f, 185.4f}, {732.0f, 83.4f}, {694.9f, 102.5f}};
constexpr float ANUBARAK_BEHIND_FROM_PCT = 35.0f;
constexpr float ANUBARAK_BEHIND_TANK_LOW_PCT = 50.0f;
constexpr float ANUBARAK_BEHIND_DEPTHS[] = {10.0f, 12.0f, 14.0f, 16.0f, 18.0f, 20.0f,
                                            22.0f, 24.0f, 26.0f, 28.0f, 30.0f, 32.0f};
constexpr float ANUBARAK_BEHIND_SIDEWAYS[] = {0.0f, 3.0f, -3.0f, 6.0f, -6.0f, 9.0f, -9.0f, 12.0f, -12.0f};
constexpr float ANUBARAK_BEHIND_HEALER_BOSS_REACH = 32.0f;
constexpr float ANUBARAK_BEHIND_RANGED_BOSS_REACH = 28.0f;
constexpr float ANUBARAK_BEHIND_KEEP_SLACK = 3.0f;
constexpr uint32 ANUBARAK_BEHIND_RETRY_MS = 1000;

struct BehindSlot
{
    Position pos;
    uint8 crossings = 0;
    float depth = 0.0f;
    bool healerFits = false;
    int8 floor = -1;
    Position valid;
};

static uint8 BehindCrossings(Position const& at, std::vector<Position> const& tankPatches)
{
    uint8 crossings = 0;
    for (auto const& exit : ANUBARAK_BURROW_EXITS)
    {
        Position const from(exit[0], exit[1], at.GetPositionZ());
        crossings += std::any_of(tankPatches.begin(), tankPatches.end(), [&](Position const& patch)
                                 { return SegmentDistance2d(from, at, patch) < ANUBARAK_PERMAFROST_SLOW_REACH; })
                         ? 1
                         : 0;
    }

    return crossings;
}

static bool OffPatches(Position const& at, std::vector<Position> const& patches)
{
    return std::none_of(patches.begin(), patches.end(), [&at](Position const& patch)
                        { return Dist2d(at, patch) < ANUBARAK_HEALER_PATCH_CLEARANCE; });
}

struct BehindRefs
{
    Position boss;
    std::vector<Position> tanks;
};

static Position BehindBossRef(Player* bot, Creature* boss)
{
    Position anchor;
    return GetAnubarakDragAnchor(bot, anchor) ? anchor : boss->GetPosition();
}

static BehindRefs BehindReferences(Player* bot, AnubarakState const& state, Creature* boss)
{
    BehindRefs refs;
    Position anchor;
    bool const fixed = GetAnubarakDragAnchor(bot, anchor);
    refs.boss = fixed ? anchor : boss->GetPosition();
    for (uint8 i = 0; i < 3; ++i)
    {
        ObjectGuid const guid = i == 0 ? state.mainTank : state.sideTanks[i - 1];
        Player* tank = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
        if (!tank || !tank->IsAlive())
            continue;

        refs.tanks.push_back(!fixed ? tank->GetPosition()
                             : i == 0 ? anchor
                                      : GetAnubarakSideTankHold(bot, static_cast<uint8>(i - 1)));
    }

    return refs;
}

static bool HealerBehindFits(BehindRefs const& refs, Position const& at, float slack = 0.0f)
{
    return Dist2d(at, refs.boss) <= ANUBARAK_BEHIND_HEALER_BOSS_REACH + slack &&
           std::all_of(refs.tanks.begin(), refs.tanks.end(), [&](Position const& tank)
                       { return Dist2d(at, tank) <= ANUBARAK_HEALER_MAIN_TANK_REACH + slack; });
}

static bool BehindRanged(Player* player)
{
    return PlayerbotAI::IsRangedDps(player) && !PlayerbotAI::IsHeal(player) && !IsAnubarakTankPlayer(player);
}

static void AssignBehindStands(Player* bot, AnubarakState& state, Creature* boss)
{
    std::vector<ObjectGuid> healers;
    std::vector<ObjectGuid> ranged;
    bool const swarm = state.phaseValue == AnubarakPhase::Swarm;
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (member->IsAlive() && GET_PLAYERBOT_AI(member) && PlayerbotAI::IsHeal(member))
            healers.push_back(member->GetGUID());
        else if (swarm && member->IsAlive() && GET_PLAYERBOT_AI(member) && BehindRanged(member))
            ranged.push_back(member->GetGUID());

        return false;
    });

    std::sort(healers.begin(), healers.end());
    std::sort(ranged.begin(), ranged.end());
    std::vector<Position> taken;
    std::vector<Position> healerStands;
    for (auto it = state.behindStands.begin(); it != state.behindStands.end();)
    {
        bool const healer = std::binary_search(healers.begin(), healers.end(), it->first);
        if (!healer && !std::binary_search(ranged.begin(), ranged.end(), it->first))
        {
            it = state.behindStands.erase(it);
            continue;
        }

        taken.push_back(it->second);
        if (healer)
            healerStands.push_back(it->second);

        ++it;
    }

    std::vector<Position> tankPatches;
    for (uint8 side = 0; side < 2; ++side)
        if (Creature* patch = LatchedTankPatch(bot, state, side))
            tankPatches.push_back(patch->GetPosition());

    if (tankPatches.empty())
        return;

    float midX = 0.0f;
    float midY = 0.0f;
    for (Position const& patch : tankPatches)
    {
        midX += patch.GetPositionX() / static_cast<float>(tankPatches.size());
        midY += patch.GetPositionY() / static_cast<float>(tankPatches.size());
    }

    float exitX = 0.0f;
    float exitY = 0.0f;
    for (auto const& exit : ANUBARAK_BURROW_EXITS)
    {
        exitX += exit[0] / static_cast<float>(std::size(ANUBARAK_BURROW_EXITS));
        exitY += exit[1] / static_cast<float>(std::size(ANUBARAK_BURROW_EXITS));
    }

    Position const mid(midX, midY, tankPatches.front().GetPositionZ());
    Position const exits(exitX, exitY, mid.GetPositionZ());

    Vec2 away = Delta(exits, mid);
    float const length = Length(away);
    if (length < 1.0f)
        return;

    away = {away.x / length, away.y / length};
    Vec2 const sideways = {-away.y, away.x};
    std::vector<Position> const patches = PatchPositions(bot, state);
    BehindRefs const refs = BehindReferences(bot, state, boss);
    std::vector<BehindSlot> slots;
    for (float depth : ANUBARAK_BEHIND_DEPTHS)
        for (float off : ANUBARAK_BEHIND_SIDEWAYS)
        {
            BehindSlot slot;
            slot.pos = Offset(Offset(mid, away, depth), sideways, off);
            slot.crossings = BehindCrossings(slot.pos, tankPatches);
            slot.depth = depth;
            if (!slot.crossings || !OffPatches(slot.pos, patches))
                continue;

            slot.healerFits = HealerBehindFits(refs, slot.pos);
            slots.push_back(slot);
        }

    std::stable_sort(slots.begin(), slots.end(), [](BehindSlot const& a, BehindSlot const& b)
                     {
                         if (a.crossings != b.crossings)
                             return a.crossings > b.crossings;
                         return a.depth > b.depth;
                     });

    auto const take = [&](ObjectGuid const& guid, auto const& fits)
    {
        if (state.behindStands.count(guid))
            return;

        for (BehindSlot& slot : slots)
        {
            if (!fits(slot) || std::any_of(taken.begin(), taken.end(), [&](Position const& other)
                                           { return Dist2d(other, slot.pos) < ANUBARAK_GATHER_SPREAD; }))
                continue;

            if (slot.floor < 0)
                slot.floor = OnFloor(bot, slot.pos, slot.valid) ? 1 : 0;

            if (slot.floor)
            {
                taken.push_back(slot.valid);
                state.behindStands[guid] = slot.valid;
                return;
            }
        }
    };

    for (ObjectGuid const& healer : healers)
    {
        if (state.behindStands.count(healer))
            continue;

        take(healer, [](BehindSlot const& slot) { return slot.healerFits; });
        auto const stand = state.behindStands.find(healer);
        if (stand != state.behindStands.end())
            healerStands.push_back(stand->second);
    }

    for (ObjectGuid const& guid : ranged)
        take(guid, [&](BehindSlot const& slot)
             {
                 return Dist2d(slot.pos, refs.boss) <= ANUBARAK_BEHIND_RANGED_BOSS_REACH &&
                        std::all_of(healerStands.begin(), healerStands.end(), [&slot](Position const& stand)
                                    { return Dist2d(slot.pos, stand) <= ANUBARAK_HEALER_MAIN_TANK_REACH; });
             });
}

static void RefreshBehindStands(Player* bot, AnubarakState& state, Creature* boss, bool lost)
{
    if (lost)
        state.behindStands.erase(bot->GetGUID());

    uint32 const now = getMSTime();
    bool const retry = !state.behindStands.count(bot->GetGUID()) &&
                       (lost || getMSTimeDiff(state.behindTriedMs, now) >= ANUBARAK_BEHIND_RETRY_MS);
    if (state.behindSet && !retry)
        return;

    AssignBehindStands(bot, state, boss);
    state.behindSet = true;
    state.behindTriedMs = now;
}

static AnubarakState const* BehindWindow(Player* bot, Creature*& boss)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    AnubarakState const* state = botAI && AnubarakHeroic(bot) ? StateOf(botAI) : nullptr;
    boss = state ? GetAnubarak(bot) : nullptr;
    if (!boss || (state->phaseValue != AnubarakPhase::Swarm &&
                  (state->phaseValue != AnubarakPhase::Surface || boss->GetHealthPct() > ANUBARAK_BEHIND_FROM_PCT)))
        return nullptr;

    return state;
}

static bool AnyTankLow(Player* bot, AnubarakState const& state)
{
    for (ObjectGuid const& guid : {state.mainTank, state.sideTanks[0], state.sideTanks[1]})
    {
        Player* tank = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
        if (tank && tank->IsAlive() && tank->GetHealthPct() < ANUBARAK_BEHIND_TANK_LOW_PCT)
            return true;
    }

    return false;
}

static std::vector<ObjectGuid> const& HealerBots(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<ObjectGuid>> memo;
    return memo.Get(bot, [bot](std::vector<ObjectGuid>& healers)
    {
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (member->IsAlive() && GET_PLAYERBOT_AI(member) && PlayerbotAI::IsHeal(member))
                healers.push_back(member->GetGUID());

            return false;
        });

        std::sort(healers.begin(), healers.end());
    });
}

static bool BehindStand(Player* bot, Position& out)
{
    Creature* boss = nullptr;
    AnubarakState const* state = BehindWindow(bot, boss);
    if (!state)
        return false;

    auto const mine = state->behindStands.find(bot->GetGUID());
    if (mine == state->behindStands.end())
        return false;

    AnubarakMine const* own = MineOf(bot);
    if (!own || !own->behindGone)
    {
        for (ObjectGuid const& guid : HealerBots(bot))
        {
            if (guid == bot->GetGUID())
                break;

            Player* before = ObjectAccessor::GetPlayer(*bot, guid);
            auto const stand = state->behindStands.find(guid);
            if (before && stand != state->behindStands.end() &&
                Dist2d(before->GetPosition(), stand->second) > ANUBARAK_HEALER_STAND_LEAVE)
            {
                return false;
            }
        }

        if (AnyTankLow(bot, *state))
            return false;

        Mine(bot)->behindGone = true;
    }

    out = mine->second;
    return true;
}
}

bool GetAnubarakBurrowerLead(PlayerbotAI* botAI, AnubarakBurrowerLead& out)
{
    out = AnubarakBurrowerLead();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || IsAnubarakTankPlayer(bot) ||
        (!PlayerbotAI::IsHeal(bot) && !PlayerbotAI::IsRangedDps(bot)) || !AnubarakEngaged(botAI))
        return false;

    AnubarakState const* state = StateOf(botAI);
    if (!state || bot->HasAura(SPELL_MARK) || IsAnubarakEscort(botAI) || AnubarakGathers(botAI) ||
        GetAnubarakDutySphere(bot) || GetAnubarakBattleResTarget(botAI))
    {
        return false;
    }

    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, *state);
    float best = 0.0f;
    for (Creature* burrower : ResolveAlive(bot, state->burrowers))
    {
        if (burrower->GetVictim() != bot || burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        auto const owner = owners.find(burrower->GetGUID());
        Player* tank = owner != owners.end() ? UsableSideTank(bot, *state, owner->second) : nullptr;
        float const dist = tank ? bot->GetExactDist2d(tank) : 0.0f;
        if (tank && (!out.tank || dist < best))
        {
            out.tank = tank;
            best = dist;
        }
    }

    if (!out.tank)
        return false;

    out.walk = best > ANUBARAK_LEAD_REACH;
    float const share = ANUBARAK_LEAD_STOP / std::max(best, 0.1f);
    out.to = Position(out.tank->GetPositionX() + (bot->GetPositionX() - out.tank->GetPositionX()) * share,
                      out.tank->GetPositionY() + (bot->GetPositionY() - out.tank->GetPositionY()) * share,
                      bot->GetPositionZ());
    return true;
}

bool AnubarakNonTankOnPermafrost(Player* bot)
{
    if (!bot || !bot->IsAlive() || bot->HasAura(SPELL_MARK) || IsAnubarakTankPlayer(bot))
        return false;

    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    if (!state)
        return false;

    AnubarakGripDuty grip;
    if (GetAnubarakGripDuty(bot, grip) && grip.step != AnubarakGripStep::Kill)
        return false;

    if (UnitOnPermafrost(bot))
        return true;

    std::vector<Position> const patches = PatchPositions(bot, *state);
    return std::any_of(patches.begin(), patches.end(), [bot](Position const& patch)
                       { return Dist2d(bot->GetPosition(), patch) < ANUBARAK_PERMAFROST_SLOW_REACH; });
}

bool GetAnubarakPermafrostStepOut(Player* bot, Position& out)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    AnubarakState const* state = botAI && AnubarakNonTankOnPermafrost(bot) ? StateOf(botAI) : nullptr;
    if (!state)
        return false;

    std::vector<HazardCircle> hazards;
    for (Position const& patch : PatchPositions(bot, *state))
        hazards.emplace_back(patch, ANUBARAK_TANK_KEEPOUT);

    auto const offSpike = [bot](float x, float y)
    { return !AnubarakSpikeDangerAt(bot, Position(x, y, bot->GetPositionZ())); };

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    float const reach = !target                     ? 0.0f
                        : PlayerbotAI::IsMelee(bot) ? bot->GetMeleeRange(target) - 0.5f
                                                    : botAI->GetRange("spell") - ANUBARAK_SHOOT_MARGIN;
    auto const inReach = [&](float x, float y)
    { return !target || target->GetExactDist2d(x, y) <= reach; };

    Position const prefer = target ? target->GetPosition() : bot->GetPosition();
    HazardSweepCache cache;
    for (int pass = 0; pass < 3; ++pass)
    {
        std::function<bool(float, float)> accept;
        if (pass == 0)
            accept = [&](float x, float y) { return offSpike(x, y) && inReach(x, y); };
        else if (pass == 1)
            accept = offSpike;

        Position const spot = FindNearestPositionClearOfHazards(bot, hazards, ANUBARAK_TANK_STEP_SEARCH, 1.5f,
                                                                static_cast<float>(M_PI) / 8.0f, &prefer, accept,
                                                                &cache);
        if (spot == Position())
            continue;

        out = spot;
        return true;
    }

    return false;
}

Position GetAnubarakPatchSafeLeg(Player* bot, Position const& to)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return to;

    Position const from = bot->GetPosition();
    Position const* cut = nullptr;
    std::vector<Position> const patches = PatchPositions(bot, *state);
    for (Position const& patch : patches)
        if (PathClips(from, to, patch) && (!cut || Dist2d(from, patch) < Dist2d(from, *cut)))
            cut = &patch;

    return cut ? DetourWaypoint(bot, *cut, to) : to;
}

bool GetAnubarakScarabKite(PlayerbotAI* botAI, Position& out)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || IsAnubarakTankPlayer(bot) || !AnubarakEngaged(botAI))
        return false;

    AnubarakState const* state = StateOf(botAI);
    Creature* scarab = state ? ScarabOnBot(bot, *state) : nullptr;
    if (!scarab)
        return false;

    AnubarakGripDuty grip;
    Position gather;
    if (bot->HasAura(SPELL_MARK) || IsAnubarakEscort(botAI) || GetAnubarakDutySphere(bot) ||
        GetAnubarakGripDuty(bot, grip) || IsAnubarakDodgeHeld(botAI))
        return false;

    if (scarab->HasAura(SPELL_SCARAB_DETERMINATION) || (AnubarakGathers(botAI) && GatherCentre(bot, *state, gather)))
        return false;

    return ScarabKiteStep(bot, *state, scarab, out);
}

bool GetAnubarakGatherSpot(Player* bot, Position& out)
{
    AnubarakState const* state = GatherState(bot);
    Position gather;
    if (!state || !GatherCentre(bot, *state, gather))
        return false;

    if (bot->GetGUID() == state->mainTank)
    {
        Vec2 const away = Delta(state->submergePos, gather);
        float const length = Length(away);
        out = length > 1.0f ? Offset(gather, {away.x / length, away.y / length}, ANUBARAK_GATHER_TANK_EDGE) : gather;
        return true;
    }

    float const angle = static_cast<float>(bot->GetGUID().GetCounter() % ANUBARAK_RING_BEARINGS) *
                        ANUBARAK_RING_BEARING_STEP_DEG * ANUBARAK_DEG_TO_RAD;
    out = Offset(gather, {std::cos(angle), std::sin(angle)}, ANUBARAK_GATHER_SPREAD);
    return true;
}

bool AnubarakGathers(PlayerbotAI* botAI) { return botAI && GatherState(botAI->GetBot()); }

bool GetAnubarakGatherScarab(PlayerbotAI* botAI, AnubarakGatherScarab& out)
{
    out = AnubarakGatherScarab();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AnubarakState const* state = bot && IsToCDpsBot(bot) && PlayerbotAI::IsMelee(bot) ? GatherState(bot) : nullptr;
    Position gather;
    if (!state || !GatherCentre(bot, *state, gather))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    Creature* scarab = target ? target->ToCreature() : nullptr;
    if (!scarab || !scarab->IsAlive() || scarab->GetEntry() != static_cast<uint32>(ToCNpcs::NPC_SWARM_SCARAB) ||
        scarab->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
        Dist2d(scarab->GetPosition(), gather) > ANUBARAK_GATHER_SCARAB_REACH)
        return false;

    out.scarab = scarab;
    if (bot->IsWithinMeleeRange(scarab))
        return true;

    Vec2 toward = Delta(scarab->GetPosition(), bot->GetPosition());
    float const length = Length(toward);
    toward = length > 0.1f ? Vec2{toward.x / length, toward.y / length} : Vec2{1.0f, 0.0f};
    float const reach = std::max(bot->GetMeleeRange(scarab) - ANUBARAK_GATHER_SCARAB_STEP_MARGIN, 0.0f);
    Position const to = ValidateFloorPoint(bot, Offset(scarab->GetPosition(), toward, std::min(reach, length)));
    std::vector<Position> const patches = PatchPositions(bot, *state);
    if (AnubarakSpikeDangerAt(bot, to) || !AnubarakWalkClearOfSpike(bot, to) ||
        std::any_of(patches.begin(), patches.end(),
                    [&to](Position const& patch) { return Dist2d(to, patch) < ANUBARAK_TANK_KEEPOUT; }))
    {
        out.scarab = nullptr;
        return false;
    }

    out.walk = true;
    out.to = to;
    return true;
}

bool AnubarakScarabVictimStands(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AnubarakState const* state = bot && !IsAnubarakTankPlayer(bot) ? GatherState(bot) : nullptr;
    Position gather;
    return state && GatherCentre(bot, *state, gather) &&
           Dist2d(bot->GetPosition(), gather) <= ANUBARAK_GATHER_SCARAB_REACH && ScarabOnBot(bot, *state);
}

bool AnubarakHealerStandApplies(PlayerbotAI* botAI) { return botAI && HealerStandState(botAI->GetBot()); }

bool AnubarakHealerStandWaits(Player* bot)
{
    Creature* boss = nullptr;
    AnubarakState const* state = bot ? BehindWindow(bot, boss) : nullptr;
    return state && (AnyTankLow(bot, *state) || SwarmFloorHeal(GET_PLAYERBOT_AI(bot)));
}

bool GetAnubarakHealerStand(Player* bot, Position& out)
{
    AnubarakState const* state = HealerStandState(bot);
    if (!state)
        return false;

    if (BehindStand(bot, out))
        return true;

    std::vector<ObjectGuid> const healers = HealerBots(bot);
    size_t index = static_cast<size_t>(
        std::distance(healers.begin(), std::find(healers.begin(), healers.end(), bot->GetGUID())));
    size_t count = std::max<size_t>(healers.size(), 1);
    std::vector<Position> const patches = PatchPositions(bot, *state);
    auto const clear = [&patches](Position const& slot)
    {
        return std::none_of(patches.begin(), patches.end(), [&slot](Position const& patch)
                            { return Dist2d(slot, patch) < ANUBARAK_HEALER_PATCH_CLEARANCE; });
    };

    Position centre = state->raidPoint;
    Position const spots[2] = {state->spot0, state->spot1};
    Player* mainTank = state->mainTank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state->mainTank);
    bool split = false;
    if (Dist2d(spots[0], spots[1]) >= ANUBARAK_HEALER_SPLIT_GAP && index < healers.size())
    {
        Position const& spot = spots[index % 2];
        Vec2 const toward = Delta(spot, state->raidPoint);
        float const length = Length(toward);
        Position const own = length > 1.0f
                                 ? Offset(spot, {toward.x / length, toward.y / length},
                                          std::min(length, ANUBARAK_HEALER_SIDE_OFFSET))
                                 : state->raidPoint;
        if (clear(own) && (!mainTank || !mainTank->IsAlive() ||
                           Dist2d(own, mainTank->GetPosition()) <= ANUBARAK_HEALER_MAIN_TANK_REACH))
        {
            centre = own;
            count = (healers.size() - index % 2 + 1) / 2;
            index /= 2;
            split = true;
        }
    }

    if (mainTank && mainTank->IsAlive() && Dist2d(centre, mainTank->GetPosition()) > ANUBARAK_HEALER_MAIN_TANK_REACH)
    {
        bool const sides = !split && healers.size() > 1 && index < healers.size() &&
                           std::any_of(
                               std::begin(state->sideTanks), std::end(state->sideTanks),
                               [&](ObjectGuid const& guid)
                               {
                                   Player* tank = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, guid);
                                   return tank && tank->IsAlive() &&
                                          Dist2d(centre, tank->GetPosition()) <= ANUBARAK_HEALER_MAIN_TANK_REACH;
                               });
        bool const follows = !sides || index % 2 == 1;
        if (sides)
        {
            count = follows ? healers.size() / 2 : (healers.size() + 1) / 2;
            index /= 2;
        }

        Vec2 const toward = Delta(centre, mainTank->GetPosition());
        float const length = Length(toward);
        Position const raw =
            Offset(centre, {toward.x / length, toward.y / length}, length - ANUBARAK_HEALER_MAIN_TANK_REACH);
        Position valid;
        if (follows && clear(raw) && OnFloor(bot, raw, valid))
            centre = valid;
    }

    float const base = 2.0f * static_cast<float>(M_PI) * static_cast<float>(index) / static_cast<float>(count);
    for (uint32 turn = 0; turn < ANUBARAK_HEALER_SLOT_TRIES; ++turn)
    {
        float const angle = base + 2.0f * static_cast<float>(M_PI) * static_cast<float>(turn) /
                                       static_cast<float>(ANUBARAK_HEALER_SLOT_TRIES);
        Position const slot = Offset(centre, {std::cos(angle), std::sin(angle)}, ANUBARAK_GATHER_SPREAD);
        if (clear(slot))
        {
            out = slot;
            return true;
        }
    }

    out = centre;
    return true;
}

static AnubarakState const* RangedBehindState(Player* bot, Creature*& boss)
{
    PlayerbotAI* botAI = bot && bot->IsAlive() && BehindRanged(bot) ? GET_PLAYERBOT_AI(bot) : nullptr;
    AnubarakState const* state = botAI && AnubarakHeroic(bot) ? StateOf(botAI) : nullptr;
    boss = state && state->phaseValue == AnubarakPhase::Swarm ? GetAnubarak(bot) : nullptr;
    if (!boss || GetAnubarakDutySphere(bot) || GetAnubarakBattleResTarget(botAI))
        return nullptr;

    return state;
}

bool GetAnubarakRangedStand(Player* bot, Position& out)
{
    Creature* boss = nullptr;
    AnubarakState const* state = RangedBehindState(bot, boss);
    if (!state)
        return false;

    auto const mine = state->behindStands.find(bot->GetGUID());
    if (mine == state->behindStands.end())
        return false;

    out = mine->second;
    return true;
}

bool AnubarakRangedStandApplies(PlayerbotAI* botAI)
{
    Position stand;
    return botAI && GetAnubarakRangedStand(botAI->GetBot(), stand);
}

bool AnubarakHealerStandDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || !PlayerbotAI::IsHeal(bot))
        return false;

    Position slot;
    if (!GetAnubarakHealerStand(bot, slot) || IsAnubarakDodgeHeld(botAI) || UnitOnPermafrost(bot))
        return false;

    AnubarakBurrowerLead lead;
    if (GetAnubarakBurrowerLead(botAI, lead))
        return false;

    bool const off = bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) > ANUBARAK_HEALER_STAND_LEAVE;
    if (off && AnubarakHealerStandWaits(bot))
        return bot->isMoving();

    return off;
}

bool AnubarakRangedStandDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || !PlayerbotAI::IsRangedDps(bot))
        return false;

    Position stand;
    if (!GetAnubarakRangedStand(bot, stand) || IsAnubarakDodgeHeld(botAI) || UnitOnPermafrost(bot))
        return false;

    AnubarakBurrowerLead lead;
    if (GetAnubarakBurrowerLead(botAI, lead))
        return false;

    return bot->GetExactDist2d(stand.GetPositionX(), stand.GetPositionY()) > ANUBARAK_HEALER_STAND_LEAVE;
}

void RefreshBehind(PlayerbotAI* botAI, AnubarakState& state)
{
    Player* bot = botAI->GetBot();
    Creature* boss = nullptr;
    if (HealerStandState(bot) && BehindWindow(bot, boss))
    {
        auto const mine = state.behindStands.find(bot->GetGUID());
        std::vector<Position> const patches = PatchPositions(bot, state);
        bool const lost =
            mine != state.behindStands.end() &&
            (!OffPatches(mine->second, patches) ||
             !HealerBehindFits(BehindReferences(bot, state, boss), mine->second, ANUBARAK_BEHIND_KEEP_SLACK));
        RefreshBehindStands(bot, state, boss, lost);
        return;
    }

    if (!RangedBehindState(bot, boss))
        return;

    auto const mine = state.behindStands.find(bot->GetGUID());
    std::vector<Position> const patches = PatchPositions(bot, state);
    bool const lost =
        mine != state.behindStands.end() &&
        (!OffPatches(mine->second, patches) || Dist2d(mine->second, BehindBossRef(bot, boss)) >
                                                   ANUBARAK_BEHIND_RANGED_BOSS_REACH + ANUBARAK_BEHIND_KEEP_SLACK);
    RefreshBehindStands(bot, state, boss, lost);
}
}
