/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLActions.h"
#include "BWLHelpers.h"
#include "EncounterHelpers.h"
#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"

using namespace BlackwingLairHelpers;
using namespace EncounterHelpers;

static constexpr float INCREMENTAL_MOVE_STEP_DISTANCE = 3.0f;
// Straight on, then 45 and 90 degrees to each side: a step slides around a drake.
static constexpr float STEP_ANGLE_OFFSETS[] = {0.0f, M_PI_4, -M_PI_4, M_PI_2, -M_PI_2};

static constexpr float RAZORGORE_CONE_RADIUS = 15.0f;
static constexpr float RAZORGORE_CONE_ARC = M_PI;
static constexpr float RAZORGORE_BACK_FUZZ_ARC = M_PI_4;
static constexpr float RAZORGORE_RANGE_DISTANCE = 15.0f;
static constexpr float RAZORGORE_MELEE_DISTANCE = 3.0f;

static constexpr float VAELASTRASZ_REPULSION_RANGE = 20.0f;
static constexpr float VAELASTRASZ_TAIL_SWEEP_RECOVERY_RANGE = 30.0f;
static constexpr float VAELASTRASZ_RANGED_BIAS_THRESHOLD = 25.0f;
static constexpr float VAELASTRASZ_RANGED_BIAS_FLEE_WEIGHT = 0.7f;
static constexpr float VAELASTRASZ_RANGED_BIAS_BOSS_WEIGHT = 1.0f - VAELASTRASZ_RANGED_BIAS_FLEE_WEIGHT;

// General

bool BwlOnyxiaScaleCloakAuraCheckAction::Execute(Event /*event*/)
{
    bot->AddAura(static_cast<uint32>(BlackwingLairSpells::SPELL_ONYXIA_SCALE_CLOAK), bot);
    return true;
}

bool BwlOnyxiaScaleCloakAuraCheckAction::isUseful()
{
    return !bot->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_ONYXIA_SCALE_CLOAK));
}

bool BwlTurnOffSuppressionDeviceAction::Execute(Event /*event*/)
{
    GuidVector gos = AI_VALUE(GuidVector, "nearest game objects");
    for (auto i = gos.begin(); i != gos.end(); ++i)
    {
        GameObject* go = botAI->GetGameObject(*i);
        if (IsActiveSuppressionDeviceInRange(go, bot))
        {
            go->SetGoState(GO_STATE_ACTIVE);
        }
    }
    return true;
}

// Razorgore the Untamed

bool BwlRazorgoreAvoidAoeAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "razorgore the untamed");
    if (!boss)
        return false;

    // The current target should not move.
    // Also prevents non-tanks from rotating the boss if they have aggro.
    if (boss->GetVictim() == bot)
        return false;

    float distance = bot->GetDistance2d(boss);

    // Bot is too close and standing in Razorgore's frontal cone
    if (distance <= RAZORGORE_CONE_RADIUS && boss->HasInArc(RAZORGORE_CONE_ARC, bot))
    {
        // Target position: directly behind the boss with a small random fuzz
        // to prevent all bots stacking on the same spot
        float moveAngle = boss->GetOrientation() + M_PI + frand(-RAZORGORE_BACK_FUZZ_ARC, RAZORGORE_BACK_FUZZ_ARC);
        float razorgoreRadius = PlayerbotAI::IsRanged(bot) ? RAZORGORE_RANGE_DISTANCE : RAZORGORE_MELEE_DISTANCE;

        float targetMoveX = boss->GetPositionX() + razorgoreRadius * cos(moveAngle);
        float targetMoveY = boss->GetPositionY() + razorgoreRadius * sin(moveAngle);

        // Move incrementally toward the target. Allows course correction.
        float dX = targetMoveX - bot->GetPositionX();
        float dY = targetMoveY - bot->GetPositionY();
        float dist = sqrt(dX * dX + dY * dY);
        if (dist == 0.0f)
            dist = 0.1f;

        float moveX = bot->GetPositionX() + (dX / dist) * INCREMENTAL_MOVE_STEP_DISTANCE;
        float moveY = bot->GetPositionY() + (dY / dist) * INCREMENTAL_MOVE_STEP_DISTANCE;

        return MoveTo(boss->GetMapId(), moveX, moveY, bot->GetPositionZ(), false, false,
                      false, false, MovementPriority::MOVEMENT_COMBAT, true);
    }

    // Ranged outside the cone but too close => back off to avoid War Stomp
    if (PlayerbotAI::IsRanged(bot))
    {
        float distToTravel = RAZORGORE_RANGE_DISTANCE - distance;
        if (distToTravel > 0)
            return MoveAway(boss, distToTravel);
    }

    return false;
}

bool BwlRazorgoreMarkBossAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "razorgore the untamed");
    if (!boss)
        return false;

    if (AreRazorgoreEggsAlive(botAI))
    {
        if (IsRazorgoreOffTank(bot))
        {
            if (MarkTargetWithMoon(bot, boss))
                return true;

            SetRtiTarget(botAI, "moon");

            if (AI_VALUE(Unit*, "current target") != boss)
                return Attack(boss);
        }
    }
    else
    {
        ClearTargetIcon(bot, RtiTargetValue::moonIndex);
    }

    return false;
}

bool BwlRazorgoreMarkBossAction::isUseful()
{
    return PlayerbotAI::IsTank(bot);
}

// Vaelastrasz the Corrupt

bool BwlVaelastraszMoveAwayAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "vaelastrasz the corrupt");

    // Current target with Burning Adrenaline stays put when Vaelastrasz is alive.
    if (boss && boss->IsAlive() && boss->GetVictim() == bot)
        return false;

    float fleeX, fleeY;
    if (!CalculateFleeDirection(boss, fleeX, fleeY))
        return false;

    return MoveAlongFleeDirection(boss, fleeX, fleeY);
}

bool BwlVaelastraszMoveAwayAction::CalculateFleeDirection(Unit const* boss, float& fleeX, float& fleeY) const
{
    fleeX = 0.0f;
    fleeY = 0.0f;
    bool bossDead = !boss || !boss->IsAlive();

    if (Group const* group = bot->GetGroup())
    {
        for (GroupReference const* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player* p = gref->GetSource();
            if (!p || p == bot || !p->IsAlive() || p->GetMapId() != bot->GetMapId())
                continue;

            // Boss alive: ignore other Burning Adrenaline bots so they can group together
            if (!bossDead && p->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_BURNING_ADRENALINE)))
                continue;

            // Compute a flee direction via weighted repulsion from other bots.
            // Weighted repulsion: closer = stronger push (linear falloff to 20y)
            float dist = bot->GetDistance2d(p);
            if (dist < VAELASTRASZ_REPULSION_RANGE && dist > 0.1f)
            {
                float weight = 1.0f - dist / VAELASTRASZ_REPULSION_RANGE;
                fleeX += (bot->GetPositionX() - p->GetPositionX()) / dist * weight;
                fleeY += (bot->GetPositionY() - p->GetPositionY()) / dist * weight;
            }
        }
    }

    float fleeLen = sqrt(fleeX * fleeX + fleeY * fleeY);

    // No repulsion
    if (fleeLen < 0.1f)
    {
        // Tail Sweep recovery: move back toward boss
        if (!bossDead && bot->GetDistance2d(boss) > VAELASTRASZ_TAIL_SWEEP_RECOVERY_RANGE)
        {
            float toBossX = boss->GetPositionX() - bot->GetPositionX();
            float toBossY = boss->GetPositionY() - bot->GetPositionY();
            float dist = sqrt(toBossX * toBossX + toBossY * toBossY);
            if (dist > 0.1f)
            {
                fleeX = toBossX / dist;
                fleeY = toBossY / dist;
                return true;
            }
        }
        return false;
    }

    fleeX /= fleeLen;
    fleeY /= fleeLen;

    // Ranged: blend flee direction toward boss when >25y to stay in cast range
    if (!bossDead && PlayerbotAI::IsRanged(bot))
    {
        float bossDist = bot->GetDistance2d(boss);
        if (bossDist > VAELASTRASZ_RANGED_BIAS_THRESHOLD)
        {
            float toBossX = (boss->GetPositionX() - bot->GetPositionX()) / bossDist;
            float toBossY = (boss->GetPositionY() - bot->GetPositionY()) / bossDist;
            if (fleeX * toBossX + fleeY * toBossY < 0.0f)
            {
                fleeX = fleeX * VAELASTRASZ_RANGED_BIAS_FLEE_WEIGHT + toBossX * VAELASTRASZ_RANGED_BIAS_BOSS_WEIGHT;
                fleeY = fleeY * VAELASTRASZ_RANGED_BIAS_FLEE_WEIGHT + toBossY * VAELASTRASZ_RANGED_BIAS_BOSS_WEIGHT;
                float len = sqrt(fleeX * fleeX + fleeY * fleeY);
                fleeX /= len;
                fleeY /= len;
            }
        }
    }

    return true;
}

bool BwlVaelastraszMoveAwayAction::MoveAlongFleeDirection(Unit const* boss, float fleeX, float fleeY)
{
    bool bossDead = !boss || !boss->IsAlive();
    float baseAngle = atan2(fleeY, fleeX);

    // Pass 1: ranged try LOS positions first
    // Pass 2: everyone, no LOS req
    for (bool requireLos : {true, false})
    {
        // Ranged bots try LOS positions first, then fall back to no-LOS.
        if (requireLos && (!PlayerbotAI::IsRanged(bot) || bossDead))
            continue;

        // Try 5 angles (0°, ±45°, ±90°) around the flee direction to slide along walls.
        static constexpr float angleOffsets[] = {0.0f, M_PI_4, -M_PI_4, M_PI_2, -M_PI_2};
        for (float offset : angleOffsets)
        {
            float angle = baseAngle + offset;
            float targetX = bot->GetPositionX() + INCREMENTAL_MOVE_STEP_DISTANCE * cos(angle);
            float targetY = bot->GetPositionY() + INCREMENTAL_MOVE_STEP_DISTANCE * sin(angle);

            // Reject if LOS to boss would break (only checked in Pass 1 for ranged)
            if (requireLos && boss && !boss->IsWithinLOS(targetX, targetY, bot->GetPositionZ()))
                continue;

            if (MoveTo(bot->GetMapId(), targetX, targetY, bot->GetPositionZ(), false, false,
                       false, false, MovementPriority::MOVEMENT_FORCED, true))
                return true;
        }
    }

    return false;
}

// Broodlord Lashlayer

bool BwlBroodlordRangedMoveAwayAction::Execute(Event /*event*/)
{
    if (Unit* boss = AI_VALUE2(Unit*, "find target", "broodlord lashlayer"))
    {
        float distToTravel = BROODLORD_SAFE_DISTANCE - bot->GetDistance2d(boss);
        if (distToTravel > 0.0f)
            return MoveAway(boss, distToTravel);
    }
    return false;
}

// Firemaw / Ebonroc / Flamegor

bool BwlBlackDrakeAvoidBreathAction::isUseful()
{
    Unit const* boss = GetTarget();
    if (!boss)
        return false;

    // Only reposition while standing in the frontal breath cone.
    // No tail-swipe check: unlike RearFlankAction there is no rear danger zone here.
    return boss->HasInArc(2.0f * minAngle, bot);
}

// Chromaggus

bool BwlUseHourglassSandAction::Execute(Event /*event*/)
{
    return botAI->CastSpell(static_cast<uint32>(BlackwingLairSpells::SPELL_HOURGLASS_SAND), bot);
}

// Nefarian

bool BwlNefarianKillCorruptedTotemAction::Execute(Event /*event*/)
{
    Unit* totem = FindCorruptedTotem(botAI);
    return totem && Attack(totem);
}

// Trash

// The spread walks this far past the gap to the distance, because the Wyrmguard follows a step behind.
static constexpr float WYRMGUARD_SPREAD_MARGIN = 1.0f;

bool BwlDeathTalonWyrmguardTrackAction::Execute(Event /*event*/)
{
    TrackWyrmguardPack(botAI);
    return false;
}

bool BwlDeathTalonWyrmguardResetAction::Execute(Event /*event*/)
{
    return ResetWyrmguardInstance(botAI);
}

bool BwlDeathTalonWyrmguardMarkAction::Execute(Event /*event*/)
{
    return MarkWyrmguards(botAI);
}

bool BwlDeathTalonWyrmguardHoldSelectAction::Execute(Event /*event*/)
{
    bool acted = SelectTarget(botAI, GetWyrmguardKillTarget(GetWyrmguardAttackers(botAI)));
    for (Unit* wyrmguard : GetEngagedPackWyrmguards(bot))
    {
        if (IsAttackingTarget(bot, wyrmguard))
            acted |= StopAttackingTarget(bot, wyrmguard);
    }

    // The combat engine has no follow, but one from before the fight runs on and takes the bot to a leader at the pack.
    if (botAI->GetState() == BOT_STATE_COMBAT && !IsWyrmguardReleased(botAI) &&
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
    {
        bot->GetMotionMaster()->Clear();
        bot->StopMoving();
        AI_VALUE(LastMovement&, "last movement").msTime = 0;
        acted = true;
    }
    return acted;
}

bool BwlDeathTalonWyrmguardTakeAction::Execute(Event event)
{
    Unit* wyrmguard = GetAssignedWyrmguard(botAI);
    if (!wyrmguard)
        return false;

    if (AI_VALUE(Unit*, "current target") != wyrmguard && !Attack(wyrmguard))
        return false;

    return wyrmguard->GetVictim() == bot || botAI->DoSpecificAction("taunt spell", event, true);
}

// The point the collision check returns decides whether a step goes towards a drake, not the point aimed at.
static bool GetStepEndAwayFromDrakes(Player* bot, std::vector<Unit*> const& drakes, float& x, float& y, float& z)
{
    return bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                          bot->GetPositionZ(), x, y, z) &&
           !IsStepTowardsDrake(bot, drakes, x, y);
}

bool BwlDeathTalonWyrmguardTankSpreadAction::Execute(Event /*event*/)
{
    Unit* wyrmguard = GetAssignedWyrmguard(botAI);
    Unit const* other = wyrmguard ? FindWyrmguardToSpreadFrom(botAI, wyrmguard) : nullptr;
    if (!other || !IsMovingAllowed() || IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED))
        return false;

    // The Wyrmguard follows the tank, so the tank walks as far as the Wyrmguards are short of the distance. An off-tank
    // walks out to its own side, the others away from the nearest Wyrmguard.
    float angle = other->GetAngle(bot);
    float side = 0.0f;
    bool const offTank = GetWyrmguardSideAngle(botAI, angle, &side);
    float const distance = WYRMGUARD_SPREAD_DISTANCE - wyrmguard->GetExactDist(other) + WYRMGUARD_SPREAD_MARGIN;

    // An off-tank tries straight out and 45 degrees to each side, in mirrored order for slot 1 and 2. 90 degrees
    // would take it back towards the foot or the raid.
    float const diagonal = M_PI_4;
    std::vector<float> const offsets =
        offTank ? std::vector<float>{0.0f, side * diagonal, -side * diagonal}
                : std::vector<float>(std::begin(STEP_ANGLE_OFFSETS), std::end(STEP_ANGLE_OFFSETS));

    std::vector<Unit*> const drakes = GetUnengagedDrakes(bot);
    for (float offset : offsets)
    {
        Position const destination(bot->GetPositionX() + distance * cos(angle + offset),
                                   bot->GetPositionY() + distance * sin(angle + offset), bot->GetPositionZ());
        float x;
        float y;
        bool backwards;
        float z = bot->GetPositionZ();
        if (!GetStepToPosition(bot, destination, 0.0f, wyrmguard, x, y, backwards) ||
            !GetStepEndAwayFromDrakes(bot, drakes, x, y, z))
            continue;

        if (MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, MovementPriority::MOVEMENT_FORCED, true,
                   backwards))
            return true;
    }
    return false;
}

bool BwlDeathTalonWyrmguardRangedMoveAwayAction::MoveAwayFromWyrmguard(Unit* wyrmguard, float distance)
{
    if (!IsMovingAllowed() || IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED))
        return false;

    std::vector<Unit*> const drakes = GetUnengagedDrakes(bot);
    float const baseAngle = wyrmguard->GetAngle(bot);

    for (float offset : STEP_ANGLE_OFFSETS)
    {
        float const angle = baseAngle + offset;
        float x = bot->GetPositionX() + distance * cos(angle);
        float y = bot->GetPositionY() + distance * sin(angle);
        float z = bot->GetPositionZ();
        if (!GetStepEndAwayFromDrakes(bot, drakes, x, y, z))
            continue;

        if (MoveTo(bot->GetMapId(), x, y, z, false, false, true, true, MovementPriority::MOVEMENT_FORCED, true))
            return true;
    }
    return false;
}

Unit* BwlDeathTalonWyrmguardRangedMoveAwayAction::GetTarget()
{
    return FindWyrmguardToMoveAwayFrom(botAI);
}

bool BwlDeathTalonWyrmguardRangedMoveAwayAction::Execute(Event /*event*/)
{
    Unit* target = GetTarget();
    return target && MoveAwayFromWyrmguard(target, WYRMGUARD_SAFE_DISTANCE - bot->GetDistance2d(target));
}

// A tank with a Wyrmguard on it near the foot runs towards the raid. It runs forward while the pack is far behind and
// backs up when the pack is close, until the Wyrmguards it holds are far enough from the foot of Ebonroc's ramp.
bool BwlDeathTalonWyrmguardPullBackAction::Execute(Event /*event*/)
{
    Unit* wyrmguard = FindWyrmguardToPullBack(botAI);
    if (!wyrmguard || !IsMovingAllowed() || IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED))
        return false;

    Position const foot(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);
    float const angle = GetWyrmguardPullBackAngle(botAI);
    float const distance = WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH;

    std::vector<Unit*> const drakes = GetUnengagedDrakes(bot);
    for (float offset : STEP_ANGLE_OFFSETS)
    {
        Position const destination(foot.GetPositionX() + distance * cos(angle + offset),
                                   foot.GetPositionY() + distance * sin(angle + offset), bot->GetPositionZ());
        float x;
        float y;
        bool backwards;
        float z = bot->GetPositionZ();
        if (!GetStepToPosition(bot, destination, 0.0f, wyrmguard, x, y, backwards) ||
            !GetStepEndAwayFromDrakes(bot, drakes, x, y, z))
            continue;

        if (MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, MovementPriority::MOVEMENT_FORCED, true,
                   backwards))
            return true;
    }
    return false;
}

bool BwlDeathTalonWyrmguardEbonrocCallAction::Execute(Event /*event*/)
{
    WyrmguardEbonrocCall const call = GetDueWyrmguardEbonrocCall(botAI);
    std::string text;
    switch (call)
    {
        case WyrmguardEbonrocCall::Wait:
            text = PlayerbotTextMgr::instance().GetBotTextOrDefault("bwl_wyrmguard_ebonroc_wait",
                                                                    "Wait, Ebonroc is close to the pack.", {});
            break;
        case WyrmguardEbonrocCall::Position:
            text = PlayerbotTextMgr::instance().GetBotTextOrDefault("bwl_wyrmguard_tanks_position",
                                                                    "Wait, the tanks are getting into position.", {});
            break;
        case WyrmguardEbonrocCall::Clear:
            text = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "bwl_wyrmguard_ebonroc_clear", "Clear, Ebonroc is walking away. Pull them back to the tanks.", {});
            break;
        default:
            return false;
    }

    Group* group = bot->GetGroup();
    if (!group || !(group->isRaidGroup() ? botAI->SayToRaid(text) : botAI->SayToParty(text)))
        return false;

    NoteWyrmguardEbonrocCall(botAI, call);
    return true;
}

// A follow movement or another move runs on after the follow action is stopped: end it, unless it goes to the target.
static void StopStrayMovement(Player* bot, LastMovement& lastMove, Position const& target)
{
    bool const follows = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE;
    bool const goesThere =
        lastMove.lastMoveShort.GetExactDist2d(target.GetPositionX(), target.GetPositionY()) < WYRMGUARD_STATION_RADIUS;
    if (!follows && (!bot->isMoving() || goesThere))
        return;

    bot->GetMotionMaster()->Clear();
    bot->StopMoving();
    lastMove.msTime = 0;
}

bool BwlDeathTalonWyrmguardWaitFollowAction::isUseful()
{
    Position point;
    return GetWyrmguardWaitPoint(botAI, point);
}

bool BwlDeathTalonWyrmguardWaitFollowAction::Execute(Event /*event*/)
{
    Position point;
    if (!GetWyrmguardWaitPoint(botAI, point))
        return false;

    // A follow movement that runs on would carry the bot past the point.
    if (bot->GetExactDist2d(point) < WYRMGUARD_STATION_RADIUS)
    {
        if (!bot->isMoving())
            return false;

        bot->GetMotionMaster()->Clear();
        bot->StopMoving();
        return true;
    }

    if (!IsMovingAllowed())
        return false;

    StopStrayMovement(bot, AI_VALUE(LastMovement&, "last movement"), point);
    return MoveTo(bot->GetMapId(), point.GetPositionX(), point.GetPositionY(), point.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_NORMAL, true);
}

bool BwlDeathTalonWyrmguardReleaseAction::isUseful()
{
    // The command ends `stay` as well, so the wait point that the bot gets then counts.
    Position point;
    return bot->GetMapId() == BWL_MAP_ID &&
           (IsWyrmguardStationActive(botAI) || GetWyrmguardWaitPoint(botAI, point, true));
}

bool BwlDeathTalonWyrmguardReleaseAction::Execute(Event /*event*/)
{
    NoteWyrmguardRelease(botAI);
    return false;
}

bool BwlDeathTalonWyrmguardCommandHeldAction::isUseful()
{
    // The base action of a pull or tank attack command acts on tanks only.
    return bot->GetMapId() == BWL_MAP_ID && (commandedAction == "attack my target" || PlayerbotAI::IsTank(bot)) &&
           !IsEbonrocClearForPull(bot);
}

bool BwlDeathTalonWyrmguardCommandHeldAction::Execute(Event event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    bool const pullMyTarget = commandedAction == "pull my target";
    Unit* target = pullMyTarget ? (requester ? requester->GetSelectedUnit() : nullptr)
                                : GetWyrmguardCommandTarget(botAI, commandedAction);
    if (!IsWyrmguardTagHeld(botAI, target))
        return false;

    if (pullMyTarget)
        NoteWyrmguardHeldPull(botAI, target);

    // One answer per player and command: the other bots take the same command in the same moment.
    if (requester && NoteWyrmguardRefusal(botAI, requester, commandedAction))
        botAI->Whisper(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                           "bwl_wyrmguard_command_held",
                           "Not yet, Ebonroc is close to the pack. Wait until he walks back up his ramp.", {}),
                       requester->GetName());

    return true;
}

// The two other owners wait on each side of the point where the pull back ends, so that the Wyrmguards
// arrive within taunt reach of them and far from the healers and the DPS.
bool BwlDeathTalonWyrmguardTakePositionAction::Execute(Event /*event*/)
{
    Position station;
    if (!IsMovingAllowed() || !GetWyrmguardStation(botAI, station) ||
        bot->GetExactDist2d(station) < WYRMGUARD_STATION_RADIUS)
        return false;

    StopStrayMovement(bot, AI_VALUE(LastMovement&, "last movement"), station);
    return MoveTo(bot->GetMapId(), station.GetPositionX(), station.GetPositionY(), station.GetPositionZ(), false,
                  false, false, false, MovementPriority::MOVEMENT_NORMAL, true);
}
