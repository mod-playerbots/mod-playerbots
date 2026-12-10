/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsState.h"

#include <list>

#include "Creature.h"
#include "InstanceScript.h"
#include "JormungarsCommon.h"
#include "Map.h"
#include "NorthrendBeastsStateWrite.h"
#include "NorthrendBeastsTanks.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float ICEHOWL_SEARCH_RADIUS = 200.0f;
constexpr uint32 ICEHOWL_SEARCH_INTERVAL_MS = 1000;

constexpr float MELEE_ACIDMAW_MARGIN = 5.0f;

ObjectGuid GuidOf(Creature const* creature) { return creature ? creature->GetGUID() : ObjectGuid::Empty; }

void RefreshIcehowl(Player* bot, Map* map, BeastsState& state, uint32 now)
{
    ObjectGuid& guid = state.beasts[Index(NorthrendBeast::Icehowl)];
    if (Resolve(map, guid))
        return;

    if (state.icehowlSearched && getMSTimeDiff(state.icehowlSearchMs, now) < ICEHOWL_SEARCH_INTERVAL_MS)
        return;

    state.icehowlSearched = true;
    state.icehowlSearchMs = now;
    guid = ObjectGuid::Empty;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, static_cast<uint32>(ToCNpcs::NPC_ICEHOWL), ICEHOWL_SEARCH_RADIUS);
    for (Creature* creature : found)
    {
        if (creature->IsAlive())
        {
            guid = creature->GetGUID();
            return;
        }
    }
}

void SplitWorms(Creature* acidmaw, Creature* dreadscale, Creature*& mobile, Creature*& stationary)
{
    if (acidmaw && dreadscale)
    {
        bool const dreadscaleMobile = IsWormMobile(dreadscale) && !IsWormMobile(acidmaw);
        mobile = dreadscaleMobile ? dreadscale : acidmaw;
        stationary = dreadscaleMobile ? acidmaw : dreadscale;
        return;
    }

    mobile = acidmaw ? acidmaw : dreadscale;
    stationary = nullptr;
}
}

void TickNorthrendBeasts(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return;

    BeastsState& state = beastsStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;

    state.beasts[Index(NorthrendBeast::Gormok)] = instance->GetGuidData(TOC_DATA_GORMOK);
    state.beasts[Index(NorthrendBeast::Acidmaw)] = instance->GetGuidData(TOC_DATA_ACIDMAW);
    state.beasts[Index(NorthrendBeast::Dreadscale)] = instance->GetGuidData(TOC_DATA_DREADSCALE);
    RefreshIcehowl(bot, map, state, now);

    Creature* gormok = ResolveEngaged(map, state.beasts[Index(NorthrendBeast::Gormok)]);
    Creature* acidmaw = ResolveEngaged(map, state.beasts[Index(NorthrendBeast::Acidmaw)]);
    Creature* dreadscale = ResolveEngaged(map, state.beasts[Index(NorthrendBeast::Dreadscale)]);
    Creature* icehowl = ResolveEngaged(map, state.beasts[Index(NorthrendBeast::Icehowl)]);

    uint32 mask = 0;
    if (gormok)
        mask |= BEASTS_STAGE_GORMOK;
    if (acidmaw || dreadscale)
        mask |= BEASTS_STAGE_WORMS;
    if (icehowl)
        mask |= BEASTS_STAGE_ICEHOWL;
    state.stage = mask;

    if (!acidmaw || !dreadscale)
        state.meleeOnAcidmaw = false;
    else
    {
        float const gap = dreadscale->GetHealthPct() - acidmaw->GetHealthPct();
        if (gap <= -MELEE_ACIDMAW_MARGIN)
            state.meleeOnAcidmaw = true;
        else if (gap >= MELEE_ACIDMAW_MARGIN)
            state.meleeOnAcidmaw = false;
    }

    Creature* mobile = nullptr;
    Creature* stationary = nullptr;
    SplitWorms(acidmaw, dreadscale, mobile, stationary);

    std::array<Creature*, DUTY_COUNT> dutyCreature{};
    dutyCreature[Index(BeastsTankDuty::Gormok)] = gormok;
    dutyCreature[Index(BeastsTankDuty::GormokSwap)] = gormok;
    dutyCreature[Index(BeastsTankDuty::Icehowl)] = icehowl;
    dutyCreature[Index(BeastsTankDuty::WormMobile)] = mobile;
    dutyCreature[Index(BeastsTankDuty::WormStationary)] = stationary;

    for (size_t duty = 0; duty < DUTY_COUNT; ++duty)
        state.dutyBeast[duty] = GuidOf(dutyCreature[duty]);

    Deal(bot, state, dutyCreature);
}
}
