/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxCrash.h"

#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "Unit.h"
#include "VezaxCamp.h"
#include "VezaxMark.h"
#include "VezaxState.h"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace EncounterHelpers;

namespace UldVezax
{
namespace
{
bool TryGetVezaxStrafeInAnimusReach(Player* bot, Position const& strafed, Position const& impact, Position& spot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || PlayerbotAI::IsHeal(bot) || bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    Unit* animus = VezaxAnimusTargetOf(botAI);
    Position pulled = strafed;
    if (!animus || !PullVezaxSpotIntoAnimusReach(botAI, animus, pulled) || !VezaxPlaceOnFloor(bot, pulled) ||
        pulled.GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) < ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE)
        return false;

    spot = pulled;
    return true;
}

float VezaxDistanceToWalk(Position const& point, Position const& from, Position const& to)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;

    float along = 0.0f;
    if (lengthSq > 0.0f)
        along = std::clamp(((point.GetPositionX() - from.GetPositionX()) * dx +
                            (point.GetPositionY() - from.GetPositionY()) * dy) /
                               lengthSq,
                           0.0f, 1.0f);

    return point.GetExactDist2d(from.GetPositionX() + dx * along, from.GetPositionY() + dy * along);
}

float VezaxBlastExitWalk(Position const& from, Position const& to, Position const& impact)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const length = std::hypot(dx, dy);
    float const radius = ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS;
    if (length <= 0.0f)
        return from.GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) < radius
                   ? std::numeric_limits<float>::max()
                   : 0.0f;

    float const fx = from.GetPositionX() - impact.GetPositionX();
    float const fy = from.GetPositionY() - impact.GetPositionY();
    float const along = (fx * dx + fy * dy) / length;
    float const discriminant = along * along - (fx * fx + fy * fy - radius * radius);
    if (discriminant <= 0.0f)
        return 0.0f;

    float const root = std::sqrt(discriminant);
    float const enter = -along - root;
    float const leave = -along + root;
    if (leave <= 0.0f || enter >= length)
        return 0.0f;

    return leave > length ? std::numeric_limits<float>::max() : leave;
}

bool VezaxDodgeClearsInTime(Player* bot, Position const& impact, Position const& spot)
{
    VezaxEncounterState const* state = VezaxStateOf(GET_PLAYERBOT_AI(bot));
    if (!state || !state->crashWindowMs)
        return true;

    uint32 const flightMs = state->crashWindowMs - ULDUAR_VEZAX_SHADOW_CRASH_LAND_SLACK_MS;
    uint32 const elapsedMs = getMSTimeDiff(state->crashCastMs, getMSTime());
    float const leftSeconds = elapsedMs < flightMs ? static_cast<float>(flightMs - elapsedMs) / 1000.0f : 0.0f;

    return VezaxBlastExitWalk(bot->GetPosition(), spot, impact) <= bot->GetSpeed(MOVE_RUN) * leftSeconds;
}

bool TryGetVezaxMarkedDodgeSpot(Player* bot, VezaxEncounterState const& state, Position const& impact, Position& spot)
{
    if (state.crashMarked != bot->GetGUID() || !bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    Position markSpot;
    if (!TryGetVezaxMarkSpot(bot, markSpot) ||
        markSpot.GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) <
            ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE ||
        !VezaxDodgeClearsInTime(bot, impact, markSpot))
        return false;

    spot = markSpot;
    return true;
}

bool VezaxStrafesAwayFromMark(Player* bot, VezaxEncounterState const& state, uint8 slotIndex)
{
    if (state.crashMarked.IsEmpty() || state.crashMarked == bot->GetGUID())
        return false;

    auto const marked = state.slotAssignments.find(state.crashMarked);
    return marked != state.slotAssignments.end() &&
           VezaxSlotIsRightGroup(marked->second) == VezaxSlotIsRightGroup(slotIndex);
}
}

void GatherVezaxHazards(Player* bot, std::vector<VezaxHazard>& hazards, float searchRadius)
{
    hazards.clear();
    if (!bot)
        return;

    for (Position const& position :
         GetDynamicObjectPositions(bot, searchRadius, SPELL_VEZAX_SHADOW_CRASH_FIELD))
    {
        VezaxHazard hazard;
        hazard.position = position;
        hazards.push_back(hazard);
    }
}

bool TryGetVezaxNearestHazard(Player* bot, std::vector<VezaxHazard> const& hazards,
                              VezaxHazard& hazard)
{
    if (!bot)
        return false;

    bool found = false;
    float bestDistance = std::numeric_limits<float>::max();

    for (VezaxHazard const& candidate : hazards)
    {
        float const distance =
            bot->GetExactDist2d(candidate.position.GetPositionX(), candidate.position.GetPositionY());
        if (found && distance >= bestDistance)
            continue;

        hazard = candidate;
        bestDistance = distance;
        found = true;
    }

    return found;
}

bool VezaxCanSoakShadowCrashField(Player* bot)
{
    if (!bot || !PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsMainTank(bot))
        return false;

    return bot->GetMaxPower(POWER_MANA) > 0;
}

bool TryGetVezaxShadowCrashImpact(PlayerbotAI* botAI, Position& impact)
{
    if (!GetVezax(botAI))
        return false;

    VezaxEncounterState const* state = VezaxStateOf(botAI);
    if (!state || !state->crashWindowMs ||
        getMSTimeDiff(state->crashCastMs, getMSTime()) >= state->crashWindowMs)
        return false;

    impact = state->crashImpact;
    return true;
}

bool VezaxWalkMeetsShadowCrash(PlayerbotAI* botAI, Position const& destination)
{
    Position impact;
    if (!TryGetVezaxShadowCrashImpact(botAI, impact))
        return false;

    if (destination.GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) <=
        ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE)
        return true;

    Player* bot = botAI->GetBot();
    float const nearest = VezaxDistanceToWalk(impact, bot->GetPosition(), destination);
    return nearest <= ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE &&
           nearest < bot->GetExactDist2d(impact.GetPositionX(), impact.GetPositionY());
}

bool VezaxReachSpellMeetsShadowCrash(PlayerbotAI* botAI)
{
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsAlive())
        return false;

    Player* bot = botAI->GetBot();
    float const reach = botAI->GetRange("spell") + bot->GetCombatReach() + target->GetCombatReach();
    float const apart = bot->GetExactDist2d(target);
    if (apart <= reach)
        return false;

    float const share = (apart - reach) / apart;
    Position const stop(bot->GetPositionX() + (target->GetPositionX() - bot->GetPositionX()) * share,
                        bot->GetPositionY() + (target->GetPositionY() - bot->GetPositionY()) * share,
                        bot->GetPositionZ());
    return VezaxWalkMeetsShadowCrash(botAI, stop);
}

bool VezaxMarkWalkMeetsShadowCrash(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->HasAura(SPELL_MARK_OF_THE_FACELESS))
        return false;

    Position impact;
    Unit* vezax = GetVezax(botAI);
    if (!vezax || !vezax->IsInCombat() || vezax->GetVictim() == bot || !TryGetVezaxShadowCrashImpact(botAI, impact))
        return false;

    Position spot;
    return TryGetVezaxMarkSpot(bot, spot) && VezaxWalkMeetsShadowCrash(botAI, spot);
}

bool VezaxEscapeUnderway(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->isMoving())
        return false;

    Unit* vezax = GetVezax(botAI);
    if (!vezax || !vezax->IsInCombat())
        return false;

    if (bot->HasAura(SPELL_MARK_OF_THE_FACELESS) && vezax->GetVictim() != bot)
        return true;

    if (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsMainTank(bot) && GetVezaxMarkedAlly(bot))
        return true;

    Position impact;
    return VezaxDodgesShadowCrash(bot) && TryGetVezaxShadowCrashImpact(botAI, impact) &&
           bot->GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) <=
               ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE;
}

bool VezaxDodgesShadowCrash(Player* bot) { return bot && !PlayerbotAI::IsMainTank(bot); }

bool TryGetVezaxDodgeSpot(Player* bot, Position const& impact, Position& spot)
{
    if (!bot)
        return false;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    Unit* vezax = botAI ? GetVezax(botAI) : nullptr;
    VezaxEncounterState const* state = VezaxStateOf(botAI);

    uint8 slotIndex = 0;
    Position slot;
    Position late;
    bool hasLate = false;
    if (vezax && state && TryGetVezaxDodgeSlot(bot, slotIndex) && TryGetVezaxSlotPosition(bot, slotIndex, slot))
    {
        if (TryGetVezaxMarkedDodgeSpot(bot, *state, impact, spot))
            return true;

        bool const away = VezaxStrafesAwayFromMark(bot, *state, slotIndex);
        float const clearance =
            away ? ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE : ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS;

        PullVezaxSlotIntoAnimusReach(bot, vezax, slot);

        float const strafe = VezaxSlotIsRightGroup(slotIndex) != away ? ULDUAR_VEZAX_CAMP_STRAFE
                                                                       : -ULDUAR_VEZAX_CAMP_STRAFE;
        Position strafed = VezaxCampPosition(slot, 0.0f, strafe);

        Position pulled;
        if (TryGetVezaxStrafeInAnimusReach(bot, strafed, impact, pulled))
        {
            if (VezaxDodgeClearsInTime(bot, impact, pulled))
            {
                spot = pulled;
                return true;
            }

            late = pulled;
            hasLate = true;
        }

        if (VezaxPlaceOnFloor(bot, strafed) &&
            strafed.GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) >= clearance)
        {
            if (VezaxDodgeClearsInTime(bot, impact, strafed))
            {
                spot = strafed;
                return true;
            }

            if (!hasLate)
            {
                late = strafed;
                hasLate = true;
            }
        }
    }

    std::vector<HazardCircle> const avoid = {{impact, ULDUAR_VEZAX_SHADOW_CRASH_DODGE_CLEARANCE}};
    Position const candidate = FindNearestPositionClearOfHazards(
        bot, avoid, ULDUAR_VEZAX_SHADOW_CRASH_DODGE_SEARCH_RADIUS, 2.0f, static_cast<float>(M_PI) / 8.0f,
        nullptr, VezaxFloorFilter(bot));

    if (candidate == Position())
    {
        if (!hasLate)
            return false;

        spot = late;
        return true;
    }

    spot = candidate;
    return true;
}

bool IsVezaxShadowCrashDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!VezaxDodgesShadowCrash(bot))
        return false;

    if (!VezaxFormationActive(botAI))
        return false;

    Position impact;
    if (!TryGetVezaxShadowCrashImpact(botAI, impact))
        return false;

    return bot->GetExactDist2d(impact.GetPositionX(), impact.GetPositionY()) <=
           ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE;
}

bool IsVezaxShadowCrashSoakDue(PlayerbotAI* botAI, Player* bot)
{
    if (!VezaxCanSoakShadowCrashField(bot))
        return false;

    if (bot->HasAura(SPELL_VEZAX_SHADOW_CRASH_FIELD))
        return false;

    if (!VezaxEncounterActive(botAI))
        return false;

    std::vector<VezaxHazard> hazards;
    GatherVezaxHazards(bot, hazards, ULDUAR_VEZAX_HAZARD_LOCAL_SEARCH_RADIUS);

    VezaxHazard field;
    if (!TryGetVezaxNearestHazard(bot, hazards, field))
        return false;

    return bot->GetExactDist2d(field.position.GetPositionX(), field.position.GetPositionY()) <=
           ULDUAR_VEZAX_SHADOW_CRASH_SOAK_MAX_TRAVEL;
}
}
