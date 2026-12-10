/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsCommon.h"

#include <algorithm>
#include <cmath>

#include "Creature.h"
#include "IcehowlCommon.h"
#include "InstanceScript.h"
#include "JormungarsState.h"
#include "Map.h"
#include "Player.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "ToCEncounterGate.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
static_assert(WORM_SPOT_FLOOR_RADIUS == ICEHOWL_CHARGE_REACH_GATE - 2.0f,
              "the spot floor sits 2 yd inside Icehowl's gate-side charge end");

namespace
{
constexpr float TWO_PI = 2.0f * static_cast<float>(M_PI);
constexpr double PREFER_JITTER_STEP = 2.39996;
constexpr float SPEW_PATH_STEP = 1.0f;
constexpr float SPEW_EXIT_SLACK = 4.0f;

bool ShowsMobile(Unit* worm)
{
    uint32 const displayId = worm->GetNativeDisplayId();
    return displayId == static_cast<uint32>(ToCDisplayIds::MODEL_ACIDMAW_MOBILE) ||
           displayId == static_cast<uint32>(ToCDisplayIds::MODEL_DREADSCALE_MOBILE);
}

Unit* OtherLivingWorm(Unit* worm)
{
    InstanceScript* instance = worm->GetInstanceScript();
    if (!instance)
        return nullptr;

    uint32 const data =
        worm->GetEntry() == static_cast<uint32>(ToCNpcs::NPC_ACIDMAW) ? TOC_DATA_DREADSCALE : TOC_DATA_ACIDMAW;
    Creature* other = worm->GetMap()->GetCreature(instance->GetGuidData(data));
    return other && other->IsAlive() ? other : nullptr;
}

bool CircleBlocksWalk(Position const& from, Position const& to, Position const& centre, float radius)
{
    if (centre.GetExactDist2d(from) >= radius)
        return SegmentCrossesCircle(from, to, HazardCircle(centre, radius));

    float const outward = (to.GetPositionX() - from.GetPositionX()) * (from.GetPositionX() - centre.GetPositionX()) +
                          (to.GetPositionY() - from.GetPositionY()) * (from.GetPositionY() - centre.GetPositionY());
    return outward <= 0.0f || centre.GetExactDist2d(to) < radius;
}

float SpewSideExit(Position const& origin, float x, float y, float halfArc)
{
    float const ax = std::cos(origin.GetOrientation());
    float const ay = std::sin(origin.GetOrientation());
    float const px = x - origin.GetPositionX();
    float const py = y - origin.GetPositionY();
    float const along = px * ax + py * ay;
    if (along <= 0.0f)
        return 0.0f;

    float const side = std::fabs(px * ay - py * ax);
    float const coneEdge = std::min(along * std::tan(halfArc),
                                    std::sqrt(std::max(WORM_SPEW_REACH * WORM_SPEW_REACH - along * along, 0.0f)));
    float const discEdge =
        along < WORM_TANK_OFFSET ? std::sqrt(WORM_TANK_OFFSET * WORM_TANK_OFFSET - along * along) : 0.0f;
    return std::max(std::max(coneEdge, discEdge) - side, 0.0f);
}
}

float PoolRadius(uint32 tick)
{
    return WORM_POOL_BASE_RADIUS + WORM_POOL_GROWTH_PER_TICK * static_cast<float>(tick);
}

uint32 PoolTicksIn(uint32 ms) { return (ms + 999) / 1000; }

float PoolRadiusIn(WormPool const& pool, uint32 ticks)
{
    return PoolRadius(std::min(pool.tick + ticks, pool.lastTick));
}

float HalfArcOf(uint32 tickSpellId)
{
    if (SpellCone const* cone = sSpellMgr->GetSpellCone(tickSpellId))
        return static_cast<float>(cone->cone_degrees) * static_cast<float>(M_PI) / 360.0f;

    return WORM_SPEW_DEFAULT_HALF_ARC;
}

bool InCone(Position const& origin, float x, float y, float halfArc)
{
    float const dx = x - origin.GetPositionX();
    float const dy = y - origin.GetPositionY();
    if (dx * dx + dy * dy > WORM_SPEW_REACH * WORM_SPEW_REACH)
        return false;

    float diff = Position::NormalizeOrientation(std::atan2(dy, dx) - origin.GetOrientation());
    if (diff > static_cast<float>(M_PI))
        diff -= TWO_PI;

    return std::fabs(diff) <= halfArc;
}

float AngleOffFacing(Position const& origin, float x, float y)
{
    float const diff = Position::NormalizeOrientation(
        std::atan2(y - origin.GetPositionY(), x - origin.GetPositionX()) - origin.GetOrientation());
    return diff > static_cast<float>(M_PI) ? TWO_PI - diff : diff;
}

bool InSpewDanger(Position const& origin, float x, float y, float halfArc)
{
    return InCone(origin, x, y, halfArc) || (origin.GetExactDist2d(x, y) < WORM_TANK_OFFSET &&
                                             AngleOffFacing(origin, x, y) < static_cast<float>(M_PI) / 2.0f);
}

float TurnBetween(float from, float to)
{
    float const turn = Position::NormalizeOrientation(to - from);
    return turn > static_cast<float>(M_PI) ? TWO_PI - turn : turn;
}

bool IsWormEntry(Unit const* unit)
{
    if (!unit)
        return false;

    uint32 const entry = unit->GetEntry();
    return entry == static_cast<uint32>(ToCNpcs::NPC_ACIDMAW) || entry == static_cast<uint32>(ToCNpcs::NPC_DREADSCALE);
}

uint32 PinnedCastRemainingMs(Player* player)
{
    if (!player->IsMovementPreventedByCasting())
        return 0;

    int32 remaining = 0;
    if (Spell* cast = player->GetCurrentSpell(CURRENT_GENERIC_SPELL))
        if (cast->getState() == SPELL_STATE_PREPARING)
            remaining = std::max(remaining, cast->GetCastTimeRemaining());

    if (Spell* channel = player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        if (channel->getState() == SPELL_STATE_CASTING)
            remaining = std::max(remaining, channel->GetCastTimeRemaining());

    return static_cast<uint32>(remaining);
}

Position Jittered(Position const& at, ObjectGuid const& guid)
{
    float const angle = static_cast<float>(
        std::fmod(static_cast<double>(guid.GetCounter()) * PREFER_JITTER_STEP, 2.0 * M_PI));
    return Position(at.GetPositionX() + WORM_PREFER_JITTER * std::cos(angle),
                    at.GetPositionY() + WORM_PREFER_JITTER * std::sin(angle), at.GetPositionZ());
}

bool SpewBlocksWalk(Position const& from, Position const& to, Position const& cone, float halfArc)
{
    float const fx = from.GetPositionX();
    float const fy = from.GetPositionY();
    float const length = from.GetExactDist2d(to);
    bool inside = InSpewDanger(cone, fx, fy, halfArc);
    float const budget = inside ? SpewSideExit(cone, fx, fy, halfArc) + SPEW_EXIT_SLACK : 0.0f;
    uint32 const steps = std::max<uint32>(1, static_cast<uint32>(std::ceil(length / SPEW_PATH_STEP)));
    for (uint32 step = 1; step <= steps; ++step)
    {
        float const share = static_cast<float>(step) / static_cast<float>(steps);
        bool const in = InSpewDanger(cone, fx + (to.GetPositionX() - fx) * share,
                                     fy + (to.GetPositionY() - fy) * share, halfArc);
        if (in && (!inside || length * share > budget))
            return true;

        inside = in;
    }

    return inside;
}

bool PathBlocked(WormPath const& path, Position const& from, float x, float y, bool poolsOnly)
{
    Position const to(x, y, from.GetPositionZ());
    float const walked = path.from.GetExactDist2d(from) + from.GetExactDist2d(x, y);
    uint32 const ticks = static_cast<uint32>(std::ceil(walked / path.speed));
    for (WormPool const& pool : path.pools)
        if (CircleBlocksWalk(from, to, pool.pos, PoolRadiusIn(pool, ticks) + WORM_POOL_PATH_PAD))
            return true;

    if (poolsOnly)
        return false;

    for (Position const& worm : path.sweeps)
        if (CircleBlocksWalk(from, to, worm, WORM_SWEEP_PATH_RADIUS))
            return true;

    for (Position const& cone : path.cones)
        if (SpewBlocksWalk(from, to, cone, path.coneArc))
            return true;

    return false;
}

bool PathBlocked(WormPath const& path, float x, float y, bool poolsOnly)
{
    return PathBlocked(path, path.from, x, y, poolsOnly);
}

WormPath PathFrom(Player* bot, JormungarsState const& state)
{
    WormPath path;
    path.from = bot->GetPosition();
    path.speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
    path.pools = state.pools;
    return path;
}

char const* AcceptFailure(WormAccept const& accept, Position const& from, float x, float y, bool escape,
                          bool skipPath)
{
    if (ARENA_CENTER.GetExactDist2d(x, y) > WORM_SPOT_FLOOR_RADIUS)
        return "path";

    for (Position const& cone : accept.cones)
        if (InSpewDanger(cone, x, y, accept.coneArc))
            return "spew";

    if (!escape)
    {
        if (accept.partnerReach && accept.partnerPos.GetExactDist2d(x, y) > accept.partnerReachYd)
            return "target";

        if (accept.rearArc && AngleOffFacing(accept.rearOf, x, y) < WORM_MELEE_REAR_ARC_DEG * DEG_TO_RAD)
            return "melee";
    }

    return !skipPath && PathBlocked(accept.path, from, x, y, false) ? "path" : nullptr;
}

char const* AcceptFailure(WormAccept const& accept, float x, float y, bool escape, bool skipPath)
{
    return AcceptFailure(accept, accept.path.from, x, y, escape, skipPath);
}

bool IsWormSubmerged(Unit* worm) { return worm && worm->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }

bool IsWormMobile(Unit* worm)
{
    if (!worm)
        return false;

    if (!IsWormSubmerged(worm))
        return ShowsMobile(worm);

    if (Unit* other = OtherLivingWorm(worm))
        if (!IsWormSubmerged(other))
            return !ShowsMobile(other);

    return !ShowsMobile(worm);
}

float WormMeleeRange(Unit* worm) { return IsWormMobile(worm) ? WORM_MOBILE_MELEE_RANGE : WORM_STATIONARY_MELEE_RANGE; }

float WormSpewHalfArc(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return HalfArcOf(bot ? sSpellMgr->GetSpellIdForDifficulty(SPELL_ACIDIC_SPEW_TICK, bot) : SPELL_ACIDIC_SPEW_TICK);
}
}
