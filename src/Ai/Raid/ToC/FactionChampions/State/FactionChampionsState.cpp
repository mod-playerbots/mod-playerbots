/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsState.h"

#include "FactionChampionsChain.h"
#include "FactionChampionsStateWrite.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCEncounterGate.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 CHAMPIONS_STALE_MS = 1000;
constexpr uint32 CHAIN_STALE_MS = 1000;

uint32 ToCInstanceId(Player* bot)
{
    Map* map = bot ? bot->FindMap() : nullptr;
    return map && map->GetId() == TRIAL_OF_THE_CRUSADER_MAP_ID ? bot->GetInstanceId() : 0;
}

bool AtChampionsStage(Player* bot)
{
    if (!bot || !bot->GetInstanceId() || bot->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID)
        return false;

    InstanceScript* instance = bot->GetInstanceScript();
    return instance &&
           ToCEncounterOfStage(instance->GetData(TOC_DATA_INSTANCE_PROGRESS)) == ToCEncounter::FactionChampions;
}
}

RaidInstanceState<FactionChampionsState> championStates;

RaidInstanceState<GripChainState> chainStates;

FactionChampionsState* StateFor(Player* bot)
{
    uint32 const instanceId = ToCInstanceId(bot);
    return instanceId ? &championStates.For(instanceId) : nullptr;
}

GripChainState* ChainFor(Player* bot)
{
    return AtChampionsStage(bot) ? &chainStates.For(bot->GetInstanceId()) : nullptr;
}

FactionChampionsState const* ChampionsOf(Player* bot)
{
    uint32 const instanceId = ToCInstanceId(bot);
    FactionChampionsState const* state = instanceId ? championStates.Find(instanceId) : nullptr;
    if (!state || !state->memoValid || !state->live || getMSTimeDiff(state->memoMs, getMSTime()) > CHAMPIONS_STALE_MS)
        return nullptr;

    return state;
}

GripChainState const* ChainOf(Player* bot)
{
    GripChainState const* chain = AtChampionsStage(bot) ? chainStates.Find(bot->GetInstanceId()) : nullptr;
    if (!chain || !chain->ticked || getMSTimeDiff(chain->tickMs, getMSTime()) > CHAIN_STALE_MS)
        return nullptr;

    return chain;
}

bool FactionChampionsRequestChain(PlayerbotAI* botAI, Player* requester)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Unit* target = requester ? requester->GetSelectedUnit() : nullptr;
    if (!bot || bot->getClass() != CLASS_DEATH_KNIGHT || !bot->HasSpell(SPELL_DEATH_GRIP) || !target ||
        !target->IsCreature() || !target->IsAlive() || !IsFactionChampion(target->GetEntry()))
        return false;

    GripChainState* chain = ChainFor(bot);
    if (!chain || chain->target == target->GetGUID())
        return false;

    StartChain(bot, *chain, target);
    return true;
}

void FactionChampionsTrackChainGrip(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    // not OpenChain: its advance would read the cooldown this grip just started and skip the link
    GripChainState* chain = bot ? ChainFor(bot) : nullptr;
    if (!target || !target->IsAlive() || !chain || chain->target != target->GetGUID())
        return;

    uint64 const self = bot->GetGUID().GetRawValue();
    if (!FactionChampionsGripChain::Pending(chain->turns, self))
        return;

    uint32 const now = getMSTime();
    chain->lastTarget = target->GetGUID();
    chain->lastLinkMs = now;
    FactionChampionsGripChain::TrackGrip(chain->turns, self, now);
    if (FactionChampionsGripChain::Closed(chain->turns))
        CloseChain(*chain);
}
}
