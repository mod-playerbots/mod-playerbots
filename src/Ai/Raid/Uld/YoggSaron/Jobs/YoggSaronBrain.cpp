/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronBrain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronBrainPace.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

namespace UldYoggSaron
{
namespace
{

bool YoggSaronLeaveBrainLevelNow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Creature const* brain = YoggSaronNearestCreature(botAI, NPC_BRAIN);
    if (!brain || !brain->IsAlive())
        return false;

    bool leave = false;

    if (brain->HasUnitState(UNIT_STATE_CASTING))
    {
        Spell* induceMadness = brain->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (induceMadness && induceMadness->m_spellInfo->Id == SPELL_INDUCE_MADNESS)
        {
            uint32 const castingTimeLeft = induceMadness->GetCastTimeRemaining();
            uint32 const now = getMSTime();

            bool const latched = YoggSaronLeavingBrainLevel(bot);

            bool const inBrainRoom = YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN;

            uint32 lead = ULDUAR_YOGG_SARON_EXIT_LEAD_FLOOR_MS;
            GameObject* portal =
                latched || !inBrainRoom
                    ? nullptr
                    : bot->FindNearestGameObject(GO_FLEE_TO_THE_SURFACE_PORTAL, ULDUAR_YOGG_SARON_SEARCH_RANGE);
            if (portal)
                lead = std::max(lead, static_cast<uint32>(bot->GetDistance2d(portal) / baseMoveSpeed[MOVE_RUN] *
                                                          ULDUAR_YOGG_SARON_EXIT_LEAD_SAFETY * IN_MILLISECONDS));

            Mine(bot).exitLeadMs = lead;

            if (latched || (inBrainRoom && castingTimeLeft < lead))
            {
                leave = true;
                Mine(bot).leavingUntilMs = now + castingTimeLeft;
            }
        }
    }
    else if (brain->GetHealth() < brain->GetMaxHealth() * ULDUAR_YOGG_SARON_BRAIN_PHASE_3_SHARE)
    {
        leave = true;
    }

    return leave;
}

}

bool YoggSaronShouldLeaveBrainLevel(PlayerbotAI* botAI)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (reads && reads->leaveBrainLevelRead)
        return reads->leaveBrainLevel;

    bool const leave = YoggSaronLeaveBrainLevelNow(botAI);

    if (reads)
    {
        reads->leaveBrainLevelRead = true;
        reads->leaveBrainLevel = leave;
    }

    return leave;
}

bool YoggSaronLeavingBrainLevel(Player* bot)
{
    YoggSaronMine const* mine = MineOf(bot);

    // Signed on purpose: getMSTimeDiff would read an end still ahead as a timer wrap.
    return mine && mine->leavingUntilMs && static_cast<int32>(*mine->leavingUntilMs - getMSTime()) > 0;
}

Position YoggSaronBrainSpot(Player* bot)
{
    if (PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot))
        return ULDUAR_YOGG_SARON_BRAIN_MELEE_SPOT;

    YoggSaronRoom room = YOGG_SARON_ROOM_NONE;
    YoggSaronRoom const here = YoggSaronRoomOf(bot);
    if (here == YOGG_SARON_ROOM_STORMWIND || here == YOGG_SARON_ROOM_ICECROWN || here == YOGG_SARON_ROOM_CHAMBER)
        room = Mine(bot).lastIllusionRoom = here;
    else if (YoggSaronMine const* mine = MineOf(bot))
        room = mine->lastIllusionRoom;

    uint8 index = 0;
    Position const* spot = nullptr;
    switch (room)
    {
        case YOGG_SARON_ROOM_STORMWIND:
            index = 0;
            spot = &ULDUAR_YOGG_SARON_BRAIN_WEST_SPOT;
            break;
        case YOGG_SARON_ROOM_ICECROWN:
            index = 1;
            spot = &ULDUAR_YOGG_SARON_BRAIN_SOUTH_SPOT;
            break;
        case YOGG_SARON_ROOM_CHAMBER:
            index = 2;
            spot = &ULDUAR_YOGG_SARON_BRAIN_NORTH_SPOT;
            break;
        default:
            break;
    }

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!spot || !state || state->brainSpotSight[index] != 1)
        spot = &ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE;

    return *spot;
}

void ScanYoggSaronBrainSpotSight(YoggSaronEncounterState& state, Player* bot)
{
    if (std::all_of(state.brainSpotSight.begin(), state.brainSpotSight.end(), [](int8 sight) { return sight >= 0; }))
        return;

    Creature* brain = YoggSaronFindNearestCreature(bot, NPC_BRAIN);
    if (!brain)
        return;

    Position const* spots[] = {&ULDUAR_YOGG_SARON_BRAIN_WEST_SPOT, &ULDUAR_YOGG_SARON_BRAIN_SOUTH_SPOT,
                               &ULDUAR_YOGG_SARON_BRAIN_NORTH_SPOT};
    for (uint8 index = 0; index < std::size(spots); ++index)
    {
        Position const* spot = spots[index];
        if (state.brainSpotSight[index] >= 0)
            continue;

        Position const eye(spot->GetPositionX(), spot->GetPositionY(),
                           spot->GetPositionZ() + bot->GetCollisionHeight());
        Position const hit = brain->GetHitSpherePointFor(eye);
        state.brainSpotSight[index] =
            brain->GetMap()->isInLineOfSight(eye.GetPositionX(), eye.GetPositionY(), eye.GetPositionZ(),
                                             hit.GetPositionX(), hit.GetPositionY(), hit.GetPositionZ(),
                                             brain->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                             VMAP::ModelIgnoreFlags::Nothing)
                ? 1
                : 0;
    }
}

bool YoggSaronBrainHoldInForce(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    uint32 const now = getMSTime();
    for (auto const& [guid, hold] : state->brainHold)
        if ((hold.mode == YoggSaronEncounterState::BRAIN_HOLD_FULL ||
             hold.mode == YoggSaronEncounterState::BRAIN_HOLD_DOTS) &&
            getMSTimeDiff(hold.seenMs, now) < ULDUAR_YOGG_SARON_BRAIN_HOLD_SEEN_MS)
            return true;

    return false;
}

uint32 YoggSaronInduceMadnessLeftMs(PlayerbotAI* botAI)
{
    Creature* brain = YoggSaronNearestCreature(botAI, NPC_BRAIN);
    if (!brain || !brain->IsAlive() || !brain->HasUnitState(UNIT_STATE_CASTING))
        return 0;

    Spell* induceMadness = brain->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!induceMadness || induceMadness->m_spellInfo->Id != SPELL_INDUCE_MADNESS)
        return 0;

    return static_cast<uint32>(std::max(1, induceMadness->GetCastTimeRemaining()));
}

uint32 YoggSaronExitLeadMs(Player* bot)
{
    YoggSaronMine const* mine = MineOf(bot);
    return mine && mine->exitLeadMs ? *mine->exitLeadMs : ULDUAR_YOGG_SARON_EXIT_LEAD_FLOOR_MS;
}

bool YoggSaronInduceMadnessWithin(PlayerbotAI* botAI, uint32 ms)
{
    uint32 const left = YoggSaronInduceMadnessLeftMs(botAI);
    return left && left <= ms;
}

namespace
{
bool YoggSaronExitHoldLive(Player* bot)
{
    return bot->GetMapId() == ULDUAR_MAP_ID && YoggSaronOnBrainLevel(bot) &&
           (YoggSaronLeavingBrainLevel(bot) || YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_BRAIN);
}

bool YoggSaronExitOutlasted(PlayerbotAI* botAI, uint32 busyMs)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronLeavingBrainLevel(bot))
        return true;

    uint32 const left = YoggSaronInduceMadnessLeftMs(botAI);
    return left && busyMs + YoggSaronExitLeadMs(bot) > left;
}
}

bool YoggSaronExitHoldsCast(PlayerbotAI* botAI, std::string const& spell)
{
    if (!YoggSaronExitHoldLive(botAI->GetBot()))
        return false;

    SpellInfo const* spellInfo =
        sSpellMgr->GetSpellInfo(botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get());
    if (!spellInfo)
        return false;

    int32 busyMs = spellInfo->CalcCastTime();
    if (spellInfo->IsChanneled() || spellInfo->HasAura(SPELL_AURA_ALLOW_ONLY_ABILITY))
        busyMs = std::max({busyMs, spellInfo->GetMaxDuration(), 1});

    return busyMs > 0 && YoggSaronExitOutlasted(botAI, static_cast<uint32>(busyMs));
}

bool YoggSaronExitPoisonHeld(PlayerbotAI* botAI)
{
    return YoggSaronExitHoldLive(botAI->GetBot()) && YoggSaronExitOutlasted(botAI, ULDUAR_YOGG_SARON_POISON_CAST_MS);
}

namespace
{
bool YoggSaronPlatformTentacleAlive(PlayerbotAI* botAI)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (reads && reads->platformTentacleRead)
        return reads->platformTentacleAlive;

    bool alive = false;
    if (Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON))
    {
        std::list<Creature*> tentacles;
        yogg->GetCreatureListWithEntryInGrid(tentacles,
                                             {NPC_CRUSHER_TENTACLE, NPC_CORRUPTOR_TENTACLE, NPC_CONSTRICTOR_TENTACLE},
                                             ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS);
        alive = std::any_of(tentacles.begin(), tentacles.end(), [](Creature* tentacle) { return tentacle->IsAlive(); });
    }

    if (reads)
    {
        reads->platformTentacleRead = true;
        reads->platformTentacleAlive = alive;
    }

    return alive;
}
}

namespace
{
float YoggSaronBrainPctPerMs(YoggSaronEncounterState::BrainPace& pace, float health, uint32 castEndMs, uint32 now)
{
    if ((castEndMs > pace.castEndMs ? castEndMs - pace.castEndMs : pace.castEndMs - castEndMs) >= IN_MILLISECONDS)
        pace = {castEndMs, 0, 0, health, health};

    if (health < pace.lastPct && health > ULDUAR_YOGG_SARON_BRAIN_HOLD_PCT)
    {
        if (!pace.startMs)
            pace.startMs = now;

        pace.lastMs = now;
        pace.lastPct = health;
    }

    return YoggSaronBrainPace::PctPerMs(pace.startPct - pace.lastPct, pace.lastMs - pace.startMs);
}
}

void YoggSaronTickBrainHold(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ObjectGuid const guid = bot->GetGUID();

    if (!bot->IsAlive() || PlayerbotAI::IsHeal(bot) || YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_BRAIN)
    {
        state.brainHold.erase(guid);
        return;
    }

    Creature* brain = YoggSaronNearestCreature(botAI, NPC_BRAIN);
    Spell* induceMadness = brain && brain->IsAlive() ? brain->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!induceMadness || induceMadness->m_spellInfo->Id != SPELL_INDUCE_MADNESS)
    {
        state.brainHold.erase(guid);
        return;
    }

    uint32 const now = getMSTime();
    uint32 const left = static_cast<uint32>(std::max(0, induceMadness->GetCastTimeRemaining()));
    uint32 const castEndMs = now + left;

    YoggSaronEncounterState::BrainHold& hold = state.brainHold[guid];
    hold.seenMs = now;

    bool const finishing = hold.mode == YoggSaronEncounterState::BRAIN_HOLD_FINISH &&
                           (castEndMs > hold.finishCastEndMs ? castEndMs - hold.finishCastEndMs
                                                             : hold.finishCastEndMs - castEndMs) < IN_MILLISECONDS;
    if (finishing)
        return;

    float const health = brain->GetHealthPct();
    float const pace = YoggSaronBrainPctPerMs(state.brainPace, health, castEndMs, now);
    YoggSaronEncounterState::BrainHoldMode mode = YoggSaronEncounterState::BRAIN_HOLD_NONE;
    if (health > ULDUAR_YOGG_SARON_BRAIN_DOT_STOP_PCT)
        mode = YoggSaronEncounterState::BRAIN_HOLD_NONE;
    else if (!YoggSaronPlatformTentacleAlive(botAI))
        mode = YoggSaronEncounterState::BRAIN_HOLD_FINISH;
    else if (YoggSaronBrainPace::FinishDue(health, pace, left, ULDUAR_YOGG_SARON_BRAIN_FINISH_LEAD_MS,
                                           ULDUAR_YOGG_SARON_BRAIN_RESUME_MS))
        mode = YoggSaronEncounterState::BRAIN_HOLD_FINISH;
    else if (health <= ULDUAR_YOGG_SARON_BRAIN_HOLD_PCT)
        mode = YoggSaronEncounterState::BRAIN_HOLD_FULL;
    else
        mode = YoggSaronEncounterState::BRAIN_HOLD_DOTS;

    hold.mode = mode;
    if (mode == YoggSaronEncounterState::BRAIN_HOLD_FINISH)
        hold.finishCastEndMs = castEndMs;
}

bool YoggSaronBrainHeld(PlayerbotAI* botAI)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(botAI->GetBot());
    if (!state)
        return false;

    auto const it = state->brainHold.find(botAI->GetBot()->GetGUID());

    return it != state->brainHold.end() && it->second.mode == YoggSaronEncounterState::BRAIN_HOLD_FULL;
}

bool YoggSaronBrainDotHeld(PlayerbotAI* botAI)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(botAI->GetBot());
    if (!state)
        return false;

    auto const it = state->brainHold.find(botAI->GetBot()->GetGUID());

    return it != state->brainHold.end() && (it->second.mode == YoggSaronEncounterState::BRAIN_HOLD_FULL ||
                                            it->second.mode == YoggSaronEncounterState::BRAIN_HOLD_DOTS);
}
}
