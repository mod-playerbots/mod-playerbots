/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronGaze.h"
#include "Playerbots.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronGazeTurn.h"
#include "YoggSaronPile.h"
#include "YoggSaronState.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTargets.h"
#include <algorithm>
#include <cmath>

namespace UldYoggSaron
{
bool YoggSaronGazeActive(Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    return yogg && yogg->HasAura(SPELL_LUNATIC_GAZE_YS);
}

void YoggSaronTickGazeClock(YoggSaronEncounterState& state, Player* bot)
{
    if (!OnPlatformLevel(bot))
        return;

    YoggSaronEncounterState::GazeClock& clock = state.gazeClock;
    if (YoggSaronBeforePhase3(bot))
        clock = YoggSaronEncounterState::GazeClock();

    if (!YoggSaronInPhase3(bot))
        return;

    uint32 const now = getMSTime();
    if (!clock.phaseMs)
        clock.phaseMs = now;

    bool const up = YoggSaronGazeActive(bot);
    if (up && !clock.up)
        clock.lastMs = now;
    clock.up = up;
}

bool YoggSaronTurnsEarly(Player* bot)
{
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) || YoggSaronOnBrainLevel(bot))
        return false;

    uint32 const sanity = YoggSaronSanityOf(bot);
    if (!sanity || sanity >= YoggSaronGazeTurn::SHORT_SANITY || !YoggSaronInPhase3(bot))
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || !state->gazeClock.phaseMs)
        return false;

    uint32 const now = getMSTime();
    YoggSaronGazeTurn::Clock clock;
    clock.up = state->gazeClock.up;
    clock.sincePhaseMs = getMSTimeDiff(state->gazeClock.phaseMs, now);
    if (state->gazeClock.lastMs)
        clock.sinceLastMs = getMSTimeDiff(state->gazeClock.lastMs, now);

    return YoggSaronGazeTurn::Early(sanity, YoggSaronNearestCreature(bot, NPC_SANITY_WELL) != nullptr, clock);
}

bool YoggSaronTurnedFromGaze(Player* bot) { return YoggSaronGazeActive(bot) || YoggSaronTurnsEarly(bot); }

bool YoggSaronOutsideGaze(Player* bot, Unit* yogg, Unit* target)
{
    return YoggSaronHeadingGap(bot->GetAngle(target), bot->GetAngle(yogg)) >= ULDUAR_YOGG_SARON_GAZE_SAFE_SEPARATION;
}

bool GazeDue(Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    if (!yogg)
        return false;

    bool const phase3 = YoggSaronInPhase3(bot);
    if (phase3 && PlayerbotAI::IsHeal(bot))
        return true;

    bool const up = yogg->HasAura(SPELL_LUNATIC_GAZE_YS);
    if (!phase3 || PlayerbotAI::IsTank(bot))
        return up;

    if (YoggSaronTurnsEarly(bot))
        return true;

    Unit* target = CurrentTargetOf(bot);
    return up || (target && target->IsAlive() && !bot->isMoving() && YoggSaronOutsideGaze(bot, yogg, target));
}

bool TurnFromGaze(YoggSaronFighter& legs, Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    if (!yogg)
        return false;

    float const pi = static_cast<float>(M_PI);
    float const towardYogg = bot->GetAngle(yogg);
    float const away = Position::NormalizeOrientation(towardYogg + pi);
    auto const turnOnTheSpot = [bot](float heading)
    {
        if (!bot->isMoving())
            TurnTo(bot, heading);

        return false;
    };

    if (PlayerbotAI::IsHeal(bot))
        return turnOnTheSpot(away);

    bool const tank = PlayerbotAI::IsTank(bot);
    bool const early = YoggSaronTurnsEarly(bot);
    bool const threatened = early || YoggSaronGazeActive(bot);
    bool const dragging = YoggSaronBeaconDragging(bot);
    Unit* target = CurrentTargetOf(bot);
    bool switched = false;
    if (threatened && !tank && !bot->isMoving() &&
        !(target && target->IsAlive() && YoggSaronOutsideGaze(bot, yogg, target)))
        if (Unit* side = YoggSaronGazeSideTarget(bot); side && legs.Attack(side))
        {
            target = side;
            switched = true;
        }

    float facePile = away;
    if (tank && !bot->isMoving() && !dragging)
    {
        std::vector<float> const pile = YoggSaronPileBearings(bot);
        if (target && target != bot && target->IsAlive())
            if (auto const keep = YoggSaronPile::Best(pile, bot->GetAngle(target), towardYogg, away))
            {
                float const heading = Position::NormalizeOrientation(keep->heading);
                if (!TurnTo(bot, heading) && YoggSaronHeadingGap(bot->GetOrientation(), bot->GetAngle(target)) >
                                                 YoggSaronPile::TARGET_ARC)
                    bot->SetFacingTo(heading);

                return false;
            }

        if (auto const turn = YoggSaronPile::Best(pile, std::nullopt, towardYogg, away))
            facePile = Position::NormalizeOrientation(turn->heading);
    }

    if (target && target->IsAlive() && !bot->isMoving() && YoggSaronOutsideGaze(bot, yogg, target))
    {
        float const towardTarget = bot->GetAngle(target);
        float const facing = bot->GetOrientation();
        float const turn =
            std::max(0.0f, (0.75f * pi - YoggSaronHeadingGap(towardTarget, towardYogg)) / 2.0f);
        bool const leftOfYogg = Position::NormalizeOrientation(towardTarget - towardYogg) > pi;
        bool const clear = !threatened &&
                           YoggSaronHeadingGap(facing, towardYogg) >= ULDUAR_YOGG_SARON_GAZE_CLEAR_ARC &&
                           YoggSaronHeadingGap(facing, towardTarget) <= pi / 4.0f;
        if (!clear)
            TurnTo(bot, Position::NormalizeOrientation(towardTarget + (leftOfYogg ? -turn : turn)));

        return switched;
    }

    if (!threatened && !tank)
        return false;

    if (dragging || YoggSaronBeaconStageWalking(bot))
        return turnOnTheSpot(away);

    if (tank && YoggSaronGuardianLoose(bot))
        return turnOnTheSpot(facePile);

    bot->SetFacingTo(facePile);
    return true;
}
}
