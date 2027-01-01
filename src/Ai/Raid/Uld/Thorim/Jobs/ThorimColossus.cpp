/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimColossus.h"
#include "Map.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Spell.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>

namespace UldThorim
{
namespace
{
class BarrierBailAction : public MovementAction
{
public:
    using MovementAction::MovementAction;

    bool Execute(Event /*event*/) override
    {
        Unit* colossus = IsThorimBarrierBailDue(bot) ? GetThorimRunicColossus(bot) : nullptr;
        return colossus && MoveAway(colossus, ULDUAR_THORIM_BARRIER_BAIL_DISTANCE - bot->GetDistance(colossus));
    }
};

float SmashClearX(Player const* bot, bool leftLane)
{
    float const clearance =
        ULDUAR_THORIM_RUNIC_SMASH_RADIUS + bot->GetCombatReach() + ULDUAR_THORIM_RUNIC_SMASH_MARGIN;
    return leftLane ? ULDUAR_THORIM_RUNIC_SMASH_LEFT_HAND_MAX_X + clearance
                    : ULDUAR_THORIM_RUNIC_SMASH_RIGHT_HAND_MIN_X - clearance;
}

float SmashDepth(Player const* bot, float x, bool leftLane)
{
    float const clearX = SmashClearX(bot, leftLane);
    return leftLane ? x - clearX : clearX - x;
}

bool HoldsCorridorPack(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && IsThorimGauntletMob(attacker))
            return true;

    return false;
}

bool ClearOfSmash(Player* bot, float x, bool leftLane)
{
    return SmashDepth(bot, x, leftLane) >= (HoldsCorridorPack(bot) ? ULDUAR_THORIM_RUNIC_SMASH_TANK_SLACK : 0.0f);
}

struct SmashLine
{
    Position stand;
    bool hits;
};

std::optional<SmashLine> SmashLineOf(Player* bot)
{
    std::optional<bool> const lane = ThorimRunicSmashArmed(bot) ? ThorimSafeLane(bot) : std::nullopt;
    if (!lane || PartOf(bot).tank || PartOf(bot).heals || SmashDepth(bot, bot->GetPositionX(), *lane) < 0.0f)
        return std::nullopt;

    Unit* target = CurrentTargetOf(bot);
    if (!target || !target->IsAlive())
        return std::nullopt;

    bool const melee = !PartOf(bot).ranged;
    float const walk = bot->GetCombatReach() + target->GetCombatReach() +
                       (melee ? sPlayerbotAIConfig.MeleeDistance : AiOf(bot)->GetRange("spell"));
    float const away = bot->GetExactDist2d(target);
    float const endX = target->GetPositionX() + (bot->GetPositionX() - target->GetPositionX()) * walk / away;
    if (away <= walk || SmashDepth(bot, endX, *lane) >= 0.0f)
        return std::nullopt;

    float const x =
        SmashClearX(bot, *lane) + (*lane ? ULDUAR_THORIM_SMASH_LINE_DEPTH : -ULDUAR_THORIM_SMASH_LINE_DEPTH);
    float const across = x - target->GetPositionX();
    float const hit = melee ? bot->GetMeleeRange(target) : walk;
    float const reach = hit - ULDUAR_THORIM_SMASH_LINE_INSET;
    float const along = std::sqrt(std::max(0.0f, reach * reach - across * across));
    float const y =
        std::clamp(bot->GetPositionY(), target->GetPositionY() - along, target->GetPositionY() + along);
    return SmashLine{Position(x, y, bot->GetPositionZ()), away <= hit};
}

bool BarrierBurnsMelee(Player* bot)
{
    Unit* colossus = !PartOf(bot).ranged && !PartOf(bot).tank && NearThorimEncounter(bot) &&
                             GetThorimSquad(bot) == ThorimSquad::Gauntlet
                         ? GetThorimRunicColossus(bot)
                         : nullptr;
    return colossus && colossus->HasAura(SPELL_THORIM_RUNIC_BARRIER);
}
}

void TickRunicSmash(ThorimEncounterState& state, Player* bot)
{
    if (!ScanDue(state.smashScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    Unit* colossus = GetThorimRunicColossus(bot);
    if (!colossus || colossus->IsInCombat())
    {
        state.runicSmashSide = 0;
        state.runicSmashSeenMs = 0;
        return;
    }

    for (uint32 const smash : {SPELL_THORIM_RUNIC_SMASH_LEFT, SPELL_THORIM_RUNIC_SMASH_RIGHT})
    {
        if (!colossus->FindCurrentSpellBySpellId(smash))
            continue;

        state.runicSmashSide = smash;
        state.runicSmashSeenMs = state.smashScanMs;
        return;
    }
}

std::optional<bool> ThorimSafeLane(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->runicSmashSide
               ? std::optional<bool>(state->runicSmashSide == SPELL_THORIM_RUNIC_SMASH_RIGHT)
               : std::nullopt;
}

bool ThorimRunicSmashImminent(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->runicSmashSeenMs &&
           GetMSTimeDiffToNow(state->runicSmashSeenMs) < ULDUAR_THORIM_RUNIC_SMASH_LATCH_MS;
}

bool ThorimRunicSmashArmed(Player* bot)
{
    return ThorimRunicSmashImminent(bot) && bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD &&
           PastThorimPortcullis(bot) && GetThorimSquad(bot) == ThorimSquad::Gauntlet;
}

void ThorimTickRunicSmashCastBreaks(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimRunicSmashImminent(bot))
        return;

    for (Player* member : LivingMembers(bot))
    {
        Spell* cast = PinningCast(member);
        if (!cast || cast->GetCastTimeRemaining() <= static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS))
            continue;

        uint32& brokenMs = state.mine[member->GetGUID()].smashBreakMs;
        if ((brokenMs && GetMSTimeDiffToNow(brokenMs) < ULDUAR_THORIM_RUNIC_SMASH_BREAK_GAP_MS) ||
            !ThorimRunicSmashArmed(member) || !ThorimRunicSmashDodgeIndex(member))
            continue;

        brokenMs = getMSTime();
        AiOf(member)->RequestSpellInterrupt();
    }
}

void ThorimTickBarrierBail(ThorimEncounterState& state, Player* bot)
{
    if (PartOf(bot).ranged || PartOf(bot).tank)
        return;

    bool const bailing = state.barrierBailing.count(bot->GetGUID());
    float const healthPct = bot->GetHealthPct();
    if (!BarrierBurnsMelee(bot) || (bailing && healthPct >= ULDUAR_THORIM_BARRIER_RESUME_HEALTH_PCT))
        state.barrierBailing.erase(bot->GetGUID());
    else if (!bailing && healthPct <= ULDUAR_THORIM_BARRIER_BAIL_HEALTH_PCT)
        state.barrierBailing.insert(bot->GetGUID());
}

bool ThorimBarrierBailLatched(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->barrierBailing.count(bot->GetGUID()) && BarrierBurnsMelee(bot);
}

bool IsThorimBarrierBailDue(Player* bot)
{
    return ThorimBarrierBailLatched(bot) &&
           bot->GetDistance(GetThorimRunicColossus(bot)) < ULDUAR_THORIM_BARRIER_BAIL_DISTANCE;
}

std::optional<uint8> ThorimRunicSmashDodgeIndex(Player* bot)
{
    std::optional<bool> const lane = ThorimRunicSmashImminent(bot) ? ThorimSafeLane(bot) : std::nullopt;
    if (!lane || bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD ||
        GetThorimSquad(bot) != ThorimSquad::Gauntlet || ClearOfSmash(bot, bot->GetPositionX(), *lane))
        return std::nullopt;

    return ThorimResolveGauntletIndex(bot);
}

bool ThorimRunicSmashSpotClear(Player* bot, float x)
{
    std::optional<bool> const lane = ThorimRunicSmashArmed(bot) ? ThorimSafeLane(bot) : std::nullopt;
    return !lane || ClearOfSmash(bot, x, *lane);
}

Position ThorimSmashWaypoint(Player* bot, uint8 index)
{
    bool const leftLane = ThorimSafeLane(bot).value_or(false);
    Position const& waypoint = GetThorimGauntletWaypoint(leftLane, index);
    if (!ThorimRunicSmashImminent(bot) || !HoldsCorridorPack(bot))
        return waypoint;

    float const side = leftLane ? 1.0f : -1.0f;
    float x = SmashClearX(bot, leftLane) + side * ULDUAR_THORIM_RUNIC_SMASH_TANK_DEPTH;
    float y = waypoint.GetPositionY();
    float z = waypoint.GetPositionZ();
    if ((x - waypoint.GetPositionX()) * side <= 0.0f ||
        !bot->GetMap()->CheckCollisionAndGetValidCoords(bot, waypoint.GetPositionX(), waypoint.GetPositionY(),
                                                        waypoint.GetPositionZ(), x, y, z) ||
        (x - waypoint.GetPositionX()) * side <= 0.0f)
        return waypoint;

    return Position(x, y, z);
}

bool ThorimRunicSmashReachHeld(Player* bot) { return SmashLineOf(bot).has_value(); }

Spot ThorimSmashLineWalk(Player* bot)
{
    std::optional<SmashLine> const line = SmashLineOf(bot);
    return line && !line->hits && bot->GetExactDist2d(line->stand) > ULDUAR_THORIM_SMASH_LINE_INSET
               ? Spot(line->stand)
               : std::nullopt;
}

bool DodgeRunicSmash(RaidWalkAction& self, Player* bot)
{
    std::optional<uint8> const index = ThorimRunicSmashDodgeIndex(bot);
    if (!index)
        return false;

    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    Position const spot = ThorimSmashWaypoint(bot, *index);
    ThorimReleaseStalledWalk(bot);
    ThorimReleaseRetargetedWalk(bot, spot);
    return GoTo(self, spot, MovementPriority::MOVEMENT_COMBAT, false);
}

bool WalkAlongSmashLine(RaidWalkAction& self, Player* bot)
{
    Spot stand = ThorimSmashLineWalk(bot);
    if (!stand ||
        !bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                        bot->GetPositionZ(), stand->m_positionX, stand->m_positionY,
                                                        stand->m_positionZ) ||
        !ThorimRunicSmashSpotClear(bot, stand->GetPositionX()))
        return false;

    ThorimReleaseStalledWalk(bot);
    return GoTo(self, *stand);
}

RowAction BailFromRunicBarrier() { return MakeRow<BarrierBailAction>(); }
}
