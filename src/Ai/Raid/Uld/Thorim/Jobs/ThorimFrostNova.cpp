/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimFrostNova.h"

#include <algorithm>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimBlizzard.h"
#include "ThorimCamp.h"
#include "ThorimLightning.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldThorim
{
namespace
{
void ThorimFrostNovaChainBodies(Player* bot, ThorimEncounterState const& state, std::vector<HazardCircle>& out)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint8 ownSlot = 0;
    bool const camp = RangedSlotOf(bot, ownSlot);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !MemberCounts(member, bot->GetInstanceId()) || !member->IsInWorld() ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            continue;

        uint8 slot = 0;
        if (camp && RangedSlotOf(member, slot) && slot == ownSlot)
            continue;

        Position body = member->GetPosition();
        auto const held = state.mine.find(member->GetGUID());
        if (held != state.mine.end() && held->second.novaStep.stepped &&
            held->second.novaStep.landedMs == state.sifLandedMs && !member->HasUnitState(UNIT_STATE_ROOT))
            body = held->second.novaStep.step;

        out.emplace_back(body, ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN +
                                   bot->GetCombatReach() + member->GetCombatReach());
    }
}

bool ThorimFrostNovaClearSpot(PlayerbotAI* botAI, Player* bot, Unit* boss, ThorimEncounterState const& state,
                              Position const& prefer, Position& out)
{
    Position const& sif = state.sifSpot;
    std::vector<HazardCircle> circles;
    circles.emplace_back(sif, ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS);
    for (Position const& zone : ThorimBlizzardSpots(bot))
        circles.emplace_back(zone, ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE);

    std::vector<HazardCircle> clearOfChain = circles;
    ThorimFrostNovaChainBodies(bot, state, clearOfChain);

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    float const coneBearing = orb ? BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY()) : 0.0f;
    float const halfWidth = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_CONE_STEP_MARGIN;
    bool const inZone = ThorimSpotUnderBlizzard(bot, *bot);
    bool const standsClear =
        !inZone && !bot->isMoving() && sif.GetExactDist2d(bot) >= ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS;

    struct NovaPass
    {
        float minRange;
        bool chainClear;
    };

    HazardSweepCache cache;
    for (NovaPass const pass : {NovaPass{ULDUAR_THORIM_FROST_NOVA_STEP_BOSS_CLEARANCE, true},
                                NovaPass{ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE, true},
                                NovaPass{ULDUAR_THORIM_FROST_NOVA_STEP_BOSS_CLEARANCE, false},
                                NovaPass{ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE, false}})
    {
        if (pass.chainClear && clearOfChain.size() == circles.size())
            continue;

        float const minRange = pass.minRange;
        std::vector<HazardCircle> const& hazards = pass.chainClear ? clearOfChain : circles;
        auto const accept = [bot, boss, orb, coneBearing, halfWidth, inZone, minRange](float x, float y)
        {
            if (x < ULDUAR_THORIM_ARENA_BOX_MIN_X || x > ULDUAR_THORIM_ARENA_BOX_MAX_X ||
                y < ULDUAR_THORIM_ARENA_BOX_MIN_Y || y > ULDUAR_THORIM_ARENA_BOX_MAX_Y)
                return false;

            float const range = boss->GetExactDist2d(x, y);
            if (range > ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE || range < minRange ||
                (orb && AbsAngleDelta(BearingFromBoss(boss, x, y), coneBearing) <= halfWidth))
                return false;

            return inZone || !ThorimWalkUnderBlizzard(bot, *bot, Position(x, y, bot->GetPositionZ()));
        };

        auto const clearOfBodies = [&circles, &hazards](float x, float y)
        {
            for (size_t index = circles.size(); index < hazards.size(); ++index)
                if (hazards[index].first.GetExactDist2d(x, y) < hazards[index].second)
                    return false;

            return true;
        };

        if (standsClear && accept(bot->GetPositionX(), bot->GetPositionY()) &&
            clearOfBodies(bot->GetPositionX(), bot->GetPositionY()))
        {
            out = bot->GetPosition();
            return true;
        }

        Position const found = FindNearestPositionClearOfHazards(
            bot, hazards, ULDUAR_THORIM_FROST_NOVA_STEP_SEARCH, ULDUAR_THORIM_SWEEP_STEP, ULDUAR_THORIM_SWEEP_ANGLE_STEP,
            &prefer, accept, &cache);
        if (found != Position())
        {
            out = found;
            return true;
        }
    }

    return false;
}

bool ThorimFrostNovaWalkBackHeld(PlayerbotAI* botAI, Player* bot, Unit* boss, ThorimEncounterState const& state,
                                 Position const& destination)
{
    ThorimNovaStep& held = Mine(bot).novaStep;
    if (!held.stepped || held.walkBackDone || held.landedMs != state.sifLandedMs || ThorimFrostNovaPending(bot))
        return false;

    uint8 slot = 0;
    float const walk = bot->GetExactDist2d(&destination);
    float const speed = bot->GetSpeed(MOVE_RUN);
    uint32 const walkMs =
        speed > 0.0f ? static_cast<uint32>(walk / speed * 1000.0f) : ULDUAR_THORIM_NOVA_CHAIN_HOLD_MS;
    uint32 const withinMs = std::min(walkMs + ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS, ULDUAR_THORIM_NOVA_CHAIN_HOLD_MS);
    bool const hold = RangedSlotOf(bot, slot) && !bot->HasUnitState(UNIT_STATE_ROOT) && !bot->isMoving() &&
                      walk > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE &&
                      bot->GetExactDist2d(&held.step) <= ULDUAR_THORIM_RING_ARRIVE_TOLERANCE &&
                      ThorimChainLightningLandsWithin(state, boss, withinMs) && !ThorimSpotUnderBlizzard(bot, *bot) &&
                      !ThorimCampSpotInLitCone(botAI, *bot) && ThorimCampWalkBridgesChain(bot, slot, destination) &&
                      !ThorimCampWalkBridgesChain(bot, slot, bot->GetPosition());
    if (!hold)
        held.walkBackDone = true;

    return hold;
}
}

void ScanThorimSifLanding(ThorimEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (state.sifScanMs && getMSTimeDiff(state.sifScanMs, now) < ULDUAR_THORIM_SIF_SCAN_INTERVAL_MS)
        return;

    state.sifScanMs = std::max<uint32>(now, 1);

    Creature* sif = bot->FindNearestCreature(NPC_SIF, ULDUAR_THORIM_FLOOR_RANGE);
    if (!sif || sif->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD ||
        (state.sifLandedMs &&
         state.sifSpot.GetExactDist2d(sif->GetPositionX(), sif->GetPositionY()) <= ULDUAR_THORIM_SIF_LANDING_MOVE))
        return;

    state.sifSpot = sif->GetPosition();
    state.sifLandedMs = std::max<uint32>(now, 1);
}

bool ThorimFrostNovaPending(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->sifLandedMs &&
           GetMSTimeDiffToNow(state->sifLandedMs) < ULDUAR_THORIM_FROST_NOVA_WINDOW_MS;
}

bool ThorimFrostNovaStepping(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    ThorimMine const* mine = MineOf(bot);
    return state && mine && ThorimFrostNovaPending(bot) && mine->novaStep.stepped &&
           mine->novaStep.landedMs == state->sifLandedMs;
}

bool ThorimFrostNovaStepShort(Player* bot, Position const& spot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    ThorimMine const* mine = MineOf(bot);
    if (!state || !mine || !ThorimFrostNovaStepping(bot) || bot->HasUnitState(UNIT_STATE_ROOT))
        return false;

    return mine->novaStep.step.GetExactDist2d(&spot) <= ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE &&
           state->sifSpot.GetExactDist2d(bot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS &&
           bot->GetExactDist2d(&spot) > ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE;
}

bool ThorimFrostNovaStep(PlayerbotAI* botAI, Player* bot, Unit* boss, Position& spot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    bool const due = state && boss && ThorimFrostNovaPending(bot) && !bot->HasUnitState(UNIT_STATE_ROOT) &&
                     (state->sifSpot.GetExactDist2d(bot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS ||
                      state->sifSpot.GetExactDist2d(&spot) < ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS);
    if (!due)
    {
        if (state && boss && ThorimFrostNovaWalkBackHeld(botAI, bot, boss, *state, spot))
        {
            spot = bot->GetPosition();
            return true;
        }

        return false;
    }

    ThorimNovaStep& held = Mine(bot).novaStep;
    if (held.landedMs != state->sifLandedMs)
    {
        held = ThorimNovaStep();
        held.landedMs = state->sifLandedMs;
    }

    bool const stale = held.stepped && (ThorimSpotUnderBlizzard(bot, held.step) ||
                                        ThorimCampSpotInLitCone(botAI, held.step));
    if ((!held.stepped || stale) &&
        (!held.soughtMs || GetMSTimeDiffToNow(held.soughtMs) >= ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
    {
        held.soughtMs = std::max<uint32>(getMSTime(), 1);
        held.stepped = ThorimFrostNovaClearSpot(botAI, bot, boss, *state, spot, held.step);
    }

    if (!held.stepped)
        return false;

    spot = held.step;
    return true;
}

void ThorimTickFrostNovaCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!state.sifLandedMs || !ThorimPhase2Active(botAI))
        return;

    uint32 const sinceMs = GetMSTimeDiffToNow(state.sifLandedMs);
    if (sinceMs >= ULDUAR_THORIM_FROST_NOVA_ROOT_MS)
        return;

    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!memberAI || !MemberCounts(member, bot->GetInstanceId()) ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || member->HasUnitState(UNIT_STATE_ROOT))
            continue;

        float const away = state.sifSpot.GetExactDist2d(member);
        float const speed = member->GetSpeed(MOVE_RUN);
        if (away >= ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS || speed <= 0.0f)
            continue;

        Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !member->IsMovementPreventedByCasting())
            continue;

        ThorimMine& mine = state.mine[member->GetGUID()];
        if (mine.novaBreakLandedMs == state.sifLandedMs ||
            ResolveThorimPhase2Role(memberAI, member) != ThorimPhase2Role::Ranged)
            continue;

        int32 const walkMs = static_cast<int32>((ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS - away) / speed * 1000.0f);
        int32 const slackMs = static_cast<int32>(ULDUAR_THORIM_FROST_NOVA_ROOT_MS) - static_cast<int32>(sinceMs) -
                              walkMs - static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS);
        if (cast->GetCastTimeRemaining() <= std::max(slackMs, static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS)))
            continue;

        mine.novaBreakLandedMs = state.sifLandedMs;
        memberAI->RequestSpellInterrupt();
    }
}
}
