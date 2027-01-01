/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxCrash.h"
#include "EncounterHelpers.h"
#include "Timer.h"
#include "VezaxCamp.h"
#include "VezaxMark.h"
#include "VezaxState.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace UldVezax
{
namespace
{
float BlastExitWalk(Position const& from, Position const& to, Position const& impact)
{
    constexpr float NEVER = std::numeric_limits<float>::max();
    float const radius = ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS;
    float const length = from.GetExactDist2d(to);
    if (length <= 0.0f)
        return from.GetExactDist2d(impact) < radius ? NEVER : 0.0f;

    float const fx = from.GetPositionX() - impact.GetPositionX();
    float const fy = from.GetPositionY() - impact.GetPositionY();
    float const along =
        (fx * (to.GetPositionX() - from.GetPositionX()) + fy * (to.GetPositionY() - from.GetPositionY())) / length;
    float const discriminant = along * along - (fx * fx + fy * fy - radius * radius);
    if (discriminant <= 0.0f)
        return 0.0f;

    float const enter = -along - std::sqrt(discriminant);
    float const leave = -along + std::sqrt(discriminant);
    if (leave <= 0.0f || enter >= length)
        return 0.0f;

    return leave > length ? NEVER : leave;
}

bool ClearsInTime(Player* bot, Position const& impact, Position const& spot)
{
    VezaxState const& state = StateOf(bot);
    if (!state.crashWindowMs)
        return true;

    uint32 const flightMs = state.crashWindowMs - ULDUAR_VEZAX_SHADOW_CRASH_LAND_SLACK_MS;
    uint32 const elapsedMs = getMSTimeDiff(state.crashCastMs, getMSTime());
    float const leftSeconds = elapsedMs < flightMs ? static_cast<float>(flightMs - elapsedMs) / 1000.0f : 0.0f;
    return BlastExitWalk(bot->GetPosition(), spot, impact) <= bot->GetSpeed(MOVE_RUN) * leftSeconds;
}

std::optional<Position> MarkDodge(Player* bot, Position const& impact)
{
    if (StateOf(bot).crashMarked != bot->GetGUID() || !bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return std::nullopt;

    std::optional<Position> const spot = MarkSpot(bot);
    bool const clear = spot && spot->GetExactDist2d(impact) >= ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE &&
                       ClearsInTime(bot, impact, *spot);
    return clear ? spot : std::nullopt;
}

bool StrafesAwayFromMark(Player* bot, uint8 slot)
{
    VezaxState const& state = StateOf(bot);
    if (state.crashMarked.IsEmpty() || state.crashMarked == bot->GetGUID())
        return false;

    auto const marked = state.slotAssignments.find(state.crashMarked);
    return marked != state.slotAssignments.end() && InRightBlock(marked->second) == InRightBlock(slot);
}

bool PullStrafeIntoAnimusReach(Player* bot, Position const& impact, Position& strafed)
{
    if (ViewOf(bot).heal || bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    Unit* animus = AnimusTarget(bot);
    return animus && PullIntoAnimusReach(bot, animus, strafed) && PutOnFloor(bot, strafed) &&
           strafed.GetExactDist2d(impact) >= ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE;
}

std::optional<Position> DodgeSpot(Player* bot, Position const& impact)
{
    std::optional<Position> late;
    if (std::optional<uint8> const slot = SlotOf(bot))
    {
        if (std::optional<Position> const mark = MarkDodge(bot, impact))
            return mark;

        auto const inTime = [&](Position const& spot)
        {
            if (ClearsInTime(bot, impact, spot))
                return true;

            if (!late)
                late = spot;

            return false;
        };

        bool const away = StrafesAwayFromMark(bot, *slot);
        Position spot = SlotSpot(ViewOf(bot).vezax, *slot);
        PullSlotIntoAnimusReach(bot, spot);
        Position strafed =
            StrafeFrom(spot, InRightBlock(*slot) != away ? ULDUAR_VEZAX_CAMP_STRAFE : -ULDUAR_VEZAX_CAMP_STRAFE);

        Position pulled = strafed;
        if (PullStrafeIntoAnimusReach(bot, impact, pulled) && inTime(pulled))
            return pulled;

        float const clearance =
            away ? ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE : ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS;
        if (PutOnFloor(bot, strafed) && strafed.GetExactDist2d(impact) >= clearance && inTime(strafed))
            return strafed;
    }

    std::optional<Position> const searched = SpotClearOf(bot, impact, ULDUAR_VEZAX_SHADOW_CRASH_DODGE_CLEARANCE,
                                                         ULDUAR_VEZAX_SHADOW_CRASH_DODGE_SEARCH_RADIUS);
    return searched ? searched : late;
}

std::vector<Position> FieldsNear(Player* bot)
{
    return EncounterHelpers::GetDynamicObjectPositions(bot, ULDUAR_VEZAX_HAZARD_LOCAL_SEARCH_RADIUS,
                                                       SPELL_VEZAX_SHADOW_CRASH_FIELD);
}

std::optional<Position> StandNearSlot(Player* bot, Position const& field, Position const& slot)
{
    if (field.GetExactDist2d(slot) <= ULDUAR_VEZAX_SHADOW_CRASH_SOAK_RADIUS)
        return slot;

    Position const edge = SpotAt(field, field.GetAngle(&slot), ULDUAR_VEZAX_SHADOW_CRASH_SOAK_RADIUS);
    Unit* animus = ViewOf(bot).heal ? nullptr : AnimusTarget(bot);
    Position pulled = edge;
    return animus && PullIntoAnimusReach(bot, animus, pulled) ? std::nullopt : std::optional(edge);
}
}

std::optional<Position> CrashImpact(Player* bot)
{
    VezaxState const& state = StateOf(bot);
    bool const flying = state.crashWindowMs && getMSTimeDiff(state.crashCastMs, getMSTime()) < state.crashWindowMs;
    return flying ? std::optional(state.crashImpact) : std::nullopt;
}

bool CrashOnWalkTo(Player* bot, Position const& destination)
{
    std::optional<Position> const impact = CrashImpact(bot);
    if (!impact)
        return false;

    return destination.GetExactDist2d(*impact) <= ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE ||
           WalkNears(bot, destination, *impact, ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE);
}

bool ReachSpellMeetsCrash(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    if (!target || !target->IsAlive())
        return false;

    float const reach = AiOf(bot)->GetRange("spell") + bot->GetCombatReach() + target->GetCombatReach();
    float const apart = bot->GetExactDist2d(target);
    return apart > reach && CrashOnWalkTo(bot, SpotAt(bot->GetPosition(), bot->GetAngle(target), apart - reach));
}

bool MarkWalkMeetsCrash(Player* bot)
{
    if (!CrashImpact(bot))
        return false;

    std::optional<Position> const spot = OwnMarkSpot(bot);
    return spot && CrashOnWalkTo(bot, *spot);
}

bool VezaxDodgesShadowCrash(Player* bot) { return bot && !PlayerbotAI::IsMainTank(bot); }

bool CrashDodgeDue(Player* bot)
{
    if (ViewOf(bot).mainTank || !InFormation(bot))
        return false;

    std::optional<Position> const impact = CrashImpact(bot);
    return impact && bot->GetExactDist2d(*impact) <= ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE;
}

bool DodgeCrash(RaidWalkAction& walker, Player* bot)
{
    std::optional<Position> const impact = CrashImpact(bot);
    std::optional<Position> const spot = impact ? DodgeSpot(bot, *impact) : std::nullopt;
    if (!spot || bot->GetExactDist2d(*impact) > ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS)
        return false;

    walker.ReleaseStalledWalk(ULDUAR_VEZAX_WALK_STALL_MS);
    ReleaseOtherWalk(walker, *spot);
    return GoTo(walker, bot, *spot);
}

Position StandInField(Player* bot, Position const& slot)
{
    if (!bot->HasAura(SPELL_VEZAX_SHADOW_CRASH_FIELD))
        return slot;

    std::optional<Position> best;
    for (Position const& field : FieldsNear(bot))
    {
        bool const inside = bot->GetExactDist2d(field) <= ULDUAR_VEZAX_HAZARD_RADIUS + bot->GetCombatReach();
        std::optional<Position> const stand = inside ? StandNearSlot(bot, field, slot) : std::nullopt;
        if (stand && (!best || stand->GetExactDist2d(slot) < best->GetExactDist2d(slot)))
            best = stand;
    }
    return best.value_or(slot);
}

std::optional<Position> FieldToSoak(Player* bot)
{
    VezaxView const& view = ViewOf(bot);
    if (!view.engaged || !view.ranged || view.mainTank || !bot->GetMaxPower(POWER_MANA) ||
        bot->HasAura(SPELL_VEZAX_SHADOW_CRASH_FIELD))
        return std::nullopt;

    auto const apart = [bot](Position const& field) { return bot->GetExactDist2d(field); };
    std::vector<Position> const fields = FieldsNear(bot);
    auto const field = std::ranges::min_element(fields, {}, apart);
    return field != fields.end() && apart(*field) <= ULDUAR_VEZAX_SHADOW_CRASH_SOAK_MAX_TRAVEL
               ? std::optional(*field)
               : std::nullopt;
}

bool SoakField(RaidWalkAction& walker, Player* bot)
{
    std::optional<Position> const field = FieldToSoak(bot);
    if (!field || bot->GetExactDist2d(*field) <= ULDUAR_VEZAX_SHADOW_CRASH_SOAK_RADIUS)
        return false;

    std::optional<Position> const slot = CampSlot(bot);
    std::optional<Position> stand = slot ? StandNearSlot(bot, *field, *slot) : field;
    if (stand && CheckFloor(bot, bot->GetPosition(), *stand) != Floor::On)
        stand = field;

    return stand && !CrashOnWalkTo(bot, *stand) && GoTo(walker, bot, *stand);
}
}
