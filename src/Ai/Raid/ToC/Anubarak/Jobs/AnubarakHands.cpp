/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakHands.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "AnubarakCommon.h"
#include "AnubarakDodge.h"
#include "AnubarakKite.h"
#include "AnubarakPhases.h"
#include "AnubarakSideTanks.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "PaladinHelper.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCData.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_KITE_CATCH_HORIZON_S = 20.0f;

constexpr float ANUBARAK_KITE_HAND_RESERVE_S = 2.5f;
constexpr float ANUBARAK_KITE_HAND_CLOSE_S = 1.5f;
constexpr float ANUBARAK_KITE_OWN_AFTER_HAND_S = 0.8f;

constexpr float ANUBARAK_KITE_OWN_LOW_HEALTH_PCT = 50.0f;

constexpr uint32 ANUBARAK_PROTECT_CLAIM_MS = 1500;

ProtectClaim const* DeriveProtection(Player* bot, AnubarakState* state)
{
    if (!state)
        return nullptr;

    ProtectClaim& claim = state->protect;
    uint32 const now = getMSTime();
    if (claim.memoValid && claim.memoMs == now)
        return &claim;

    claim.memoValid = true;
    claim.memoMs = now;
    claim.need = false;
    claim.spikeInImmunityRange = false;
    claim.spikeFaster = false;
    claim.standReachable = false;
    claim.heroic = AnubarakHeroic(bot);
    claim.selfDue = false;

    Creature* spike = GetPursuingSpike(bot);
    Player* kiter = spike ? GetSpikeTarget(bot) : nullptr;
    ObjectGuid const kiterGuid = kiter ? kiter->GetGUID() : ObjectGuid::Empty;
    if (kiterGuid != claim.kiter)
    {
        claim.kiter = kiterGuid;
        claim.protector.Clear();
        claim.passed.clear();
    }

    if (!kiter)
        return &claim;

    float const spikeDist = Dist2d(spike->GetPosition(), kiter->GetPosition());
    bool const immune = AnubarakKiterImmune(kiter);
    bool const forbearance = kiter->HasAura(SPELL_FORBEARANCE);
    KitePlan const* plan = &PlanKite(kiter, spike, *state);
    float const catchLeft = CatchLeftS(*plan);
    bool const caught = catchLeft >= 0.0f;
    float const impaleMs = (caught ? catchLeft : ANUBARAK_KITE_CATCH_HORIZON_S) * IN_MILLISECONDS;

    AnubarakKiteBoost boost;
    int const boostTick = plan->candidate.boostTick;
    bool const boostFirst = GET_PLAYERBOT_AI(kiter) && claim.heroic && boostTick >= 0 &&
                            (plan->outcome.handS < 0.0f ||
                             static_cast<float>(boostTick) * AnubarakPursuit::TICK_S <= plan->outcome.handS) &&
                            ReadySpeedBoost(kiter, boost);
    bool const handDue =
        caught && impaleMs <= ANUBARAK_KITE_HAND_LEAD_S * IN_MILLISECONDS &&
        spikeDist <= ANUBARAK_IMPALE_REACH + std::max(0.0f, spike->GetSpeed(MOVE_RUN) - KiterRunSpeed(kiter)) *
                                                 ANUBARAK_KITE_HAND_CLOSE_S &&
        KiterRunSpeed(kiter) <= spike->GetSpeed(MOVE_RUN) && !boostFirst;
    claim.spikeInImmunityRange = spikeDist <= ANUBARAK_KITE_IMMUNITY_RANGE;
    claim.spikeFaster = caught;

    using AnubarakKitePlanner::Ending;
    bool const handKite = HandKite(*plan);
    bool const selfHand = handKite && plan->hand == kiterGuid;
    bool const ownPlanned = plan->outcome.ownS >= 0.0f;
    claim.standReachable = (plan->outcome.ending == Ending::Patch || plan->outcome.ending == Ending::PatchHand) &&
                           !claim.spikeInImmunityRange;
    bool const teleportPlanned = plan->outcome.teleportS >= 0.0f;
    claim.need = !immune && !forbearance && !selfHand && handDue &&
                 (handKite || (!claim.standReachable && !ownPlanned && !teleportPlanned));
    ObjectGuid const planned = handKite && !selfHand ? plan->hand : ObjectGuid::Empty;

    if (!claim.protector.IsEmpty() && !immune)
    {
        Player* protector = ObjectAccessor::GetPlayer(*bot, claim.protector);
        if (!claim.need)
            claim.protector.Clear();
        else if (!protector || !protector->IsAlive() ||
                 getMSTimeDiff(claim.claimMs, now) >= ANUBARAK_PROTECT_CLAIM_MS)
        {
            claim.passed.push_back(claim.protector);
            claim.protector.Clear();
        }
    }

    if (claim.need && claim.protector.IsEmpty())
    {
        auto const serves = [&](Player* paladin)
        {
            return paladin && paladin != kiter && paladin->IsAlive() && GET_PLAYERBOT_AI(paladin) &&
                   std::find(claim.passed.begin(), claim.passed.end(), paladin->GetGUID()) == claim.passed.end() &&
                   paladin->IsWithinDistInMap(kiter, ANUBARAK_HOP_RANGE) && paladin->IsWithinLOSInMap(kiter) &&
                   HandReady(paladin);
        };

        Player* pick = planned.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, planned);
        if (!serves(pick) && state->standbyKiter == kiterGuid && !state->standby.IsEmpty())
            pick = ObjectAccessor::GetPlayer(*bot, state->standby);

        if (!serves(pick))
        {
            pick = nullptr;
            for (Player* paladin : ProtectorOrder(bot))
                if (serves(paladin))
                {
                    pick = paladin;
                    break;
                }
        }

        if (pick)
        {
            claim.protector = pick->GetGUID();
            claim.claimMs = now;
        }
    }

    if (!immune)
    {
        bool const ownDue = caught && impaleMs <= ANUBARAK_KITE_OWN_LEAD_S * IN_MILLISECONDS;
        bool const low = kiter->GetHealthPct() <= ANUBARAK_KITE_OWN_LOW_HEALTH_PCT;
        bool const ownNow = ownPlanned && low;
        bool const ownForced = claim.protector.IsEmpty() && !claim.standReachable &&
                               (low || KiterRunSpeed(kiter) <= spike->GetSpeed(MOVE_RUN));
        claim.selfDue = (selfHand && handDue && !forbearance) || ownNow || (ownDue && (ownPlanned || ownForced));
    }
    else if (plan->handLanded && plan->candidate.own && kiter->getClass() != CLASS_PALADIN && OwnImmunitySpell(kiter))
    {
        float const left = HandLeftS(kiter);
        claim.selfDue = left > 0.0f && left <= ANUBARAK_KITE_OWN_AFTER_HAND_S;
    }

    return &claim;
}

char const* ProtectRole(Player* bot, ProtectClaim const& claim)
{
    if (claim.need && claim.protector == bot->GetGUID())
        return "hop";

    if (claim.kiter != bot->GetGUID())
        return "none";

    return claim.selfDue ? "self" : "none";
}

constexpr float ANUBARAK_ESCORT_SHORT = 20.0f;
constexpr float ANUBARAK_ESCORT_SPIKE_CLEARANCE = 15.0f;
constexpr float ANUBARAK_ESCORT_SPIKE_CLEARANCE_FAST = ANUBARAK_SPIKE_CLEARANCE_FAST;
constexpr float ANUBARAK_ESCORT_RINGS[] = {15.0f, 20.0f, 25.0f};
constexpr float ANUBARAK_ESCORT_COMMIT_S = 4.0f;
constexpr float ANUBARAK_ESCORT_REAIM = 6.0f;
constexpr float ANUBARAK_ESCORT_CENTRE_REACH = 45.0f;
constexpr int ANUBARAK_ESCORT_TRACK_TICKS = 5;
constexpr float ANUBARAK_FREEDOM_HAND_DUE_S = 3.0f;

constexpr float ANUBARAK_SHADOW_TURNS_DEG[] = {0.0f, 15.0f, -15.0f, 30.0f, -30.0f};

static bool ShadowSpot(Player* paladin, Player* kiter, Creature* spike, std::vector<Position> const& patches,
                       float spikeClearance, float laneClearance, Position& out)
{
    Vec2 const toCenter = Delta(kiter->GetPosition(), ANUBARAK_ROOM_CENTER);
    float const length = Length(toCenter);
    Position const base =
        length > ANUBARAK_ESCORT_SHORT
            ? Offset(kiter->GetPosition(), {toCenter.x / length, toCenter.y / length}, ANUBARAK_ESCORT_SHORT)
            : ANUBARAK_ROOM_CENTER;
    auto const clear = [&](Position const& raw)
    {
        return Dist2d(raw, spike->GetPosition()) >= spikeClearance &&
               SegmentDistance2d(spike->GetPosition(), kiter->GetPosition(), raw) >= laneClearance &&
               Dist2d(raw, kiter->GetPosition()) <= ANUBARAK_HOP_RANGE - 1.0f &&
               std::none_of(patches.begin(), patches.end(), [&raw](Position const& patch)
                            { return Dist2d(raw, patch) < ANUBARAK_HEALER_PATCH_CLEARANCE; });
    };

    for (float degrees : ANUBARAK_SHADOW_TURNS_DEG)
    {
        Vec2 const arm = Rotate(Delta(ANUBARAK_ROOM_CENTER, base), degrees * ANUBARAK_DEG_TO_RAD);
        Position const raw = Offset(ANUBARAK_ROOM_CENTER, arm, 1.0f);
        Position valid;
        if (clear(raw) && OnFloor(paladin, raw, valid))
        {
            out = valid;
            return true;
        }
    }

    std::vector<Position> ring;
    for (float radius : ANUBARAK_ESCORT_RINGS)
        for (uint32 i = 0; i < ANUBARAK_RING_BEARINGS; ++i)
        {
            float const angle = static_cast<float>(i) * ANUBARAK_RING_BEARING_STEP_DEG * ANUBARAK_DEG_TO_RAD;
            Position const raw = Offset(kiter->GetPosition(), {std::cos(angle), std::sin(angle)}, radius);
            if (clear(raw))
                ring.push_back(raw);
        }

    std::sort(ring.begin(), ring.end(), [paladin](Position const& a, Position const& b)
              { return Dist2d(paladin->GetPosition(), a) < Dist2d(paladin->GetPosition(), b); });
    for (Position const& raw : ring)
    {
        Position valid;
        if (OnFloor(paladin, raw, valid))
        {
            out = valid;
            return true;
        }
    }

    return false;
}

static bool CatchPost(Player* paladin, Player* kiter, Creature* spike, AnubarakState& state, KitePlan const& plan,
                      float catchS, std::vector<Position> const& patches, float spikeClearance, float laneClearance,
                      Position& out)
{
    PlanPath const run = PathFrom(plan, kiter);
    AnubarakPursuit::Point const catchPoint = plan.outcome.catchPoint;
    Position const catchPos(catchPoint.x, catchPoint.y, kiter->GetPositionZ());
    EscortPostLatch& latch = state.escortPost;
    if (latch.valid && latch.kiter == kiter->GetGUID() && Dist2d(latch.catchPoint, catchPos) <= ANUBARAK_ESCORT_REAIM &&
        Dist2d(latch.post, spike->GetPosition()) >= spikeClearance &&
        SegmentDistance2d(spike->GetPosition(), catchPos, latch.post) >= laneClearance)
    {
        out = latch.post;
        return true;
    }

    latch = EscortPostLatch();
    AnubarakPursuit::EscortRules rules;
    rules.centre = ToPoint(ANUBARAK_ROOM_CENTER);
    rules.centreReach = ANUBARAK_ESCORT_CENTRE_REACH;
    rules.patchClearance = ANUBARAK_HEALER_PATCH_CLEARANCE;
    rules.trackClearance = spikeClearance;
    rules.laneClearance = laneClearance;
    std::vector<AnubarakPursuit::Point> points;
    for (Position const& patch : patches)
        points.push_back(ToPoint(patch));

    std::vector<AnubarakPursuit::Point> const track =
        AnubarakPursuit::SpikeTrack(PursuitSpike(spike), run, catchS, ANUBARAK_ESCORT_TRACK_TICKS);
    for (AnubarakPursuit::Point const& post :
         AnubarakPursuit::EscortPosts(catchPoint, ToPoint(spike->GetPosition()), ToPoint(kiter->GetPosition()),
                                      ToPoint(paladin->GetPosition()), track, points, rules))
    {
        Position valid;
        if (OnFloor(paladin, Position(post.x, post.y, paladin->GetPositionZ()), valid))
        {
            latch = {true, kiter->GetGUID(), catchPos, valid};
            out = valid;
            return true;
        }
    }

    return false;
}

constexpr float ANUBARAK_ESCORT_PATCH_RINGS[] = {15.0f, 17.5f, 20.0f};

static bool PatchPost(Player* paladin, Player* kiter, Creature* spike, AnubarakState& state, KitePlan const& plan,
                      std::vector<Position> const& patches, float spikeClearance, float laneClearance, Position& out)
{
    Position const& centre = plan.patchPos;
    auto const clear = [&](Position const& raw)
    {
        return Dist2d(raw, spike->GetPosition()) >= spikeClearance &&
               SegmentDistance2d(spike->GetPosition(), centre, raw) >= laneClearance &&
               SegmentDistance2d(kiter->GetPosition(), centre, raw) >= laneClearance &&
               Dist2d(raw, ANUBARAK_ROOM_CENTER) <= ANUBARAK_ESCORT_CENTRE_REACH &&
               std::none_of(patches.begin(), patches.end(), [&raw](Position const& patch)
                            { return Dist2d(raw, patch) < ANUBARAK_HEALER_PATCH_CLEARANCE; });
    };

    EscortPatchLatch& latch = state.escortPatch;
    if (latch.valid && latch.kiter == kiter->GetGUID() && latch.patch == plan.patchGuid &&
        Dist2d(latch.post, spike->GetPosition()) >= spikeClearance)
    {
        out = latch.post;
        return true;
    }

    std::vector<Position> ring;
    for (float radius : ANUBARAK_ESCORT_PATCH_RINGS)
        for (uint32 i = 0; i < ANUBARAK_RING_BEARINGS; ++i)
        {
            float const angle = static_cast<float>(i) * ANUBARAK_RING_BEARING_STEP_DEG * ANUBARAK_DEG_TO_RAD;
            Position const raw = Offset(centre, {std::cos(angle), std::sin(angle)}, radius);
            if (clear(raw))
                ring.push_back(raw);
        }

    std::sort(ring.begin(), ring.end(), [paladin](Position const& a, Position const& b)
              { return Dist2d(paladin->GetPosition(), a) < Dist2d(paladin->GetPosition(), b); });
    for (Position const& raw : ring)
    {
        Position valid;
        if (OnFloor(paladin, raw, valid))
        {
            latch = {true, kiter->GetGUID(), plan.patchGuid, valid};
            out = valid;
            return true;
        }
    }

    return false;
}

static bool EscortSpot(Player* paladin, Player* kiter, Creature* spike, AnubarakState& state, KitePlan const& plan,
                       Position& out)
{
    std::vector<Position> const patches = PatchPositions(kiter, state);
    SpikeDodgeReach const reach = DodgeReach(paladin, spike);
    float const spikeClearance = spike->GetSpeed(MOVE_RUN) > paladin->GetSpeed(MOVE_RUN)
                                     ? ANUBARAK_ESCORT_SPIKE_CLEARANCE_FAST
                                     : ANUBARAK_ESCORT_SPIKE_CLEARANCE;
    EscortPatchLatch const& latched = state.escortPatch;
    AnubarakKiteBoost boost;
    bool const waits = plan.candidate.patch >= 0 && GET_PLAYERBOT_AI(kiter) &&
                       ((latched.valid && latched.kiter == kiter->GetGUID() && latched.patch == plan.patchGuid) ||
                        SpeedBoostRunning(kiter) || ReadySpeedBoost(kiter, boost));
    if (!waits)
        state.escortPatch = EscortPatchLatch();

    if (waits && PatchPost(paladin, kiter, spike, state, plan, patches, spikeClearance, reach.laneClearance, out))
        return true;

    float const catchS = CatchLeftS(plan);
    bool const commit = catchS >= 0.0f && catchS <= ANUBARAK_ESCORT_COMMIT_S;
    if (!commit)
        state.escortPost = EscortPostLatch();

    if (commit &&
        CatchPost(paladin, kiter, spike, state, plan, catchS, patches, spikeClearance, reach.laneClearance, out))
        return true;

    return ShadowSpot(paladin, kiter, spike, patches, spikeClearance, reach.laneClearance, out);
}

static Player* StandbyEscort(Player* kiter, AnubarakState& state)
{
    auto const qualifies = [kiter](Player* paladin)
    {
        PlayerbotAI* paladinAI =
            paladin && paladin != kiter && paladin->IsAlive() ? GET_PLAYERBOT_AI(paladin) : nullptr;
        return paladinAI && !paladin->HasAura(SPELL_MARK) && HandReady(paladin) && !HoldsSideBurrower(paladin);
    };

    if (state.standbyKiter == kiter->GetGUID() && !state.standby.IsEmpty())
    {
        Player* kept = ObjectAccessor::GetPlayer(*kiter, state.standby);
        if (qualifies(kept))
            return kept;
    }

    Player* best = nullptr;
    for (Player* paladin : ProtectorOrder(kiter))
        if (qualifies(paladin) && (!best || kiter->GetExactDist2d(paladin) < kiter->GetExactDist2d(best)))
            best = paladin;

    state.standbyKiter = kiter->GetGUID();
    state.standby = best ? best->GetGUID() : ObjectGuid::Empty;
    return best;
}

static EscortRead const* DeriveEscort(Player* bot, AnubarakState* state)
{
    if (!state)
        return nullptr;

    EscortRead& escort = state->escort;
    uint32 const now = getMSTime();
    if (escort.memoValid && escort.memoMs == now)
        return &escort;

    escort = EscortRead();
    escort.memoValid = true;
    escort.memoMs = now;

    Creature* spike = AnubarakHeroic(bot) ? GetPursuingSpike(bot) : nullptr;
    Player* kiter = spike ? GetSpikeTarget(bot) : nullptr;
    if (!kiter || AnubarakKiterImmune(kiter))
        return &escort;

    KitePlan const& plan = PlanKite(kiter, spike, *state);
    if (HandKite(plan) && plan.hand != kiter->GetGUID())
    {
        Player* paladin = ObjectAccessor::GetPlayer(*bot, plan.hand);
        if (!paladin || !paladin->IsAlive())
            return &escort;

        escort.paladin = plan.hand;
        escort.spotValid = EscortSpot(paladin, kiter, spike, *state, plan, escort.spot);
        return &escort;
    }

    Player* standby = GET_PLAYERBOT_AI(kiter) && !kiter->HasAura(SPELL_FORBEARANCE) ? StandbyEscort(kiter, *state)
                                                                                    : nullptr;
    if (!standby)
        return &escort;

    SpikeDodgeReach const reach = DodgeReach(standby, spike);
    float const spikeClearance = spike->GetSpeed(MOVE_RUN) > standby->GetSpeed(MOVE_RUN)
                                     ? ANUBARAK_ESCORT_SPIKE_CLEARANCE_FAST
                                     : ANUBARAK_ESCORT_SPIKE_CLEARANCE;
    escort.paladin = standby->GetGUID();
    escort.spotValid = ShadowSpot(standby, kiter, spike, PatchPositions(kiter, *state), spikeClearance,
                                  reach.laneClearance, escort.spot);
    return &escort;
}

static FreedomRead const* DeriveFreedom(Player* bot, AnubarakState* state)
{
    if (!state)
        return nullptr;

    FreedomRead& freedom = state->freedom;
    uint32 const now = getMSTime();
    if (freedom.memoValid && freedom.memoMs == now)
        return &freedom;

    freedom = FreedomRead();
    freedom.memoValid = true;
    freedom.memoMs = now;

    Player* kiter = GetSpikeTarget(bot);
    if (!kiter || !UnitOnPermafrost(kiter) || kiter->HasAura(ai::paladin::SPELL_HAND_OF_FREEDOM))
        return &freedom;

    ProtectClaim const* claim = DeriveProtection(bot, state);
    ObjectGuid const protector = claim ? claim->protector : ObjectGuid::Empty;
    ObjectGuid handDue;
    Creature* spike = AnubarakHeroic(bot) ? GetPursuingSpike(bot) : nullptr;
    if (spike)
    {
        KitePlan const& plan = PlanKite(kiter, spike, *state);
        float const left = CatchLeftS(plan);
        if (HandKite(plan) && left >= 0.0f && left <= ANUBARAK_FREEDOM_HAND_DUE_S)
            handDue = plan.hand;
    }

    auto const frees = [&](Player* paladin)
    {
        PlayerbotAI* paladinAI =
            paladin->getClass() == CLASS_PALADIN && paladin->IsAlive() ? GET_PLAYERBOT_AI(paladin) : nullptr;
        return paladinAI && paladin->GetGUID() != protector && paladin->GetGUID() != handDue &&
               !ai::paladin::HasAnyPaladinHandFromCaster(kiter, paladin) &&
               (paladin == kiter ||
                (paladin->IsWithinDistInMap(kiter, ANUBARAK_HOP_RANGE) && paladin->IsWithinLOSInMap(kiter))) &&
               paladinAI->CanCastSpell("hand of freedom", kiter);
    };

    freedom.kiter = kiter->GetGUID();
    if (frees(kiter))
    {
        freedom.paladin = kiter->GetGUID();
        return &freedom;
    }

    for (Player* paladin : ProtectorOrder(bot))
    {
        if (frees(paladin))
        {
            freedom.paladin = paladin->GetGUID();
            break;
        }
    }

    return &freedom;
}

AnubarakState const* PaladinStateOf(Player* bot)
{
    return bot && bot->getClass() == CLASS_PALADIN ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
}

ProtectClaim const* ProtectionOf(Player* bot)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    return state ? &state->protect : nullptr;
}
}

void RefreshProtection(Player* bot, AnubarakState* state) { DeriveProtection(bot, state); }

void RefreshPaladinDuties(Player* bot, AnubarakState* state)
{
    DeriveEscort(bot, state);
    DeriveFreedom(bot, state);
}

std::vector<Player*> ProtectorOrder(Player* bot)
{
    std::vector<std::pair<uint8, Player*>> ranked;
    ForEachGroupMember(bot, [&](Player* member)
    {
        PlayerbotAI* paladinAI =
            member->IsAlive() && member->getClass() == CLASS_PALADIN ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!paladinAI || member->HasAura(SPELL_MARK))
            return false;

        bool const tank = IsAnubarakTankPlayer(member);
        uint8 rank = 3;
        if (!tank)
            rank = PlayerbotAI::IsHeal(member) ? 2 : 0;
        else if (GetAnubarakBurrowerTankSide(member) >= 0 && !GetAnubarakBurrowerPick(paladinAI))
            rank = 1;

        ranked.emplace_back(rank, member);
        return false;
    });

    std::sort(ranked.begin(), ranked.end(), [](auto const& a, auto const& b)
              { return a.first != b.first ? a.first < b.first : a.second->GetGUID() < b.second->GetGUID(); });

    std::vector<Player*> order;
    for (auto const& entry : ranked)
        order.push_back(entry.second);

    return order;
}

bool GetAnubarakEscortSpot(Player* bot, Position& out)
{
    AnubarakState const* state = PaladinStateOf(bot);
    EscortRead const* escort = state ? &state->escort : nullptr;
    if (!escort || escort->paladin != bot->GetGUID() || !escort->spotValid)
        return false;

    out = escort->spot;
    return true;
}

bool AnubarakHandReserved(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN || !AnubarakHeroic(bot))
        return false;

    AnubarakState const* state = StateOf(botAI);
    if (!state)
        return false;

    KitePlan const& plan = state->kitePlan;
    ObjectGuid const guid = bot->GetGUID();
    bool const planned = HandKite(plan) && plan.hand == guid;
    bool const claimed = state->protect.protector == guid && state->protect.kiter == plan.kiter;
    if (!plan.valid || (!planned && !claimed))
        return false;

    float const left = CatchLeftS(plan);
    if (left < 0.0f || left > ANUBARAK_KITE_HAND_RESERVE_S)
        return false;

    Player* kiter = ObjectAccessor::GetPlayer(*bot, plan.kiter);
    return kiter && kiter->HasAura(SPELL_MARK) && !UnderHandOfProtection(kiter);
}

bool AnubarakSwarmFreedomHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN || !AnubarakLeechingSwarmActive(botAI))
        return false;

    Unit* target = botAI->IsMovementImpaired(bot) && !ai::paladin::HasAnyPaladinHandFromCaster(bot, bot)
                       ? bot
                       : botAI->GetAiObjectContext()->GetValue<Unit*>("party member snared target")->Get();
    Player* player = target ? target->ToPlayer() : nullptr;
    return player && IsAnubarakTankPlayer(player) && !player->isMoving();
}

bool IsAnubarakEscort(PlayerbotAI* botAI)
{
    Position spot;
    return botAI && GetAnubarakEscortSpot(botAI->GetBot(), spot);
}

Player* GetAnubarakKiterToFree(Player* bot)
{
    AnubarakState const* state = PaladinStateOf(bot);
    FreedomRead const* freedom = state ? &state->freedom : nullptr;
    bool const duty = freedom && freedom->paladin == bot->GetGUID();
    return duty ? ObjectAccessor::GetPlayer(*bot, freedom->kiter) : nullptr;
}

Player* GetAnubarakKiterToProtect(Player* bot)
{
    ProtectClaim const* claim = ProtectionOf(bot);
    if (!claim)
        return nullptr;

    char const* role = ProtectRole(bot, *claim);
    if (std::strcmp(role, "hop") != 0)
        return nullptr;

    Player* kiter = ObjectAccessor::GetPlayer(*bot, claim->kiter);
    return kiter && kiter->IsAlive() ? kiter : nullptr;
}

bool AnubarakKiterNeedsImmunity(Player* bot)
{
    ProtectClaim const* claim = ProtectionOf(bot);
    if (!claim)
        return false;

    char const* role = ProtectRole(bot, *claim);
    return std::strcmp(role, "self") == 0;
}

bool AnubarakHopEscortDue(PlayerbotAI* botAI, Player* bot)
{
    Position spot;
    if (bot->getClass() != CLASS_PALADIN || !AnubarakEngaged(botAI))
        return false;

    return GetAnubarakEscortSpot(bot, spot) &&
           bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) > ANUBARAK_ESCORT_HOLD;
}
}
