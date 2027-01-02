/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakTargets.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakSends.h"
#include "AnubarakSpheres.h"
#include "AnubarakStands.h"
#include "AnubarakTanks.h"
#include "AnubarakThreat.h"
#include "Creature.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr uint32 ANUBARAK_BERSERK_MS = 600000;
constexpr float ANUBARAK_SWARM_BERSERK_MARGIN_S = 30.0f;

bool SwarmBerserkBehind(AnubarakState const& state, Creature* boss, uint32 now)
{
    uint32 const since = getMSTimeDiff(state.swarmMs, now);
    if (!state.swarm || since < ANUBARAK_SWARM_TTD_WINDOW_MS)
        return false;

    float const health = boss->GetHealthPct();
    float const perS = (state.swarmHpPct - health) * IN_MILLISECONDS / since;
    float const berserkLeftS =
        static_cast<float>(static_cast<int32>(state.pullMs + ANUBARAK_BERSERK_MS - now)) / IN_MILLISECONDS;
    return perS <= 0.0f || health / perS > berserkLeftS - ANUBARAK_SWARM_BERSERK_MARGIN_S;
}

constexpr float ANUBARAK_MELEE_LOOSE_BURROWER = 10.0f;
constexpr float ANUBARAK_MELEE_BOSS_REACH_SLACK = 1.0f;
constexpr float ANUBARAK_MELEE_STAND_ARRIVE = 1.5f;
constexpr float ANUBARAK_MELEE_STAND_DRIFT = 1.5f;
constexpr float ANUBARAK_MELEE_LAST_PCT = 50.0f;

Creature* LooseBurrowerNear(Player* bot, AnubarakState const& state)
{
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, state);
    Creature* nearest = nullptr;
    float nearestDist = ANUBARAK_MELEE_LOOSE_BURROWER;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        Unit* victim = burrower->GetVictim();
        Player* player = victim ? victim->ToPlayer() : nullptr;
        auto const owner = owners.find(burrower->GetGUID());
        if (!player || IsAnubarakTankPlayer(player) || burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
            LeftToSideTank(bot, state, burrower) ||
            (owner != owners.end() && UsableSideTank(bot, state, owner->second)))
            continue;

        float const dist = bot->GetExactDist2d(burrower);
        if (dist <= nearestDist)
        {
            nearest = burrower;
            nearestDist = dist;
        }
    }

    return nearest;
}

bool IsAnubarakSkullTarget(Unit* unit)
{
    uint32 const entry = unit->GetEntry();
    return unit->IsCreature() && (entry == static_cast<uint32>(ToCNpcs::NPC_ANUBARAK) ||
                                  entry == static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER) ||
                                  entry == static_cast<uint32>(ToCNpcs::NPC_SWARM_SCARAB));
}

Creature* NearestDpsScarab(Player* bot, AnubarakState const& state, float reach = ANUBARAK_SCARAB_PICKUP_RANGE)
{
    Creature* nearest = nullptr;
    float nearestDist = reach;
    for (Creature* scarab : ResolveAlive(bot, state.scarabs))
    {
        if (scarab->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || scarab->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ||
            !scarab->IsInCombat())
            continue;

        float const dist = bot->GetExactDist2d(scarab);
        if (dist <= nearestDist)
        {
            nearest = scarab;
            nearestDist = dist;
        }
    }

    return nearest;
}

Creature* GatheredMeleeScarab(Player* bot, AnubarakState const& state)
{
    Position gather;
    bool const centre = GatherCentre(bot, state, gather);
    Creature* nearest = nullptr;
    float nearestDist = 0.0f;
    for (Creature* scarab : ResolveAlive(bot, state.scarabs))
    {
        if (scarab->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || scarab->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ||
            !scarab->IsInCombat() ||
            (!bot->IsWithinMeleeRange(scarab) &&
             (!centre || Dist2d(scarab->GetPosition(), gather) > ANUBARAK_GATHER_SCARAB_REACH)))
            continue;

        float const dist = bot->GetExactDist2d(scarab);
        if (!nearest || dist < nearestDist)
        {
            nearest = scarab;
            nearestDist = dist;
        }
    }

    return nearest;
}

struct MeleeRing
{
    float reach;
    float clearance;
};

MeleeRing MeleeBurrowerRing(Player* bot, AnubarakState const& state, Unit const* burrower)
{
    if (state.phaseValue == AnubarakPhase::Swarm && AnubarakHeroic(bot))
        return {bot->GetMeleeRange(burrower) - ANUBARAK_SWARM_MELEE_REACH_MARGIN,
                ANUBARAK_SWARM_MELEE_PATCH_CLEARANCE};

    return {ANUBARAK_MELEE_BURROWER_REACH, ANUBARAK_MELEE_PATCH_CLEARANCE};
}

bool BurrowerNearPatch(Creature* burrower, std::vector<Position> const& patches, MeleeRing const& ring)
{
    return std::any_of(patches.begin(), patches.end(), [burrower, &ring](Position const& patch)
                       { return Dist2d(burrower->GetPosition(), patch) < ring.clearance + ring.reach; });
}

constexpr float ANUBARAK_MELEE_STAND_TURNS_DEG[] = {0.0f,   20.0f, -20.0f, 40.0f,  -40.0f, 60.0f,
                                                    -60.0f, 80.0f, -80.0f, 100.0f, -100.0f};

bool MeleeBurrowerStand(Player* bot, Creature* burrower, std::vector<Position> const& patches, MeleeRing const& ring,
                        bool floorChecked, Position& out)
{
    Creature* boss = GetAnubarak(bot);
    if (boss && boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        boss = nullptr;

    Position const at = burrower->GetPosition();
    Position const* nearest = nullptr;
    for (Position const& patch : patches)
        if (!nearest || Dist2d(at, patch) < Dist2d(at, *nearest))
            nearest = &patch;

    if (!nearest)
        return false;

    Vec2 away = Delta(*nearest, at);
    float const length = Length(away);
    away = length > 0.1f ? Vec2{away.x / length, away.y / length} : Vec2{1.0f, 0.0f};

    float const outer = std::min(ring.reach + 0.5f, bot->GetMeleeRange(burrower));
    auto const clear = [&](Position const& point)
    {
        return Dist2d(point, at) <= outer &&
               std::none_of(patches.begin(), patches.end(), [&point, &ring](Position const& patch)
                            { return Dist2d(point, patch) < ring.clearance; });
    };

    float const bossReach = boss ? bot->GetMeleeRange(boss) - ANUBARAK_MELEE_BOSS_REACH_SLACK : 0.0f;
    struct Candidate
    {
        uint8 tier;
        float dist;
        Position pos;
    };

    std::vector<Candidate> candidates;
    for (float degrees : ANUBARAK_MELEE_STAND_TURNS_DEG)
    {
        Position const raw = Offset(at, Rotate(away, degrees * ANUBARAK_DEG_TO_RAD), ring.reach);
        if (!clear(raw))
            continue;

        uint8 tier = 2;
        float dist = boss ? Dist2d(boss->GetPosition(), raw) : Dist2d(bot->GetPosition(), raw);
        if (boss && dist <= bossReach)
        {
            tier = boss->HasInArc(static_cast<float>(M_PI), &raw) ? 1 : 0;
            dist = Dist2d(bot->GetPosition(), raw);
        }

        candidates.push_back({tier, dist, raw});
    }

    std::sort(candidates.begin(), candidates.end(), [](Candidate const& a, Candidate const& b)
              { return a.tier != b.tier ? a.tier < b.tier : a.dist < b.dist; });

    for (Candidate const& candidate : candidates)
    {
        Position valid = candidate.pos;
        if (floorChecked && (!OnFloor(bot, candidate.pos, valid) || !clear(valid)))
            continue;

        out = valid;
        return true;
    }

    return false;
}

bool MeleeReachesBurrower(Player* bot, AnubarakState const& state, Creature* burrower)
{
    std::vector<Position> const patches = PatchPositions(bot, state);
    MeleeRing const ring = MeleeBurrowerRing(bot, state, burrower);
    Position stand;
    return !BurrowerNearPatch(burrower, patches, ring) ||
           MeleeBurrowerStand(bot, burrower, patches, ring, false, stand);
}

bool MeleeTakesLast(Player* bot, AnubarakState const& state, uint8 side)
{
    Creature* focus = FocusOf(bot, state, side);
    if (!focus)
        return false;

    thread_local ToCGroupMemo<bool> takesMemo[2];
    return takesMemo[side].Get(bot, [&](bool& takes)
    {
        for (auto const& [guid, served] : state.dpsSide)
        {
            Player* member = served == side ? ObjectAccessor::GetPlayer(*bot, guid) : nullptr;
            if (member && member->IsAlive() && PlayerbotAI::IsMelee(member) &&
                MeleeReachesBurrower(member, state, focus))
            {
                takes = true;
                return;
            }
        }
    }, focus->GetGUID());
}

Creature* SwarmLeftover(Player* bot, AnubarakState const& state, int8 side)
{
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, state);
    Creature* best = nullptr;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        auto const owner = owners.find(burrower->GetGUID());
        if (!state.swarmBurrowers.count(burrower->GetGUID()) || owner == owners.end() ||
            (side >= 0 && owner->second != side) || !IsFocusableBurrower(bot, state, burrower) ||
            !MeleeReachesBurrower(bot, state, burrower) || AnubarakBurrowerThreatCapped(bot, burrower))
            continue;

        float const pct = burrower->GetHealthPct();
        if (!best || pct < best->GetHealthPct() ||
            (!(best->GetHealthPct() < pct) && burrower->GetGUID() < best->GetGUID()))
            best = burrower;
    }

    return best;
}
}

Creature* AnubarakSideMeleeFocus(Player* bot)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state || state->phaseValue != AnubarakPhase::Submerged || !state->sideMelee.count(bot->GetGUID()) ||
        bot->HasAura(SPELL_MARK))
        return nullptr;

    int8 const side = DpsSideOf(bot, *state);
    Creature* focus = side >= 0 ? FocusOf(bot, *state, static_cast<uint8>(side)) : nullptr;
    if (!focus || !focus->IsAlive() || focus->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
        !MeleeReachesBurrower(bot, *state, focus) || AnubarakBurrowerThreatCapped(bot, focus))
        return nullptr;

    return focus;
}

Unit* GetAnubarakDpsTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!IsToCDpsBot(bot) || !AnubarakEngaged(botAI))
        return nullptr;

    AnubarakState const* state = StateOf(botAI);
    if (!state)
        return nullptr;

    if (PlayerbotAI::IsRangedDps(bot) && GetAnubarakSphereToShoot(bot))
        return nullptr;

    AnubarakGripDuty grip;
    if (GetAnubarakGripDuty(bot, grip) && grip.step != AnubarakGripStep::Hold)
        return nullptr;

    Creature* focus[2] = {FocusOf(bot, *state, 0), FocusOf(bot, *state, 1)};
    int8 const side = DpsSideOf(bot, *state);
    bool const melee = PlayerbotAI::IsMelee(bot);
    bool const swarm = state->phaseValue == AnubarakPhase::Swarm && AnubarakHeroic(bot);
    AnubarakRangedSide const ranged = swarm ? GetAnubarakRangedSide(bot, *state) : AnubarakRangedSide();
    if (swarm && !melee)
        for (uint8 i = 0; i < 2; ++i)
            if (ranged.last[i] && MeleeTakesLast(bot, *state, i))
                focus[i] = nullptr;

    int8 const first = !melee && ranged.side >= 0 ? ranged.side : side;
    Creature* own = first >= 0 ? focus[first] : (focus[0] ? focus[0] : focus[1]);
    Creature* other = first >= 0 ? focus[1 - first] : nullptr;
    if (own && melee && !MeleeReachesBurrower(bot, *state, own))
        own = nullptr;

    bool const capped = own && AnubarakBurrowerThreatCapped(bot, own);
    if (capped)
        own = nullptr;

    bool const otherCapped = other && !melee && AnubarakBurrowerThreatCapped(bot, other);
    if (otherCapped)
        other = nullptr;

    if (!melee && ranged.side >= 0 && !own)
        std::swap(own, other);

    if (Unit* skull = GetToCHumanSkull(botAI, &IsAnubarakSkullTarget))
        return skull;

    bool const gathered = melee && AnubarakGathers(botAI);
    if (gathered)
        if (Creature* scarab = GatheredMeleeScarab(bot, *state))
            return scarab;

    if (melee)
        if (Creature* loose = LooseBurrowerNear(bot, *state))
            return loose;

    if (melee && !gathered)
        if (Creature* sideFocus = AnubarakSideMeleeFocus(bot))
            return sideFocus;

    if (gathered)
        return nullptr;

    if (state->push && state->phaseValue == AnubarakPhase::Surface && !AnubarakThreatCapped(bot))
        if (Creature* him = GetAnubarak(bot); him && !him->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            return him;

    if (swarm && !melee)
        if (Creature* send = GetAnubarakSendTarget(bot, *state))
            return send;

    bool const swarmMelee = melee && swarm;
    if (own && swarmMelee && side >= 0 && ranged.last[side] &&
        (ranged.up[side] == 1 || own->GetHealthPct() < ANUBARAK_MELEE_LAST_PCT))
        return own;

    if (own && swarmMelee)
        if (Creature* him = GetAnubarak(bot); him && SwarmBerserkBehind(*state, him, getMSTime()))
        {
            Creature* left = state->swarmBurrowers.count(own->GetGUID()) ? own : SwarmLeftover(bot, *state, side);
            return left ? left : him;
        }

    if (own)
        return own;

    bool const surfaced = state->phaseValue == AnubarakPhase::Surface || state->phaseValue == AnubarakPhase::Swarm;
    if (surfaced)
        if (Creature* scarab = melee ? NearestDpsScarab(bot, *state, ANUBARAK_GATHER_MELEE_SCARAB)
                                     : NearestDpsScarab(bot, *state))
            return scarab;

    if (!melee && other)
        return other;

    if (swarmMelee)
        if (Creature* left = SwarmLeftover(bot, *state, side))
            return left;

    Creature* boss = GetAnubarak(bot);
    if (boss && !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        return boss;

    if (Creature* scarab = state->phaseValue == AnubarakPhase::Submerged ? NearestDpsScarab(bot, *state) : nullptr)
        return scarab;

    return nullptr;
}

bool GetAnubarakMeleeBurrowerStand(Player* bot, Creature* burrower, Position& out)
{
    AnubarakState const* state = bot && burrower ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    AnubarakMine* mine = state ? Mine(bot) : nullptr;
    if (!mine)
        return false;

    std::vector<Position> const patches = PatchPositions(bot, *state);
    MeleeRing const ring = MeleeBurrowerRing(bot, *state, burrower);
    if (!BurrowerNearPatch(burrower, patches, ring))
        return false;

    std::optional<MeleeStandLatch> const& held = mine->meleeStand;
    if (held && held->burrower == burrower->GetGUID() &&
        Dist2d(burrower->GetPosition(), held->at) <= ANUBARAK_MELEE_STAND_DRIFT &&
        Dist2d(burrower->GetPosition(), held->stand) <= bot->GetMeleeRange(burrower) &&
        std::none_of(patches.begin(), patches.end(), [&held, &ring](Position const& patch)
                     { return Dist2d(held->stand, patch) < ring.clearance; }))
    {
        out = held->stand;
        return true;
    }

    if (!MeleeBurrowerStand(bot, burrower, patches, ring, true, out))
        return false;

    mine->meleeStand = MeleeStandLatch{burrower->GetGUID(), burrower->GetPosition(), out};
    return true;
}

bool AnubarakMeleeBurrowerStandApplies(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!IsToCDpsBot(bot) || !PlayerbotAI::IsMelee(bot) || bot->HasAura(SPELL_MARK) || !AnubarakEngaged(botAI))
        return false;

    AnubarakState const* state = StateOf(botAI);
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    Creature* burrower = target ? target->ToCreature() : nullptr;
    if (!state || !burrower || burrower->GetEntry() != static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER))
        return false;

    std::vector<Position> const patches = PatchPositions(bot, *state);
    MeleeRing const ring = MeleeBurrowerRing(bot, *state, burrower);
    Position stand;
    return BurrowerNearPatch(burrower, patches, ring) && MeleeBurrowerStand(bot, burrower, patches, ring, false, stand);
}

bool AnubarakMeleeNeedsBurrowerStand(PlayerbotAI* botAI)
{
    if (!AnubarakMeleeBurrowerStandApplies(botAI))
        return false;

    Player* bot = botAI->GetBot();
    Unit* burrower = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    AnubarakState const* state = StateOf(botAI);
    std::vector<Position> const patches = PatchPositions(bot, *state);
    float const clearance = MeleeBurrowerRing(bot, *state, burrower).clearance;
    bool const clear = std::none_of(patches.begin(), patches.end(), [bot, clearance](Position const& patch)
                                    { return Dist2d(bot->GetPosition(), patch) < clearance; });
    if (!clear || !bot->IsWithinMeleeRange(burrower))
        return true;

    AnubarakMine const* mine = MineOf(bot);
    return mine && mine->meleeStand && mine->meleeStand->burrower == burrower->GetGUID() &&
           Dist2d(bot->GetPosition(), mine->meleeStand->stand) > ANUBARAK_MELEE_STAND_ARRIVE;
}
}
