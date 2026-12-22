/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionActions.h"

#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Random.h"
#include "SartharionDefensives.h"
#include "SartharionDodges.h"
#include "SartharionDrakes.h"
#include "SartharionFlank.h"
#include "SartharionHealing.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionTsunami.h"
#include "Timer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

using namespace OsSartharion;

namespace
{
constexpr std::array<float, 4> DRAKE_SIDE_DEGREES = {60.0f, -60.0f, 90.0f, -90.0f};
constexpr float WAVE_STAND_MAX_WALK = 12.0f;
constexpr float WAVE_STAND_TOLERANCE = 1.0f;
}

bool SartharionPositioningAction::MoveToClamped(float x, float y, float tolerance, MovementPriority priority)
{
    ClampDestination(x, y);

    if (bot->GetExactDist2d(x, y) <= tolerance)
        return false;

    bool const forced = priority == MovementPriority::MOVEMENT_FORCED;
    if (forced && bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    return IssueMove(x, y, priority, forced);
}

bool SartharionPositioningAction::IssueMove(float x, float y, MovementPriority priority, bool rejectOnCollision)
{
    float z = 0.0f;
    if (!ResolveMoveDestination(bot, x, y, z, rejectOnCollision))
        return false;

    return MoveTo(OS_MAP_ID, x, y, z, false, false, false, false, priority, true);
}

bool SartharionHoldAction::IssueMove(float x, float y, MovementPriority priority, bool rejectOnCollision)
{
    float z = 0.0f;
    if (!ResolveMoveDestination(bot, x, y, z, rejectOnCollision))
        return false;

    return MoveTo(OS_MAP_ID, x, y, z, false, false, false, false, priority, true);
}

bool SartharionTsunamiCorridorAction::Execute(Event /*event*/)
{
    Position stand;
    if (MeleeWaveStand(bot, stand) == WaveStand::Walk && bot->GetExactDist2d(&stand) <= WAVE_STAND_MAX_WALK)
        return MoveToClamped(stand.GetPositionX(), stand.GetPositionY(), 0.0f, MovementPriority::MOVEMENT_FORCED);

    return MoveToClamped(CorridorHoldX(bot), SafeCorridorY(bot), CORRIDOR_ARRIVAL_TOLERANCE,
                         MovementPriority::MOVEMENT_FORCED);
}

bool SartharionAvoidTwilightFissureAction::Execute(Event /*event*/)
{
    Unit* fissure = FissureNear(bot, FISSURE_CLEAR_RADIUS);
    if (!fissure)
        return false;

    TsunamiWave const wave = ClassifyTsunamiWave(bot);
    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    if (mainTank && wave != TsunamiWave::None)
        return false;

    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const stepY = WaveClearsY(by, wave) ? by : SafeCorridorY(bot);
    float const fx = fissure->GetPositionX();
    float const fy = fissure->GetPositionY();
    float const step = FISSURE_CLEAR_RADIUS + FISSURE_STEP_MARGIN;
    bool const ordered = mainTank || IsOffTank(bot);

    std::array<std::pair<float, float>, 4> candidates = {{
        {fx + step, stepY},
        {fx - step, stepY},
        {bx, fy + step},
        {bx, fy - step},
    }};

    if (mainTank)
    {
        float const holdX = TankHoldX(bot);
        candidates = {{
            {holdX, fy - step},
            {holdX, fy + step},
            {fx + step, stepY},
            {fx - step, stepY},
        }};
    }
    else if (ordered)
    {
        candidates = {{
            {bx, fy - step},
            {bx, fy + step},
            {fx + step, stepY},
            {fx - step, stepY},
        }};
    }

    Unit* boss = GetSartharion(bot);
    std::vector<Unit*> const drakes = ordered ? std::vector<Unit*>() : LandedDrakes(bot);
    auto const ownSideSafe = [&](float x, float y)
    {
        if ((bx - fx) * (x - bx) + (by - fy) * (y - by) < 0.0f)
            return false;

        Position const point(x, y, bot->GetPositionZ(), 0.0f);
        return !InSartharionCone(boss, point) && !InFlameBreath(boss, point) &&
               std::none_of(drakes.begin(), drakes.end(),
                            [&point](Unit* drake) { return InDrakeBreath(drake, point); });
    };

    float bestX = 0.0f;
    float bestY = 0.0f;
    float bestClearance = -1.0f;
    float bestWalk = 0.0f;
    for (bool const strict : {!ordered, false})
    {
        for (auto& candidate : candidates)
        {
            float x = candidate.first;
            float y = candidate.second;
            ClampDestination(x, y);

            if (!WaveClearsY(y, wave) || (strict && !ownSideSafe(x, y)))
                continue;

            float const clearance = std::hypot(x - fx, y - fy);
            float const walk = std::hypot(x - bx, y - by);
            if (clearance >= FISSURE_CLEAR_RADIUS)
            {
                if (ordered)
                    return MoveToClamped(x, y, 0.0f, MovementPriority::MOVEMENT_FORCED);

                if (bestClearance >= FISSURE_CLEAR_RADIUS && walk >= bestWalk)
                    continue;
            }
            else if (clearance <= bestClearance)
                continue;

            bestClearance = clearance;
            bestWalk = walk;
            bestX = x;
            bestY = y;
        }

        if (bestClearance >= 0.0f || !strict)
            break;
    }

    if (bestClearance < 0.0f)
        return false;

    return MoveToClamped(bestX, bestY, 0.0f, MovementPriority::MOVEMENT_FORCED);
}

bool SartharionFlankAction::Execute(Event /*event*/)
{
    Position stand;
    if (!SartharionFlankStand(bot, stand))
        return false;

    return MoveToClamped(stand.GetPositionX(), stand.GetPositionY(), CORRIDOR_ARRIVAL_TOLERANCE);
}

bool SartharionDrakeRearAction::Execute(Event /*event*/)
{
    Unit* drake = bot->GetVictim();
    if (!drake || !IsDrakeEntry(drake->GetEntry()))
        return false;

    Position waveStand;
    if (MeleeWaveStand(bot, waveStand) == WaveStand::Walk)
        return MoveToClamped(waveStand.GetPositionX(), waveStand.GetPositionY(), WAVE_STAND_TOLERANCE);

    float const reach = std::max(bot->GetMeleeRange(drake) - FLANK_STAND_BACK, 1.0f);

    float const spread = frand(0.0f, DRAKE_REAR_DRAW_DEGREES) * static_cast<float>(M_PI) / 180.0f;
    float const rear = drake->GetOrientation() + static_cast<float>(M_PI);
    TsunamiWave const wave = ClassifyTsunamiWave(bot);
    Unit* boss = GetSartharion(bot);

    auto const standAt = [&](float bearing)
    {
        float x = drake->GetPositionX() + reach * std::cos(bearing);
        float y = drake->GetPositionY() + reach * std::sin(bearing);

        if (!WaveClearsY(y, wave))
            y = SafeCorridorY(bot);

        ClampDestination(x, y);
        return Position(x, y, bot->GetPositionZ(), 0.0f);
    };

    bool rearBreathed = false;
    for (float const bearing : {rear + spread, rear - spread})
    {
        Position const stand = standAt(bearing);
        if (drake->GetExactDist2d(&stand) <= DRAKE_BREATH_RANGE && !BehindDrake(drake, stand))
            continue;

        if (InFlameBreath(boss, stand))
        {
            rearBreathed = true;
            continue;
        }

        return MoveToClamped(stand.GetPositionX(), stand.GetPositionY(), CORRIDOR_ARRIVAL_TOLERANCE);
    }

    if (!rearBreathed)
        return false;

    for (float const degrees : DRAKE_SIDE_DEGREES)
    {
        Position const stand = standAt(rear + degrees * static_cast<float>(M_PI) / 180.0f);
        if (InDrakeBreath(drake, stand) || InFlameBreath(boss, stand))
            continue;

        return MoveToClamped(stand.GetPositionX(), stand.GetPositionY(), CORRIDOR_ARRIVAL_TOLERANCE);
    }

    return false;
}

bool SartharionReturnToPlatformAction::Execute(Event /*event*/)
{
    if (IsOffTank(bot))
    {
        Position const anchor = OffTankAnchor(bot);
        return MoveToClamped(anchor.GetPositionX(), anchor.GetPositionY(), 0.0f, MovementPriority::MOVEMENT_FORCED);
    }

    float const x = PlayerbotAI::IsMainTank(bot) ? TankHoldX(bot) : RaidLineX(bot);
    return MoveToClamped(x, SafeCorridorY(bot), 0.0f, MovementPriority::MOVEMENT_FORCED);
}

bool SartharionRaidHoldAction::Execute(Event /*event*/)
{
    float const corridorY = SafeCorridorY(bot);

    if (std::abs(bot->GetPositionY() - corridorY) > CORRIDOR_ARRIVAL_TOLERANCE)
    {
        float const holdX = CorridorHoldX(bot);
        return !FissureBlocks(bot, holdX, corridorY) && MoveToClamped(holdX, corridorY);
    }

    if (ClassifyTsunamiWave(bot) != TsunamiWave::None)
        return false;

    float const lineX = RaidLineX(bot);
    if (FissureBlocks(bot, lineX, corridorY))
        return false;

    return MoveToClamped(lineX, corridorY, RaidLineToleranceX(bot));
}

Player* SartharionRedirectThreatAction::GetRedirectTank() { return RedirectTankFor(bot); }

Unit* SartharionRedirectThreatAction::GetThreatDumpTarget() { return RedirectDumpTarget(bot); }

bool SartharionTranquilizeEnrageAction::Execute(Event /*event*/)
{
    Unit* target = TranquilizeTargetFor(bot);
    if (!target)
        return false;

    return botAI->CanCastSpell("tranquilizing shot", target) && botAI->CastSpell("tranquilizing shot", target);
}

bool SartharionAttackTargetAction::Execute(Event /*event*/)
{
    Unit* target = GetSartharionTarget(botAI);
    if (!target)
        return false;

    return AttackDirect(target);
}

bool SartharionOffTankCooldownAction::Execute(Event /*event*/)
{
    uint32 const spell = NextTankDefensive(botAI, bot);
    return spell && botAI->CastSpell(spell, bot);
}

bool SartharionMainTankHoldAction::Execute(Event /*event*/)
{
    Unit* boss = GetSartharion(bot);
    if (!boss)
        return false;

    if (bot->GetVictim() != boss)
        Attack(boss);
    else if (bot->GetTarget() != boss->GetGUID())
        bot->SetSelection(boss->GetGUID());

    float x = TankHoldX(bot);
    float y = SafeCorridorY(bot);

    if (!MainTankDragDone(bot))
    {
        uint32 const now = getMSTime();
        uint32 dragStartedMs = MainTankDragStartedMs(bot);
        if (!dragStartedMs)
        {
            dragStartedMs = now;
            SartharionNoteDragStarted(bot, dragStartedMs);
        }

        uint32 arrivedMs = MainTankDragArrivedMs(bot);
        bool const onPoint = bot->GetExactDist2d(MAIN_TANK_DRAG_X, MAIN_TANK_DRAG_Y) <= MAIN_TANK_DRAG_TOLERANCE;

        if (!onPoint)
            arrivedMs = 0;
        else if (!arrivedMs)
            arrivedMs = now;

        SartharionNoteDragArrived(bot, arrivedMs);

        bool const dwellDone = arrivedMs && getMSTimeDiff(arrivedMs, now) >= MAIN_TANK_DRAG_DWELL_MS &&
                               !boss->isMoving() && boss->GetExactDist2d(bot) <= bot->GetMeleeRange(boss);
        bool const timedOut = getMSTimeDiff(dragStartedMs, now) > MAIN_TANK_DRAG_TIMEOUT_MS;

        if (dwellDone || timedOut)
        {
            if (!dwellDone)
            {
                LOG_WARN("playerbots",
                         "Obsidian Sanctum: main tank gave up the pull drag at ({:.1f}, {:.1f}), "
                         "{:.1f}yd short of the corner",
                         bot->GetPositionX(), bot->GetPositionY(),
                         bot->GetExactDist2d(MAIN_TANK_DRAG_X, MAIN_TANK_DRAG_Y));
            }

            SartharionNoteDragDone(bot);
            return false;
        }

        if (onPoint)
            return false;

        return IssueMove(MAIN_TANK_DRAG_X, MAIN_TANK_DRAG_Y, MovementPriority::MOVEMENT_COMBAT, false);
    }

    ClampDestination(x, y);

    if (FissureBlocks(bot, x, y))
        return false;

    if (bot->GetExactDist2d(x, y) <= CorridorToleranceFor(bot))
        return false;

    return IssueMove(x, y, MovementPriority::MOVEMENT_COMBAT, false);
}

bool SartharionDrakeLandingPositionAction::Execute(Event /*event*/)
{
    Unit* drake = FindInboundDrake(bot);
    if (!drake)
        return false;

    Position const* landing = LandingPositionFor(drake->GetEntry());
    if (!landing)
        return false;

    if (IsOffTank(bot))
    {
        Position stand;
        OffTankStand(bot, drake, true, stand);
        return MoveToClamped(stand.GetPositionX(), stand.GetPositionY());
    }

    float y = landing->GetPositionY();
    if (!WaveClearsY(y, ClassifyTsunamiWave(bot)))
        y = SafeCorridorY(bot);

    return MoveToClamped(landing->GetPositionX() + OFFTANK_EAST_OFFSET, y);
}

bool SartharionOffTankHoldAction::Execute(Event /*event*/)
{
    if (Unit* stray = OffTankTauntTarget(bot))
    {
        if (stray->GetDiminishing(DIMINISHING_TAUNT) < DIMINISHING_LEVEL_3 &&
            EncounterHelpers::ClassTauntReady(botAI) && EncounterHelpers::CastClassTaunt(botAI, stray))
            return true;
    }
    else if (EncounterHelpers::ClassTauntReady(botAI))
    {
        Unit* add = OffTankAtPile(bot) ? PileAddFor(bot) : OffTankAddTauntTarget(bot);
        if (add && add->GetVictim() != bot &&
            add->GetDiminishing(DIMINISHING_TAUNT) < DIMINISHING_LEVEL_TAUNT_IMMUNE &&
            EncounterHelpers::CastClassTaunt(botAI, add))
            return true;
    }

    Unit* primary = OffTankChargeFor(bot);

    if (primary)
    {
        if (bot->GetVictim() != primary)
            Attack(primary);
        else if (bot->GetTarget() != primary->GetGUID())
            bot->SetSelection(primary->GetGUID());
    }
    else
    {
        Unit* boss = GetSartharion(bot);
        if (boss && (bot->GetVictim() == boss || AI_VALUE(Unit*, "current target") == boss))
        {
            bot->AttackStop();
            context->GetValue<Unit*>("current target")->Set(nullptr);
        }
    }

    Position const anchor = OffTankAnchor(bot);
    float x = anchor.GetPositionX();
    float y = anchor.GetPositionY();
    ClampDestination(x, y);

    if (FissureBlocks(bot, x, y))
        return false;

    if (bot->GetExactDist2d(x, y) <= CORRIDOR_ARRIVAL_TOLERANCE)
        return false;

    return IssueMove(x, y, MovementPriority::MOVEMENT_COMBAT, false);
}

bool SartharionTankShapeshiftAction::Execute(Event /*event*/)
{
    for (char const* form : {"dire bear form", "bear form"})
    {
        if (botAI->CanCastSpell(form, bot) && botAI->CastSpell(form, bot))
            return true;
    }
    return false;
}

bool SartharionMainTankCooldownAction::Execute(Event /*event*/)
{
    uint32 const spell = NextMainTankButton(botAI);
    return spell && botAI->CastSpell(spell, bot);
}

bool SartharionBeaconAction::Execute(Event /*event*/)
{
    Player* tank = BeaconDueOn(botAI);
    return tank && botAI->CastSpell(SPELL_BEACON_OF_LIGHT, tank);
}

bool SartharionGuardianSpiritAction::Execute(Event /*event*/)
{
    Player* tank = GuardianSpiritDueOn(botAI);
    return tank && botAI->CastSpell(SPELL_GUARDIAN_SPIRIT, tank);
}

bool SartharionWaveHotAction::Execute(Event /*event*/)
{
    WaveHotCast const cast = WaveHotFor(botAI);
    return cast.spellId && botAI->CastSpell(cast.spellId, cast.tank);
}

bool SartharionMainTankAuraAction::Execute(Event /*event*/) { return botAI->CastSpell("fire resistance aura", bot); }

bool SartharionDemoralizeAction::Execute(Event /*event*/)
{
    Unit* boss = DemoralizeTargetFor(botAI);
    return boss && botAI->CastSpell("demoralizing shout", boss);
}

bool SartharionRealmDefensiveAction::Execute(Event /*event*/)
{
    uint32 const spell = NextMagicDefensive(botAI, bot, 0);
    return spell && botAI->CastSpell(spell, bot);
}

bool SartharionEnterTwilightPortalAction::Execute(Event /*event*/)
{
    GameObject* portal = bot->FindNearestGameObject(GoId::TwilightPortal, 100.0f);
    if (!portal)
        return false;

    if (!WaveClearsY(portal->GetPositionY(), ClassifyTsunamiWave(bot)))
        return false;

    if (!InOsPortalUseRange(bot, portal))
        return MoveTo(portal, 0.0f, MovementPriority::MOVEMENT_COMBAT);

    return UseOsPortal(bot, portal);
}

bool SartharionExitTwilightPortalAction::Execute(Event /*event*/)
{
    GameObject* portal = bot->FindNearestGameObject(GoId::NormalPortal, 100.0f);
    if (!portal)
        return false;

    if (!WaveClearsY(portal->GetPositionY(), ClassifyTsunamiWave(bot)) && !OutrunsLeftWave(bot, portal))
        return false;

    if (!InOsPortalUseRange(bot, portal))
        return MoveTo(portal, 0.0f, MovementPriority::MOVEMENT_COMBAT);

    return UseOsPortal(bot, portal);
}

bool SartharionRealmReengageAction::Execute(Event /*event*/)
{
    Unit* pick = GetSartharionTarget(botAI);
    return pick && EncounterHelpers::SelectTarget(botAI, pick);
}
