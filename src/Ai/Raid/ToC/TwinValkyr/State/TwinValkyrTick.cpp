/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrState.h"

#include <algorithm>
#include <vector>

#include "Creature.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCEncounterGate.h"
#include "ToCSharedHelpers.h"
#include "TwinValkyrCamp.h"
#include "TwinValkyrCover.h"
#include "TwinValkyrLust.h"
#include "TwinValkyrSoak.h"
#include "TwinValkyrStateWrite.h"
#include "TwinValkyrTanks.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_ARENA_SCAN_RADIUS = 100.0f;
constexpr float TWIN_FETCH_CLOSING = 1.0f;
constexpr float TWIN_AT_SPOT = 12.0f;
constexpr uint8 TWIN_LUST_SPECIALS = 3;
constexpr uint32 TWIN_NORMAL_LUST_MS = 20000;

std::vector<uint32> const TWIN_ARENA_ENTRIES = {NPC_CONCENTRATED_LIGHT, NPC_CONCENTRATED_DARK,
                                                static_cast<uint32>(ToCNpcs::NPC_LIGHT_ESSENCE),
                                                static_cast<uint32>(ToCNpcs::NPC_DARK_ESSENCE)};

Creature* AliveTwin(Map* map, InstanceScript* instance, uint32 type)
{
    ObjectGuid const guid = instance->GetGuidData(type);
    if (guid.IsEmpty())
        return nullptr;

    Creature* twin = map->GetCreature(guid);
    return twin && twin->IsAlive() ? twin : nullptr;
}

ObjectGuid GuidOf(Creature* creature) { return creature ? creature->GetGUID() : ObjectGuid::Empty; }

void ScanArena(Creature* twin, TwinValkyrState& state)
{
    state.orbs.clear();
    state.portals.clear();

    static ToCEntrySet const arenaSet(TWIN_ARENA_ENTRIES);
    std::vector<Creature*> creatures;
    GetCreatureListWithEntriesInGrid(twin, creatures, arenaSet, TWIN_ARENA_SCAN_RADIUS);
    for (Creature* creature : creatures)
    {
        if (!creature->IsAlive())
            continue;

        uint32 const entry = creature->GetEntry();
        if (entry == static_cast<uint32>(ToCNpcs::NPC_LIGHT_ESSENCE) ||
            entry == static_cast<uint32>(ToCNpcs::NPC_DARK_ESSENCE))
        {
            TwinColour const colour =
                entry == static_cast<uint32>(ToCNpcs::NPC_LIGHT_ESSENCE) ? TwinColour::Light : TwinColour::Dark;
            state.portals.push_back({creature->GetGUID(), colour, creature->GetPosition()});
            continue;
        }

        TwinOrb orb;
        orb.guid = creature->GetGUID();
        orb.colour = entry == NPC_CONCENTRATED_LIGHT ? TwinColour::Light : TwinColour::Dark;
        orb.position = creature->GetPosition();

        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        orb.destination = creature->GetMotionMaster()->GetDestination(x, y, z) ? Position(x, y, z) : orb.position;
        orb.speed = creature->movespline->Finalized() ? 0.0f : creature->movespline->Velocity();

        state.orbs.push_back(orb);
    }
}

void TrackApproach(TwinApproach& approach, Creature* twin, Position const& spot, uint32 now)
{
    if (!twin)
    {
        approach = TwinApproach();
        return;
    }

    float const distance = twin->GetExactDist2d(spot);
    if (!approach.valid || distance < approach.mark - TWIN_FETCH_CLOSING)
    {
        approach.valid = true;
        approach.mark = distance;
        approach.sinceMs = now;
        return;
    }

    approach.mark = std::max(approach.mark, distance);
}

bool AtSpot(TwinValkyrState const& state, Creature* twin)
{
    Unit* victim = twin ? twin->GetVictim() : nullptr;
    if (!victim || std::find(state.tanks.begin(), state.tanks.end(), victim->GetGUID()) == state.tanks.end())
        return false;

    Position const spot = CampTankSpot(state.pull.camp, TwinColourOf(twin), state.tanks.size());
    return state.pull.camp != TwinCamp::Staging && twin->GetExactDist2d(spot) <= TWIN_AT_SPOT;
}

uint8 SpecialRunning(TwinValkyrState const& state)
{
    switch (state.vortex)
    {
        case TwinColour::Light:
            return TWIN_SPECIAL_LIGHT_VORTEX;
        case TwinColour::Dark:
            return TWIN_SPECIAL_DARK_VORTEX;
        default:
            break;
    }

    ObjectGuid const pact = !state.pactTwin.IsEmpty() ? state.pactTwin : state.shieldedTwin;
    if (pact.IsEmpty())
        return 0;

    return pact == state.fjola ? TWIN_SPECIAL_LIGHT_PACT : TWIN_SPECIAL_DARK_PACT;
}

uint8 VortexKindOf(TwinColour colour)
{
    return colour == TwinColour::Light ? TWIN_SPECIAL_LIGHT_VORTEX : TWIN_SPECIAL_DARK_VORTEX;
}

void StartSpecial(TwinPull& pull, uint8 kind, bool heroic, Player* bot)
{
    if ((pull.cycle & kind) || pull.cycle == TWIN_SPECIAL_ALL)
        pull.cycle = 0;

    pull.cycle |= kind;
    if (pull.specials < TWIN_LUST_SPECIALS)
        ++pull.specials;

    if (kind == TWIN_SPECIAL_LIGHT_VORTEX || kind == TWIN_SPECIAL_DARK_VORTEX)
    {
        pull.raid = kind == TWIN_SPECIAL_LIGHT_VORTEX ? TwinColour::Light : TwinColour::Dark;
        return;
    }

    TwinColour const shielded = kind == TWIN_SPECIAL_LIGHT_PACT ? TwinColour::Light : TwinColour::Dark;
    if (shielded != pull.raid)
        return;

    if ((pull.cycle & VortexKindOf(pull.raid)) || (heroic && !TwinValkyrLustAtHand(bot)))
        pull.raid = OtherColour(pull.raid);
    else
        pull.bruteShield = true;
}

bool LustWindowReached(TwinValkyrState const& state, Creature* fjola, Creature* eydis, bool heroic, uint32 now)
{
    if (heroic)
        return state.pull.bruteShield || state.pull.specials >= TWIN_LUST_SPECIALS;

    return getMSTimeDiff(state.pull.startMs, now) >= TWIN_NORMAL_LUST_MS ||
           (AtSpot(state, fjola) && AtSpot(state, eydis));
}

void UpdatePull(TwinValkyrState& state, Creature* fjola, Creature* eydis, Player* bot, Map* map, uint32 now)
{
    TwinPull& pull = state.pull;
    if (!(fjola && fjola->IsInCombat()) && !(eydis && eydis->IsInCombat()))
    {
        pull = TwinPull();
        return;
    }

    if (!pull.engaged)
    {
        pull.engaged = true;
        pull.startMs = now;
    }

    uint8 const special = SpecialRunning(state);
    if (special && special != pull.special)
        StartSpecial(pull, special, map->IsHeroic(), bot);

    pull.special = special;
    if (!special)
        pull.camp = CampFor(pull.raid);

    TrackApproach(pull.approach[0], fjola, CampTankSpot(pull.camp, TwinColour::Light, state.tanks.size()), now);
    TrackApproach(pull.approach[1], eydis, CampTankSpot(pull.camp, TwinColour::Dark, state.tanks.size()), now);

    if (!pull.lustOpen && LustWindowReached(state, fjola, eydis, map->IsHeroic(), now))
    {
        pull.lustOpen = true;
        pull.lustOpenMs = now;
    }
}
}

void TickTwinValkyr(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return;

    TwinValkyrState& state = twinStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;

    Creature* fjola = AliveTwin(map, instance, TOC_DATA_FJOLA);
    Creature* eydis = AliveTwin(map, instance, TOC_DATA_EYDIS);
    state.fjola = GuidOf(fjola);
    state.eydis = GuidOf(eydis);

    bool const lightVortex =
        fjola && fjola->FindCurrentSpellBySpellId(sSpellMgr->GetSpellIdForDifficulty(SPELL_LIGHT_VORTEX, fjola));
    bool const darkVortex =
        eydis && eydis->FindCurrentSpellBySpellId(sSpellMgr->GetSpellIdForDifficulty(SPELL_DARK_VORTEX, eydis));
    state.vortex = lightVortex ? TwinColour::Light : darkVortex ? TwinColour::Dark : TwinColour::None;

    bool const lightPact =
        fjola && fjola->FindCurrentSpellBySpellId(sSpellMgr->GetSpellIdForDifficulty(SPELL_LIGHT_TWIN_PACT, fjola));
    bool const darkPact =
        eydis && eydis->FindCurrentSpellBySpellId(sSpellMgr->GetSpellIdForDifficulty(SPELL_DARK_TWIN_PACT, eydis));
    state.pactTwin = lightPact ? GuidOf(fjola) : darkPact ? GuidOf(eydis) : ObjectGuid::Empty;

    bool const lightShield = fjola && fjola->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_LIGHT_SHIELD, fjola));
    bool const darkShield = eydis && eydis->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_DARK_SHIELD, eydis));
    state.shieldedTwin = lightShield ? GuidOf(fjola) : darkShield ? GuidOf(eydis) : ObjectGuid::Empty;

    if (fjola || eydis)
    {
        ScanArena(fjola ? fjola : eydis, state);
    }
    else
    {
        state.orbs.clear();
        state.portals.clear();
    }

    Group* group = bot->GetGroup();
    state.tankGroup = group ? group->GetGUID() : ObjectGuid::Empty;
    state.tanks = group ? ResolveTwinTanks(group) : std::vector<ObjectGuid>();

    UpdatePull(state, fjola, eydis, bot, map, now);
    if (fjola || eydis)
    {
        DealStands(state, bot, now);
    }
    else
    {
        state.standDealValid = false;
        state.stands.clear();
        state.soakers.clear();
    }

    PlanSoaks(state, bot);
    UpdateOrbCover(state, bot);
}
}
