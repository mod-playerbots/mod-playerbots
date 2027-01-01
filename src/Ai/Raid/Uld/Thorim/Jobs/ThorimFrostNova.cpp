/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimFrostNova.h"
#include "Creature.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimBlizzard.h"
#include "ThorimCamp.h"
#include "ThorimLightning.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <vector>

namespace UldThorim
{
namespace
{
bool SteppedOutOfNova(ThorimEncounterState const& state, ThorimMine const* mine)
{
    return mine && mine->novaStep.stepped && mine->novaStep.landedMs == state.sifLandedMs;
}

std::vector<HazardCircle> ChainBodies(Player* bot, ThorimEncounterState const& state)
{
    std::vector<HazardCircle> bodies;
    uint8 const* ownSlot = RangedSlotOf(bot);
    for (Player* member : OthersOnFloor(bot))
    {
        uint8 const* slot = ownSlot ? Known(state.rangedSlots, member->GetGUID()) : nullptr;
        if (slot && *slot == *ownSlot)
            continue;

        ThorimMine const* mine = Known(state.mine, member->GetGUID());
        bool const steps = SteppedOutOfNova(state, mine) && !member->HasUnitState(UNIT_STATE_ROOT);
        bodies.emplace_back(steps ? mine->novaStep.step : member->GetPosition(),
                            ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN +
                                bot->GetCombatReach() + member->GetCombatReach());
    }

    return bodies;
}

Spot ClearOfNova(Player* bot, Unit* boss, ThorimEncounterState const& state, Position const& prefer)
{
    std::vector<HazardCircle> circles = ThorimBlizzardCircles(bot);
    circles.emplace_back(state.sifSpot, ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS);
    std::vector<HazardCircle> const bodies = ChainBodies(bot, state);
    std::vector<HazardCircle> clearOfChain = circles;
    clearOfChain.insert(clearOfChain.end(), bodies.begin(), bodies.end());

    Unit* orb = ThorimLitOrb(bot);
    float const coneBearing = orb ? BearingTo(*boss, *orb) : 0.0f;
    bool const inZone = ThorimSpotUnderBlizzard(bot, *bot);
    bool const inCone = orb && InCampCone(boss, orb, *bot);
    uint32 const nowMs = getMSTime();
    bool const standsClear = !inZone && !bot->isMoving() &&
                             state.sifSpot.GetExactDist2d(bot) >= ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS;

    HazardSweepCache cache;
    for (bool const chainClear : {true, false})
        for (float const minRange :
             {ULDUAR_THORIM_FROST_NOVA_STEP_BOSS_CLEARANCE, ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE})
        {
            if (chainClear && bodies.empty())
                continue;

            auto const accept = [&](float x, float y)
            {
                float const range = boss->GetExactDist2d(x, y);
                Position const step(x, y, bot->GetPositionZ());
                if (!InsideArenaWalls(x, y) || range > ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE || range < minRange ||
                    (orb && InCone(boss, coneBearing, step, ULDUAR_THORIM_CONE_STEP_MARGIN)))
                    return false;

                if (orb && (inCone || ThorimCampWalkEntersLitCone(bot, step)) && !ThorimWalkBeatsCone(bot, step, nowMs))
                    return false;

                return inZone || !ThorimWalkUnderBlizzard(bot, *bot, step);
            };

            auto const reaches = [bot](HazardCircle const& body)
            { return body.first.GetExactDist2d(bot) < body.second; };
            if (standsClear && accept(bot->GetPositionX(), bot->GetPositionY()) &&
                !(chainClear && std::any_of(bodies.begin(), bodies.end(), reaches)))
                return bot->GetPosition();

            Spot const found = NearestClear(bot, chainClear ? clearOfChain : circles,
                                            ULDUAR_THORIM_FROST_NOVA_STEP_SEARCH, prefer, accept, &cache);
            if (found)
                return found;
        }

    return std::nullopt;
}

bool StepClearsCone(Player* bot, ThorimEncounterState const& state, Position const& destination)
{
    ThorimMine const* mine = MineOf(bot);
    if (!SteppedOutOfNova(state, mine) || bot->HasUnitState(UNIT_STATE_ROOT) || !ThorimLitOrb(bot) ||
        ThorimCampWaitingOnChain(bot))
        return false;

    bool const litDuringStep =
        getMSTimeDiff(state.sifLandedMs, state.lightningOrbLitMs) < ULDUAR_THORIM_FROST_NOVA_WINDOW_MS;
    if (!litDuringStep && !ThorimFrostNovaPending(bot))
        return false;

    Position const& step = mine->novaStep.step;
    bool const inCone = ThorimCampSpotInLitCone(bot, *bot);
    if ((!inCone && !ThorimCampWalkEntersLitCone(bot, destination)) || ThorimCampSpotInLitCone(bot, step) ||
        ThorimCampWalkEntersLitCone(bot, step) || ThorimSpotUnderBlizzard(bot, step))
        return false;

    return !inCone || ThorimCampSpotInLitCone(bot, destination) ||
           bot->GetExactDist2d(step) <= bot->GetExactDist2d(destination);
}

bool WalkBackHeld(Player* bot, Unit* boss, ThorimEncounterState const& state, Position const& destination)
{
    ThorimMine& mine = Mine(bot);
    ThorimNovaStep& held = mine.novaStep;
    if (!SteppedOutOfNova(state, &mine) || held.walkBackDone || ThorimFrostNovaPending(bot))
        return false;

    uint8 const* slot = RangedSlotOf(bot);
    float const walk = bot->GetExactDist2d(destination);
    float const speed = bot->GetSpeed(MOVE_RUN);
    uint32 const walkMs =
        speed > 0.0f ? static_cast<uint32>(walk / speed * 1000.0f) : ULDUAR_THORIM_NOVA_CHAIN_HOLD_MS;
    uint32 const withinMs = std::min(walkMs + ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS, ULDUAR_THORIM_NOVA_CHAIN_HOLD_MS);
    bool const hold = slot && !bot->HasUnitState(UNIT_STATE_ROOT) && !bot->isMoving() &&
                      walk > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE &&
                      bot->GetExactDist2d(held.step) <= ULDUAR_THORIM_RING_ARRIVE_TOLERANCE &&
                      ThorimChainLightningLandsWithin(state, boss, withinMs) && !ThorimSpotUnderBlizzard(bot, *bot) &&
                      !ThorimCampSpotInLitCone(bot, *bot) && ThorimCampWalkBridgesChain(bot, *slot, destination) &&
                      !ThorimCampWalkBridgesChain(bot, *slot, bot->GetPosition());
    held.walkBackDone = !hold;
    return hold;
}

int32 NovaLeftMs(ThorimEncounterState const& state)
{
    return state.sifNovaMs ? static_cast<int32>(state.sifNovaMs - getMSTime()) : 0;
}

bool NovaCatchesWalk(Player* bot, ThorimEncounterState const& state, Position const& destination)
{
    int32 const leftMs = NovaLeftMs(state);
    float const clearance = ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS - ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE;
    float const walk = bot->GetExactDist2d(destination);
    if (leftMs <= 0 || walk <= 0.0f || bot->HasUnitState(UNIT_STATE_ROOT) ||
        state.sifSpot.GetExactDist2d(bot) < clearance)
        return false;

    float const share = std::min(bot->GetSpeed(MOVE_RUN) * static_cast<float>(leftMs) / 1000.0f / walk, 1.0f);
    Position const reached(bot->GetPositionX() + (destination.GetPositionX() - bot->GetPositionX()) * share,
                           bot->GetPositionY() + (destination.GetPositionY() - bot->GetPositionY()) * share,
                           bot->GetPositionZ());
    return state.sifSpot.GetExactDist2d(reached) < clearance &&
           (!ThorimCampSpotInLitCone(bot, *bot) || ThorimCampSpotInLitCone(bot, reached) ||
            ThorimWalkBeatsCone(bot, destination, state.sifNovaMs));
}
}

void ScanThorimSifLanding(ThorimEncounterState& state, Player* bot)
{
    if (!ScanDue(state.sifScanMs, ULDUAR_THORIM_SIF_SCAN_INTERVAL_MS))
        return;

    Creature* sif = bot->FindNearestCreature(NPC_SIF, ULDUAR_THORIM_FLOOR_RANGE);
    if (!sif || sif->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return;

    uint32 const now = getMSTime();
    if (!state.sifLandedMs || state.sifSpot.GetExactDist2d(sif) > ULDUAR_THORIM_SIF_LANDING_MOVE)
    {
        state.sifSpot = sif->GetPosition();
        state.sifLandedMs = std::max<uint32>(now, 1);
        state.sifNovaMs = state.sifLandedMs + ULDUAR_THORIM_FROST_NOVA_ROOT_MS + ULDUAR_THORIM_SIF_SCAN_INTERVAL_MS;
    }

    Spell* cast = sif->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (cast && (cast->GetSpellInfo()->Id == SPELL_SIF_FROST_NOVA_10 ||
                 cast->GetSpellInfo()->Id == SPELL_SIF_FROST_NOVA_25))
        state.sifNovaMs = now + static_cast<uint32>(std::max(cast->GetCastTimeRemaining(), 0)) +
                          ULDUAR_THORIM_SIF_SCAN_INTERVAL_MS;
}

bool ThorimFrostNovaPending(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->sifLandedMs &&
           GetMSTimeDiffToNow(state->sifLandedMs) < ULDUAR_THORIM_FROST_NOVA_WINDOW_MS;
}

bool ThorimFrostNovaStepping(Player* bot)
{
    return ThorimFrostNovaPending(bot) && SteppedOutOfNova(*ThorimStateOf(bot), MineOf(bot));
}

bool ThorimFrostNovaStepShort(Player* bot, Position const& spot)
{
    return ThorimFrostNovaStepping(bot) && !bot->HasUnitState(UNIT_STATE_ROOT) &&
           MineOf(bot)->novaStep.step.GetExactDist2d(spot) <= ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE &&
           ThorimStateOf(bot)->sifSpot.GetExactDist2d(bot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS &&
           bot->GetExactDist2d(spot) > ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE;
}

bool ThorimFrostNovaStep(Player* bot, Unit* boss, Position& spot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (state && ThorimFrostNovaPending(bot) && !bot->HasUnitState(UNIT_STATE_ROOT) &&
        (state->sifSpot.GetExactDist2d(bot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS ||
         state->sifSpot.GetExactDist2d(spot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS))
    {
        ThorimNovaStep& held = Mine(bot).novaStep;
        if (held.landedMs != state->sifLandedMs)
        {
            held = {};
            held.landedMs = state->sifLandedMs;
        }

        bool const stale = held.stepped && (ThorimSpotUnderBlizzard(bot, held.step) ||
                                            ThorimCampSpotInLitCone(bot, held.step));
        if ((!held.stepped || stale) && ScanDue(held.soughtMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        {
            Spot const step = ClearOfNova(bot, boss, *state, spot);
            held.stepped = step.has_value();
            held.step = step.value_or(held.step);
        }

        if (held.stepped)
            spot = held.step;

        return held.stepped;
    }

    if (state && StepClearsCone(bot, *state, spot))
        spot = MineOf(bot)->novaStep.step;
    else if (state && WalkBackHeld(bot, boss, *state, spot))
        spot = bot->GetPosition();
    else
        return false;

    return true;
}

bool ThorimFrostNovaWalkHeld(Player* bot, Position const& destination)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    bool const held = state && NovaCatchesWalk(bot, *state, destination);
    Mine(bot).novaStep.walkHeld = held;
    return held;
}

bool ThorimFrostNovaCastHeld(Player* bot)
{
    ThorimMine const* mine = MineOf(bot);
    return mine && mine->novaStep.walkHeld && NovaLeftMs(*ThorimStateOf(bot)) > 0 && ThorimCampSpotInLitCone(bot, *bot);
}

void ThorimTickFrostNovaCastBreaks(ThorimEncounterState& state, Player* bot)
{
    uint32 const sinceMs = GetMSTimeDiffToNow(state.sifLandedMs);
    if (!state.sifLandedMs || sinceMs >= ULDUAR_THORIM_FROST_NOVA_ROOT_MS || !ThorimPhase2Active(bot))
        return;

    int32 const leastMs = static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS);
    for (Player* member : FloorMembers(bot))
    {
        float const away = state.sifSpot.GetExactDist2d(member);
        float const speed = member->GetSpeed(MOVE_RUN);
        Spell* cast =
            away < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS && speed > 0.0f ? PinningCast(member) : nullptr;
        if (!cast || !TakesRangedSpot(member))
            continue;

        ThorimMine& mine = state.mine[member->GetGUID()];
        int32 const walkMs = static_cast<int32>((ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS - away) / speed * 1000.0f);
        int32 const slackMs = static_cast<int32>(ULDUAR_THORIM_FROST_NOVA_ROOT_MS - sinceMs) - walkMs - leastMs;
        if (mine.novaBreakLandedMs == state.sifLandedMs || cast->GetCastTimeRemaining() <= std::max(slackMs, leastMs))
            continue;

        mine.novaBreakLandedMs = state.sifLandedMs;
        AiOf(member)->RequestSpellInterrupt();
    }
}
}
