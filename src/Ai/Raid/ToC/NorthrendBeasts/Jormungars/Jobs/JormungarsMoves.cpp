/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsMoves.h"

#include <algorithm>
#include <memory>
#include <string>

#include "Creature.h"
#include "GormokCommon.h"
#include "GormokSnobolds.h"
#include "IcehowlCharge.h"
#include "JormungarsBile.h"
#include "JormungarsCure.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float MELEE_BEHIND = 6.0f;
static_assert(MELEE_BEHIND <= WORM_STATIONARY_MELEE_RANGE - 1.0f, "the aim is inside either form's role reach");
constexpr float HUNTER_MIN_RANGE_PAD = 6.0f;
constexpr float REACH_SEARCH_SLACK = 0.05f;
constexpr float REACH_HOLD_SLACK = 1.0f;

bool HeldOut(JormungarsState const& state, WormMember const* me, BeastsTankDuty duty)
{
    return me && me->bile && duty == BeastsTankDuty::None && !state.carrierOf.count(me->guid);
}

bool SearchBackedOff(JormungarsState const& state, ObjectGuid const& guid, uint32 now)
{
    auto const mine = state.mine.find(guid);
    return mine != state.mine.end() && mine->second.backoffMs &&
           getMSTimeDiff(*mine->second.backoffMs, now) < WORM_SEARCH_BACKOFF_MS;
}

bool SprayLandsNear(JormungarsState const& state, ObjectGuid const& self, float x, float y)
{
    if (state.spray.target.IsEmpty())
        return false;

    if (state.spray.target != self)
        return state.spray.targetPos.GetExactDist2d(x, y) < WORM_SPRAY_TRIGGER;

    return std::any_of(state.roster.begin(), state.roster.end(), [&self, x, y](WormMember const& member)
                       { return member.guid != self && member.pos.GetExactDist2d(x, y) < WORM_SPRAY_TRIGGER; });
}

Position MeleeStand(JormungarsState const& state, ObjectGuid const& self, Position const& worm)
{
    uint32 rank = 0;
    for (WormMember const& member : state.roster)
        if (member.bot && member.role == WormRole::Melee && member.guid < self)
            ++rank;

    float const side = rank % 2 == 0 ? 1.0f : -1.0f;
    float const angle = worm.GetOrientation() + static_cast<float>(M_PI) + side * WORM_MELEE_GROUP_DEG * DEG_TO_RAD;
    return Position(worm.GetPositionX() + WORM_MELEE_STAND * std::cos(angle),
                    worm.GetPositionY() + WORM_MELEE_STAND * std::sin(angle), worm.GetPositionZ());
}

enum WormRuleFlag : uint8
{
    RULE_HARD = 1,
    RULE_SPREAD = 2,
    RULE_URGENT = 4,
    RULE_ESCAPE = 8,
    RULE_CLEAN = 16,
    RULE_PAIR = 32,
};

enum class SpreadTest : uint8
{
    Strict,
    PairTolerant,
    Skip
};

struct WormSpreadPeer
{
    ObjectGuid guid;
    Position spot;
    bool bot = false;
};

struct WormCircleRule
{
    WormMoveReason reason = WormMoveReason::None;
    Position centre;
    float trigger = 0.0f;
    float clearance = 0.0f;
    uint8 flags = 0;
};

struct WormRules
{
    std::vector<WormCircleRule> circles;
    std::vector<Position> cones;
    float halfArc = 0.0f;
    bool spewFires = false;
    bool hasPartner = false;
    Position partnerPos;
    float partnerTrigger = WORM_CURE_TRIGGER;
    bool hasStand = false;
    Position stand;
    WormMoveReason standReason = WormMoveReason::Melee;
    bool reachCrossesPool = false;
    ObjectGuid self;
    std::vector<WormSpreadPeer> spreadPeers;
};

bool LoneSpreadPeer(WormRules const& rules, WormSpreadPeer const& peer)
{
    for (WormSpreadPeer const& other : rules.spreadPeers)
        if (other.guid != peer.guid && other.spot.GetExactDist2d(peer.spot) < WORM_SPREAD_TRIGGER)
            return false;

    return true;
}

WormSpreadPeer const* PairPartnerOf(WormRules const& rules, Position const& from)
{
    WormSpreadPeer const* partner = nullptr;
    float nearest = 0.0f;
    for (WormSpreadPeer const& peer : rules.spreadPeers)
    {
        float const dist = peer.spot.GetExactDist2d(from);
        if ((partner && dist >= nearest) || !LoneSpreadPeer(rules, peer))
            continue;

        partner = &peer;
        nearest = dist;
    }

    return partner;
}

bool SpreadFailsAt(WormRules const& rules, Position const& spot, bool pairTolerant)
{
    std::vector<WormSpreadPeer const*> nearPeers;
    for (WormSpreadPeer const& peer : rules.spreadPeers)
        if (peer.spot.GetExactDist2d(spot) < WORM_SPREAD_TRIGGER)
            nearPeers.push_back(&peer);

    if (nearPeers.empty())
        return false;

    if (pairTolerant && nearPeers.size() == 1 && LoneSpreadPeer(rules, *nearPeers.front()))
        return false;

    return std::none_of(nearPeers.begin(), nearPeers.end(),
                        [&rules](WormSpreadPeer const* peer) { return peer->bot && rules.self < peer->guid; });
}

WormMoveReason FirstFailedRule(WormRules const& rules, float x, float y, bool heldSpot, SpreadTest spread)
{
    bool const skipSpread = spread == SpreadTest::Skip;
    WormMoveReason first = WormMoveReason::None;
    for (WormCircleRule const& rule : rules.circles)
    {
        if (rule.trigger <= 0.0f || (skipSpread && rule.reason == WormMoveReason::Spread))
            continue;

        if (first != WormMoveReason::None && first <= rule.reason)
            continue;

        if (rule.centre.GetExactDist2d(x, y) < rule.trigger)
            first = rule.reason;
    }

    if (first != WormMoveReason::None && first < WormMoveReason::Spew)
        return first;

    if (rules.spewFires)
    {
        bool const atPartner = rules.hasPartner && rules.partnerPos.GetExactDist2d(x, y) <= rules.partnerTrigger;
        float const arc = rules.halfArc + (atPartner ? 0.0f : WORM_SPEW_TRIGGER_PAD);
        for (Position const& cone : rules.cones)
            if (InCone(cone, x, y, arc))
                return WormMoveReason::Spew;
    }

    if (first == WormMoveReason::None && !skipSpread &&
        SpreadFailsAt(rules, Position(x, y, 0.0f), spread == SpreadTest::PairTolerant))
        first = WormMoveReason::Spread;

    if (first != WormMoveReason::None || heldSpot)
        return first;

    if (rules.hasStand && rules.stand.GetExactDist2d(x, y) > WORM_HOLD_TRIGGER)
        return rules.standReason;

    return rules.reachCrossesPool ? WormMoveReason::Reach : WormMoveReason::None;
}

void FillCircles(WormRules const& rules, WormMovePlan& plan)
{
    bool paired = false;
    for (WormCircleRule const& rule : rules.circles)
    {
        HazardCircle const circle(rule.centre, rule.clearance);
        if (rule.flags & RULE_HARD)
            plan.circles.push_back(circle);
        if (rule.flags & RULE_SPREAD)
        {
            plan.spreadCircles.push_back(circle);
            if (rule.flags & RULE_PAIR)
                paired = true;
            else
                plan.pairCircles.push_back(circle);
        }
        if (rule.flags & RULE_URGENT)
            plan.urgentCircles.push_back(circle);
        if (rule.flags & (RULE_URGENT | RULE_ESCAPE))
        {
            plan.escapeCircles.push_back(circle);
            if (!(rule.flags & RULE_CLEAN))
                plan.looseCircles.push_back(circle);
        }
    }

    plan.pairable = paired;
    if (!paired)
        plan.pairCircles.clear();
}

char const* SpotUnsafeCause(WormRules const& rules, WormAccept const& accept, bool escape, bool skipPath,
                            Position const& spot)
{
    float const x = spot.GetPositionX();
    float const y = spot.GetPositionY();
    for (WormCircleRule const& rule : rules.circles)
        if ((rule.flags & RULE_URGENT) && rule.centre.GetExactDist2d(x, y) < rule.clearance)
            return WormMoveReasonName(rule.reason);

    return AcceptFailure(accept, x, y, escape, skipPath);
}

enum class ReachHazard : uint8
{
    None,
    Crosses,
    EndsIn
};

bool GenericReachStop(PlayerbotAI* botAI, Player* bot, WormRole role, Unit* target, Position& stop, float& walk)
{
    float reach = 0.0f;
    if (role == WormRole::Melee || role == WormRole::Tank)
    {
        if (bot->IsWithinMeleeRange(target))
            return false;

        reach = bot->GetMeleeRange(target) - 1.0f;
    }
    else
    {
        float const range = botAI->GetRange("spell") + CONTACT_DISTANCE;
        if (bot->IsWithinCombatRange(target, range))
            return false;

        reach = range + bot->GetCombatReach() + target->GetCombatReach() - 1.0f;
    }

    float const dist = target->GetExactDist2d(bot);
    if (dist <= reach)
        return false;

    float const share = reach / dist;
    stop = Position(target->GetPositionX() + (bot->GetPositionX() - target->GetPositionX()) * share,
                    target->GetPositionY() + (bot->GetPositionY() - target->GetPositionY()) * share,
                    bot->GetPositionZ());
    walk = dist - reach;
    return true;
}

ReachHazard ReachThroughHazard(PlayerbotAI* botAI, Player* bot, JormungarsState const& state, WormRole role,
                               Unit* target, BeastsTankDuty duty, bool heldOut, uint32 now)
{
    if (duty != BeastsTankDuty::None || !target || !target->IsAlive())
        return ReachHazard::None;

    if ((role == WormRole::Melee || role == WormRole::Tank) && heldOut)
        return ReachHazard::None;

    Position stop;
    float walk = 0.0f;
    if (!GenericReachStop(botAI, bot, role, target, stop, walk) || walk > WORM_SEARCH_RADIUS)
        return ReachHazard::None;

    float const x = stop.GetPositionX();
    float const y = stop.GetPositionY();
    for (WormPool const& pool : state.pools)
        if (pool.pos.GetExactDist2d(x, y) < pool.radiusSoon + WORM_POOL_TRIGGER_PAD)
            return ReachHazard::EndsIn;

    WormMember const* me = FindMember(state, bot->GetGUID());
    if (me && !me->toxin && !me->bile)
        for (WormMember const& member : state.roster)
            if (member.bile && member.guid != me->guid &&
                HeldSpotOf(state, member, now).GetExactDist2d(x, y) < WORM_BILE_TRIGGER)
                return ReachHazard::EndsIn;

    return PathBlocked(PathFrom(bot, state), x, y, true) ? ReachHazard::Crosses : ReachHazard::None;
}

std::function<bool(float, float)> RoleReach(PlayerbotAI* botAI, Player* bot, JormungarsState const& state,
                                            WormRole role, Unit* target, HazardCircle const* healReach, bool heldOut,
                                            float slack)
{
    switch (role)
    {
        case WormRole::Heal:
        {
            std::vector<HazardCircle> reach;
            float const heal = botAI->GetRange("heal") + bot->GetCombatReach() - 1.0f + slack;
            for (BeastsTankDuty duty : {BeastsTankDuty::WormMobile, BeastsTankDuty::WormStationary})
            {
                Player* holder = GetBeastsDutyHolder(botAI, duty);
                if (holder && holder->IsAlive() && holder != bot)
                    reach.emplace_back(holder->GetPosition(), heal + holder->GetCombatReach());
            }

            if (healReach)
                reach.emplace_back(healReach->first, healReach->second + slack);

            return [reach](float x, float y)
            {
                return std::all_of(reach.begin(), reach.end(), [x, y](HazardCircle const& circle)
                                   { return circle.first.GetExactDist2d(x, y) <= circle.second; });
            };
        }
        case WormRole::Ranged:
            if (target && target->IsAlive())
            {
                Position const at = target->GetPosition();
                float const range =
                    botAI->GetRange("spell") + bot->GetCombatReach() + target->GetCombatReach() - 1.0f + slack;
                std::vector<HazardCircle> floors;
                if (bot->getClass() == CLASS_HUNTER)
                    for (WormRead const& worm : state.worms)
                        if (IsUp(worm))
                            floors.emplace_back(worm.pos, (worm.mobile ? WORM_MOBILE_MELEE_RANGE
                                                                       : WORM_STATIONARY_MELEE_RANGE) +
                                                              HUNTER_MIN_RANGE_PAD);

                std::vector<HazardCircle> const healers =
                    heldOut ? HealerReach(botAI, bot, state, getMSTime(), slack) : std::vector<HazardCircle>();
                return [at, range, floors, healers](float x, float y)
                {
                    if (at.GetExactDist2d(x, y) > range || !InHealerReach(healers, x, y))
                        return false;

                    return std::none_of(floors.begin(), floors.end(), [x, y](HazardCircle const& floor)
                                        { return floor.first.GetExactDist2d(x, y) < floor.second; });
                };
            }
            break;
        case WormRole::Melee:
        case WormRole::Tank:
            if (heldOut)
            {
                std::vector<HazardCircle> const healers = HealerReach(botAI, bot, state, getMSTime(), slack);
                return [healers](float x, float y) { return InHealerReach(healers, x, y); };
            }

            if (target && target->IsAlive() && !(IsWormEntry(target) && IsWormSubmerged(target)))
            {
                Position const at = target->GetPosition();
                float const reach =
                    (IsWormEntry(target) ? WormMeleeRange(target) : bot->GetMeleeRange(target)) - 1.0f + slack;
                return [at, reach](float x, float y) { return at.GetExactDist2d(x, y) <= reach; };
            }
            break;
    }

    return [](float, float) { return true; };
}

bool AnchorDrifted(JormungarsState const& state, WormHold const& hold)
{
    if (hold.anchor.IsEmpty())
        return false;

    WormRead const* worm = FindWorm(state, hold.anchor);
    if (!worm || !IsUp(*worm))
        return true;

    if (!worm->settled)
        return false;

    if (worm->pos.GetExactDist2d(hold.anchorPos) > (hold.melee ? WORM_HOLD_MELEE_DRIFT : WORM_HOLD_DRIFT))
        return true;

    float const turn = TurnBetween(hold.anchorPos.GetOrientation(), worm->pos.GetOrientation());
    return hold.melee && turn > WORM_HOLD_MELEE_TURN_DEG * DEG_TO_RAD;
}

void ReleaseHold(Player* bot, JormungarsState& state) { state.holds.erase(bot->GetGUID()); }
}

bool UrgentAt(JormungarsState const& state, ObjectGuid const& self, float x, float y, bool toxin, bool sweepHolder,
              bool sprayDodge, float halfArc, uint32 castRemainingMs)
{
    uint32 const castTicks = PoolTicksIn(castRemainingMs);
    for (WormPool const& pool : state.pools)
        if (pool.pos.GetExactDist2d(x, y) < PoolRadiusIn(pool, castTicks))
            return true;

    if (sprayDodge && SprayLandsNear(state, self, x, y))
        return true;

    if (!toxin)
        for (WormMember const& member : state.roster)
            if (member.bile && member.guid != self && member.pos.GetExactDist2d(x, y) < WORM_SPLASH_RADIUS)
                return true;

    for (WormRead const& worm : state.worms)
    {
        if (!IsUp(worm))
            continue;

        if (worm.mobile && worm.spewing && InSpewDanger(worm.pos, x, y, halfArc))
            return true;

        if (!worm.mobile && !sweepHolder && worm.sweeping && worm.pos.GetExactDist2d(x, y) < WORM_SWEEP_RADIUS)
            return true;
    }

    return false;
}

bool IsWormBileCarrierHeldOut(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    JormungarsState const* state = JormungarsStateOf(bot);
    if (!state || !state->engaged)
        return false;

    WormMember const* me = FindMember(*state, bot->GetGUID());
    return me && me->bile && GetBeastsTankDuty(botAI) == BeastsTankDuty::None;
}

char const* WormMoveReasonName(WormMoveReason reason)
{
    switch (reason)
    {
        case WormMoveReason::Cure:
            return "cure";
        case WormMoveReason::Run:
            return "run";
        case WormMoveReason::Pool:
            return "pool";
        case WormMoveReason::Spray:
            return "spray";
        case WormMoveReason::Bile:
            return "bile";
        case WormMoveReason::Sweep:
            return "sweep";
        case WormMoveReason::Clump:
            return "clump";
        case WormMoveReason::Spew:
            return "spew";
        case WormMoveReason::Spread:
            return "spread";
        case WormMoveReason::Melee:
            return "melee";
        case WormMoveReason::Reach:
            return "reach";
        default:
            return "none";
    }
}

bool WormTierParks(WormSpotTier tier)
{
    return tier != WormSpotTier::Detour && tier != WormSpotTier::Partial && tier != WormSpotTier::Escape &&
           tier != WormSpotTier::Loose && tier != WormSpotTier::Cross;
}

bool WormHoldParks(WormMoveReason reason, WormSpotTier tier)
{
    return WormTierParks(tier) && reason != WormMoveReason::Spray;
}

bool IsWormCureReason(WormMoveReason reason)
{
    return reason == WormMoveReason::Cure || reason == WormMoveReason::Run;
}

bool PlanWormMove(PlayerbotAI* botAI, JormungarsState* state, WormMovePlan& plan)
{
    plan = WormMovePlan();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    if (!state || !state->live)
        return false;

    if (!state->engaged)
        return false;

    uint32 const now = getMSTime();
    ObjectGuid const self = bot->GetGUID();
    WormMember const* me = FindMember(*state, self);
    bool const toxin = me && me->toxin;
    bool const bile = me && me->bile;
    BeastsTankDuty const duty = GetBeastsTankDuty(botAI);

    CurePairing const pairing = PairingOf(*state, bot, me, duty);
    WormMember const* carrier = pairing.carrier;
    bool const holder = duty == BeastsTankDuty::WormMobile || duty == BeastsTankDuty::WormStationary;
    if (holder && !carrier)
    {
        if (state->holds.count(self))
            ReleaseHold(bot, *state);

        return false;
    }

    Position chargeStart;
    Position chargeEnd;
    if (IcehowlChargeLatched(botAI, chargeStart, chargeEnd))
        return false;

    WormMember const* partner = carrier ? carrier : pairing.nearestBile;
    bool const runsFar = carrier && RunsFar(*carrier);
    float const partnerTrigger = runsFar ? WORM_RUN_TRIGGER : WORM_CURE_TRIGGER;
    bool const cureWalk = partner && bot->GetExactDist(partner->pos) > partnerTrigger;
    if (partner)
    {
        plan.partner = partner->guid;
        plan.partnerPos = partner->pos;
        plan.partnerReach = runsFar ? WORM_RUN_REACH : WORM_CURE_REACH;
    }

    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const halfArc = WormSpewHalfArc(botAI);
    plan.urgent = UrgentAt(*state, self, bx, by, toxin, duty == BeastsTankDuty::WormStationary, !cureWalk, halfArc,
                           PinnedCastRemainingMs(bot));

    WormRole const role = me ? me->role : RoleOf(bot);
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    ObjectGuid const targetGuid = target ? target->GetGUID() : ObjectGuid::Empty;
    bool const heldOut = HeldOut(*state, me, duty);
    bool const caster = IsCaster(role);
    WormRead const* mobileUp = UpWorm(*state, true);
    WormRead const* stationaryUp = UpWorm(*state, false);

    WormRules rules;
    rules.halfArc = halfArc;
    rules.spewFires = !cureWalk;
    rules.hasPartner = partner != nullptr;
    rules.partnerTrigger = partnerTrigger;
    if (partner)
        rules.partnerPos = partner->pos;

    for (WormPool const& pool : state->pools)
    {
        rules.circles.push_back({WormMoveReason::Pool, pool.pos, pool.radius + WORM_POOL_TRIGGER_PAD,
                                 pool.radiusSoon + WORM_POOL_CLEARANCE_PAD, RULE_HARD | RULE_URGENT});
        if (pool.pos.GetExactDist2d(bx, by) < pool.radius)
            plan.escapeFirst = true;
    }

    WormSpray const& spray = state->spray;
    if (!cureWalk && !spray.target.IsEmpty())
    {
        if (spray.target != self)
            rules.circles.push_back({WormMoveReason::Spray, spray.targetPos, WORM_SPRAY_TRIGGER, WORM_SPRAY_CLEARANCE,
                                     RULE_HARD | RULE_URGENT});
        else
            for (WormMember const& member : state->roster)
                if (member.guid != self && member.pos.GetExactDist2d(spray.targetPos) < 2.0f * WORM_SPRAY_TRIGGER)
                    rules.circles.push_back({WormMoveReason::Spray, member.pos, WORM_SPRAY_TRIGGER,
                                             WORM_SPRAY_CLEARANCE, RULE_HARD | RULE_URGENT});
    }

    if (!toxin)
    {
        for (WormMember const& member : state->roster)
        {
            if (!member.bile || member.guid == self)
                continue;

            Position const at = HeldSpotOf(*state, member, now);
            if (cureWalk)
                rules.circles.push_back({WormMoveReason::None, at, 0.0f, WORM_BILE_CLEARANCE, RULE_ESCAPE});
            else
                rules.circles.push_back(
                    {WormMoveReason::Bile, at, WORM_BILE_TRIGGER, WORM_BILE_CLEARANCE, RULE_HARD | RULE_URGENT});
        }
    }

    if (heldOut)
    {
        for (WormMember const& member : state->roster)
        {
            if (member.guid == self || member.toxin || member.bile)
                continue;

            rules.circles.push_back({WormMoveReason::Bile, HeldSpotOf(*state, member, now), WORM_BILE_TRIGGER,
                                     WORM_BILE_CLEARANCE, RULE_HARD | RULE_ESCAPE | RULE_CLEAN});
        }
    }

    bool const sweepOnlyWhileCast = role == WormRole::Melee && target && target->IsAlive() &&
                                    (!IsWormEntry(target) || !IsWormMobile(target));
    std::vector<Position> sweeps;
    if (duty != BeastsTankDuty::WormStationary)
    {
        for (WormRead const& worm : state->worms)
        {
            if (!IsUp(worm) || worm.mobile)
                continue;

            sweeps.push_back(worm.pos);
            bool const fires = !cureWalk && (worm.sweeping || !sweepOnlyWhileCast);
            rules.circles.push_back({WormMoveReason::Sweep, worm.pos, fires ? WORM_SWEEP_TRIGGER : 0.0f,
                                     WORM_SWEEP_CLEARANCE,
                                     static_cast<uint8>(RULE_HARD | (worm.sweeping ? RULE_URGENT : 0))});
        }
    }

    for (WormRead const& worm : state->worms)
        if (IsUp(worm) && worm.mobile && worm.spewArmed)
            rules.cones.push_back(worm.pos);

    if (!cureWalk && caster && !toxin && !bile && stationaryUp)
    {
        rules.self = self;
        for (WormMember const& member : state->roster)
            if (member.guid != self && IsCaster(member.role) && !member.toxin && !member.bile)
                rules.spreadPeers.push_back({member.guid, HeldSpotOf(*state, member, now), member.bot});

        WormSpreadPeer const* pairPartner = PairPartnerOf(rules, bot->GetPosition());
        for (WormSpreadPeer const& peer : rules.spreadPeers)
            rules.circles.push_back({WormMoveReason::Spread, peer.spot, 0.0f, WORM_SPREAD_CLEARANCE,
                                     static_cast<uint8>(RULE_SPREAD | (&peer == pairPartner ? RULE_PAIR : 0))});

        if (mobileUp)
            rules.circles.push_back({WormMoveReason::Spread, mobileUp->pos, WORM_MELEE_STACK_TRIGGER,
                                     WORM_MELEE_STACK_CLEARANCE, RULE_SPREAD});
    }

    if (!cureWalk && caster && !toxin && !bile && mobileUp)
        rules.circles.push_back({WormMoveReason::Clump, mobileUp->pos, WORM_MELEE_RING, WORM_CASTER_CLUMP_CLEARANCE,
                                 RULE_HARD});

    if (!cureWalk && caster)
        if (Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok))
            if (!GetGormokForSnoboldCarrier(botAI))
                rules.circles.push_back(
                    {WormMoveReason::None, gormok->GetPosition(), 0.0f, GORMOK_STOMP_CLEARANCE, RULE_HARD});

    rules.circles.push_back({WormMoveReason::None, bot->GetPosition(), 0.0f, FEET_CLEARANCE, RULE_HARD});

    bool const meleeStand =
        role == WormRole::Melee && !toxin && !bile && mobileUp && mobileUp->settled && targetGuid == mobileUp->guid;
    if (meleeStand)
    {
        rules.hasStand = true;
        rules.stand = MeleeStand(*state, self, mobileUp->pos);
        plan.hasStand = true;
        plan.stand = rules.stand;
    }
    else if (heldOut)
    {
        auto const scatter = state->bileScatter.find(self);
        if (scatter != state->bileScatter.end())
        {
            rules.hasStand = true;
            rules.stand = scatter->second.spot;
            rules.standReason = WormMoveReason::Bile;
            plan.hasStand = true;
            plan.stand = rules.stand;
        }
    }

    rules.reachCrossesPool =
        !cureWalk && ReachThroughHazard(botAI, bot, *state, role, target, duty, heldOut, now) != ReachHazard::None;

    FillCircles(rules, plan);
    Map* map = bot->FindMap();
    plan.spreadStrict =
        map && map->IsHeroic() && stationaryUp && stationaryUp->guid == state->worms[SLOT_DREADSCALE].guid;

    auto const accept = std::make_shared<WormAccept>();
    accept->path = PathFrom(bot, *state);
    accept->path.sweeps = sweeps;
    accept->cones = rules.cones;
    accept->coneArc = cureWalk ? halfArc : halfArc + WORM_SPEW_CLEAR_PAD;
    for (WormRead const& worm : state->worms)
        if (IsUp(worm) && worm.mobile && (cureWalk ? worm.spewing : worm.spewArmed))
            accept->path.cones.push_back(worm.pos);
    accept->path.coneArc = accept->coneArc;
    accept->partnerReach = cureWalk;
    accept->partnerReachYd = plan.partnerReach;
    accept->partnerPos = plan.partnerPos;
    accept->rearArc = meleeStand;
    if (meleeStand)
        accept->rearOf = mobileUp->pos;

    std::shared_ptr<WormAccept const> const model = accept;
    plan.accept = [model](float x, float y) { return AcceptFailure(*model, x, y, false, false) == nullptr; };
    plan.acceptVia = [model](Position const& via, float x, float y)
    { return AcceptFailure(*model, via, x, y, false, false) == nullptr; };
    plan.escapeAccept = [model](float x, float y) { return AcceptFailure(*model, x, y, true, false) == nullptr; };
    plan.crossAccept = [model](float x, float y) { return AcceptFailure(*model, x, y, true, true) == nullptr; };

    HazardCircle healReach;
    bool hasHealReach = false;
    if (role == WormRole::Heal)
    {
        Unit* healTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
        if (healTarget && healTarget != bot && healTarget->IsAlive())
        {
            healReach = HazardCircle(healTarget->GetPosition(), botAI->GetRange("heal") + bot->GetCombatReach() +
                                                                    healTarget->GetCombatReach() - 1.0f);
            hasHealReach = true;
        }
    }

    HazardCircle const* healCircle = hasHealReach ? &healReach : nullptr;
    plan.roleAccept = RoleReach(botAI, bot, *state, role, target, healCircle, heldOut, REACH_SEARCH_SLACK);
    std::function<bool(float, float)> const roleHold =
        RoleReach(botAI, bot, *state, role, target, healCircle, heldOut, REACH_HOLD_SLACK);

    if (cureWalk)
        plan.preferNear = partner->pos;
    else if (heldOut)
        plan.preferNear = Jittered(bot->GetPosition(), self);
    else if (rules.hasStand)
        plan.preferNear = rules.stand;
    else if (role == WormRole::Melee && IsWormEntry(target) && target->IsAlive() && !IsWormSubmerged(target))
    {
        float const facing = target->GetOrientation();
        plan.preferNear = Position(target->GetPositionX() - MELEE_BEHIND * std::cos(facing),
                                   target->GetPositionY() - MELEE_BEHIND * std::sin(facing), target->GetPositionZ());
    }
    else
        plan.preferNear = Jittered(bot->GetPosition(), self);

    auto const held = state->holds.find(self);
    if (held != state->holds.end())
    {
        WormHold& hold = held->second;
        WormHoldView& view = hold.view;
        bool const walkOnly = !WormHoldParks(view.reason, view.tier);
        bool const cureHold = IsWormCureReason(view.reason);
        bool const partnerTier = view.tier == WormSpotTier::Partner || view.tier == WormSpotTier::Direct;
        float const dist = bot->GetExactDist2d(view.spot);

        auto const walkingFailure = [&]()
        {
            return SpotUnsafeCause(rules, *accept, plan.urgent || walkOnly, view.tier == WormSpotTier::Cross,
                                   view.spot);
        };

        auto const parkedFailure = [&]() -> char const*
        {
            float const x = view.spot.GetPositionX();
            float const y = view.spot.GetPositionY();
            SpreadTest spread = SpreadTest::Strict;
            if (partnerTier || view.tier == WormSpotTier::NoSpread)
                spread = SpreadTest::Skip;
            else if (view.tier == WormSpotTier::Pair)
                spread = SpreadTest::PairTolerant;

            WormMoveReason const failed = FirstFailedRule(rules, x, y, true, spread);
            if (failed != WormMoveReason::None)
                return WormMoveReasonName(failed);

            if (cureHold && (!partner || partner->pos.GetExactDist2d(x, y) > partnerTrigger))
                return "target";

            return partnerTier || roleHold(x, y) ? nullptr : "reach";
        };

        char const* cause = nullptr;
        if ((view.tier == WormSpotTier::Detour || view.tier == WormSpotTier::Partial) &&
            (!partner || partner->guid != hold.partner))
            cause = "target";
        else if (!walkOnly)
        {
            if (cureHold)
            {
                if (!partner || partner->guid != hold.partner)
                    cause = "target";
            }
            else if (cureWalk)
                cause = "cure";
            else if (role != WormRole::Heal && hold.target != targetGuid)
                cause = "target";

            if (!cause && hold.worm != state->worm)
                cause = "phase";
            else if (!cause && !cureHold && AnchorDrifted(*state, hold))
                cause = "drift";
            else if (!cause && !cureHold && hasHealReach &&
                     healReach.first.GetExactDist2d(view.spot) > healReach.second + REACH_HOLD_SLACK)
                cause = "heal";
        }
        else if (cureWalk && !cureHold && !plan.urgent)
            cause = "cure";

        if (!cause)
        {
            if (view.parked)
            {
                bool const pushed = dist > WORM_HOLD_TRIGGER ||
                                    (dist > WORM_HOLD_ARRIVE && (plan.urgent || (cureHold && cureWalk)));
                if (pushed)
                {
                    cause = walkingFailure();
                    if (!cause)
                        view.parked = false;
                }
                else
                    cause = parkedFailure();
            }
            else if (dist <= WORM_HOLD_ARRIVE)
            {
                if (walkOnly)
                    cause = "arrived";
                else
                {
                    cause = parkedFailure();
                    if (!cause)
                        view.parked = true;
                }
            }
            else
                cause = walkingFailure();
        }

        if (cause)
            ReleaseHold(bot, *state);
        else
        {
            hold.checkedMs = now;
            plan.held = true;
            plan.hold = view;
            plan.reason = view.parked ? WormMoveReason::None : view.reason;
            return true;
        }
    }

    if (cureWalk)
        plan.reason = carrier ? WormMoveReason::Run : WormMoveReason::Cure;
    else
        plan.reason = FirstFailedRule(rules, bx, by, false, SpreadTest::Strict);

    if (plan.reason != WormMoveReason::None && !plan.urgent && SearchBackedOff(*state, self, now))
        plan.reason = WormMoveReason::None;

    return true;
}

bool GetWormMovePlan(PlayerbotAI* botAI, WormMovePlan& plan)
{
    plan = WormMovePlan();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JormungarsMine const* mine = bot && bot->IsAlive() ? MineOf(bot) : nullptr;
    if (!mine || !mine->plan)
        return false;

    plan = *mine->plan;
    return true;
}

bool WormSpotStillSafe(WormMovePlan const& plan, Position const& spot)
{
    float const x = spot.GetPositionX();
    float const y = spot.GetPositionY();
    for (HazardCircle const& circle : plan.urgentCircles)
        if (circle.first.GetExactDist2d(x, y) < circle.second)
            return false;

    std::function<bool(float, float)> const& accept = plan.urgent ? plan.escapeAccept : plan.accept;
    return !accept || accept(x, y);
}

bool IsWormSpotHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JormungarsState const* state = bot && bot->IsAlive() ? JormungarsStateOf(bot) : nullptr;
    if (!state)
        return false;

    auto const hold = state->holds.find(bot->GetGUID());
    return hold != state->holds.end() && IsFresh(hold->second, getMSTime());
}

bool IsWormWalkInFlight(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JormungarsState const* state = bot ? JormungarsStateOf(bot) : nullptr;
    if (!state)
        return false;

    auto const hold = state->holds.find(bot->GetGUID());
    if (hold == state->holds.end())
        return false;

    WormHoldView const& view = hold->second.view;
    if (view.parked || getMSTimeDiff(view.issuedMs, getMSTime()) >= WORM_WALK_LATCH_MS || !bot->isMoving())
        return false;

    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    return view.spot.GetExactDist2d(last.lastMoveShort.GetPositionX(), last.lastMoveShort.GetPositionY()) <= WALK_SPOT_TOLERANCE;
}

bool WormReachCrossesPool(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    JormungarsState const* state = JormungarsStateOf(bot);
    if (!state || !state->engaged)
        return false;

    uint32 const now = getMSTime();
    ObjectGuid const self = bot->GetGUID();
    BeastsTankDuty const duty = GetBeastsTankDuty(botAI);
    WormMember const* me = FindMember(*state, self);
    WormRole const role = me ? me->role : RoleOf(bot);
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    ReachHazard const hazard =
        ReachThroughHazard(botAI, bot, *state, role, target, duty, HeldOut(*state, me, duty), now);
    if (hazard == ReachHazard::None)
    {
        if (JormungarsMine* mine = Mine(bot))
            mine->reachHoldMs.reset();

        return false;
    }

    if (!SearchBackedOff(*state, self, now))
        return true;

    if (hazard != ReachHazard::EndsIn)
        return false;

    JormungarsMine* mine = Mine(bot);
    if (!mine)
        return false;

    if (!mine->reachHoldMs)
        mine->reachHoldMs = now;

    return getMSTimeDiff(*mine->reachHoldMs, now) < WORM_REACH_HOLD_MS;
}

bool WormReachIntoSpew(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    JormungarsState const* state = JormungarsStateOf(bot);
    if (!state || !state->engaged || GetBeastsTankDuty(botAI) != BeastsTankDuty::None)
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive())
        return false;

    WormMember const* me = FindMember(*state, bot->GetGUID());
    Position stop;
    float walk = 0.0f;
    if (!GenericReachStop(botAI, bot, me ? me->role : RoleOf(bot), target, stop, walk))
        return false;

    float const coneArc = WormSpewHalfArc(botAI) + WORM_SPEW_CLEAR_PAD;
    for (WormRead const& worm : state->worms)
        if (IsUp(worm) && worm.mobile && worm.spewArmed &&
            SpewBlocksWalk(bot->GetPosition(), stop, worm.pos, coneArc))
            return true;

    return false;
}
}
