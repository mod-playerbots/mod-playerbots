/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimTargets.h"
#include "AttackersValue.h"
#include "Creature.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "ThorimBalcony.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include <algorithm>
#include <array>

namespace UldThorim
{
namespace
{
enum class Tier : uint8
{
    None,
    Acolyte,
    Evoker,
    Champion,
    Warbringer,
    Commoner,
    Guard,
    Trash,
    Colossus,
    RuneGiant
};

Position const ADDS_CENTRE(2155.0f, -329.0f, 419.0f);
constexpr float ADDS_RADIUS = 150.0f;

std::vector<uint32> const ADDS = {NPC_DARK_RUNE_ACOLYTE_I,
                                  NPC_DARK_RUNE_ACOLYTE_G,
                                  NPC_DARK_RUNE_EVOKER,
                                  NPC_DARK_RUNE_CHAMPION,
                                  NPC_DARK_RUNE_WARBRINGER,
                                  NPC_DARK_RUNE_COMMONER,
                                  NPC_IRON_RING_GUARD,
                                  NPC_IRON_HONOR_GUARD,
                                  NPC_RUNIC_COLOSSUS,
                                  NPC_ANCIENT_RUNE_GIANT,
                                  NPC_JORMUNGAR_BEHEMOT,
                                  NPC_CAPTURED_MERCENARY_SOLDIER_ALLY,
                                  NPC_CAPTURED_MERCENARY_SOLDIER_HORDE,
                                  NPC_CAPTURED_MERCENARY_CAPTAIN_ALLY,
                                  NPC_CAPTURED_MERCENARY_CAPTAIN_HORDE};
std::vector<uint32> const BLIZZARDS = {NPC_SIF_BLIZZARD};

std::vector<uint32> AddsAndBlizzards()
{
    std::vector<uint32> entries = ADDS;
    entries.insert(entries.end(), BLIZZARDS.begin(), BLIZZARDS.end());
    return entries;
}

RaidCreatureList inRoom(ADDS_CENTRE, ADDS_RADIUS, AddsAndBlizzards());

constexpr std::array GAUNTLET_TIERS = {Tier::Acolyte, Tier::Guard, Tier::Trash};
constexpr std::array MELEE_TIERS = {Tier::Acolyte, Tier::Champion, Tier::Warbringer,
                                    Tier::Evoker,  Tier::Commoner, Tier::Trash};
constexpr std::array RANGED_TIERS = {Tier::Acolyte,    Tier::Evoker,   Tier::Champion,
                                     Tier::Warbringer, Tier::Commoner, Tier::Trash};

Tier TierOf(Unit const* mob)
{
    switch (mob->GetEntry())
    {
        case NPC_DARK_RUNE_ACOLYTE_I:
        case NPC_DARK_RUNE_ACOLYTE_G:
            return Tier::Acolyte;
        case NPC_DARK_RUNE_EVOKER:
            return Tier::Evoker;
        case NPC_DARK_RUNE_CHAMPION:
            return Tier::Champion;
        case NPC_DARK_RUNE_WARBRINGER:
            return Tier::Warbringer;
        case NPC_DARK_RUNE_COMMONER:
            return Tier::Commoner;
        case NPC_IRON_RING_GUARD:
        case NPC_IRON_HONOR_GUARD:
            return Tier::Guard;
        case NPC_RUNIC_COLOSSUS:
            return Tier::Colossus;
        case NPC_ANCIENT_RUNE_GIANT:
            return Tier::RuneGiant;
        default:
            return IsThorimStartPackMob(mob) ? Tier::Trash : Tier::None;
    }
}

std::vector<Unit*> AddsNear(Player* bot)
{
    std::vector<Unit*> mobs;
    for (Creature* add : inRoom.All(bot, ADDS))
        if (bot->GetDistance(add) <= ULDUAR_THORIM_DPS_TARGET_RANGE)
            mobs.push_back(add);

    return mobs;
}

bool Attackable(Player* bot, Unit* mob) { return mob->IsHostileTo(bot) && AttackersValue::IsPossibleTarget(mob, bot); }

template <class Fits>
Unit* PickAmong(Player* bot, std::vector<Unit*> const& mobs, Unit* current, Position const& pivot, Fits const& fits)
{
    bool const held = std::ranges::find(mobs, current) != mobs.end() && fits(current) && Attackable(bot, current);
    Unit* picked = held ? current : nullptr;
    for (Unit* mob : mobs)
        if (mob != current && fits(mob) &&
            (!picked || mob->GetExactDist2d(pivot) + ULDUAR_THORIM_TARGET_SWITCH_MARGIN <
                            picked->GetExactDist2d(pivot)) &&
            Attackable(bot, mob))
            picked = mob;

    return picked;
}

bool PackLeftToOthers(Player* bot, Unit const* mob)
{
    return !mob->IsInCombat() && IsThorimCorridorMob(mob) && !ThorimMayOpenPack(bot, mob);
}

bool TargetAllowed(Player* bot, Unit* target)
{
    if (!target->IsAlive())
        return false;

    Unit* boss = GetThorim(bot);
    if (!boss || !ThorimAloft(boss))
        return true;

    if (target == boss)
        return ThorimBalconyHitAllowed(bot);

    return target->GetEntry() != NPC_SIF && !(PlayerbotAI::IsDps(bot) && PackLeftToOthers(bot, target));
}

Unit* GauntletPick(Player* bot, Unit* boss, Unit* current, std::vector<Unit*> const& mobs)
{
    if (Unit* colossus = ThorimGauntletColossusHeld(bot))
        return colossus;

    if (Unit* giant = ThorimGauntletGiantHeld(bot))
        return giant;

    bool const fighting = std::ranges::any_of(
        mobs, [bot](Unit* mob) { return IsThorimGauntletMob(mob) && mob->IsInCombat() && Attackable(bot, mob); });
    auto const open = [bot, fighting](Unit* mob)
    { return (!fighting || !IsThorimGauntletMob(mob) || mob->IsInCombat()) && !PackLeftToOthers(bot, mob); };

    for (Tier const tier : GAUNTLET_TIERS)
        if (Unit* pick = PickAmong(bot, mobs, current, *bot,
                                   [tier, &open](Unit* mob) { return TierOf(mob) == tier && open(mob); }))
            return pick;

    for (Unit* mob : mobs)
        if (mob->GetEntry() == NPC_RUNIC_COLOSSUS && open(mob) && Attackable(bot, mob) &&
            (mob->IsInCombat() || ThorimGauntletColossusPull(bot) == mob))
            return mob;

    for (Unit* mob : mobs)
        if (mob->GetEntry() == NPC_ANCIENT_RUNE_GIANT && open(mob) && Attackable(bot, mob))
            return mob;

    return ThorimBalconyHitAllowed(bot) ? boss : nullptr;
}

Unit* ArenaPick(Player* bot, Unit* current, std::vector<Unit*> const& mobs)
{
    bool const melee = !PartOf(bot).ranged;
    Position const& pivot = melee ? static_cast<Position const&>(*bot) : ULDUAR_THORIM_NEAR_ARENA_CENTER;
    for (bool const inReach : {true, false})
        for (Tier const tier : melee ? MELEE_TIERS : RANGED_TIERS)
        {
            auto const fits = [&](Unit* mob)
            {
                return TierOf(mob) == tier &&
                       (!inReach || bot->GetExactDist2d(mob) <= ULDUAR_THORIM_MELEE_TARGET_REACH);
            };
            if (Unit* pick = melee || !inReach ? PickAmong(bot, mobs, current, pivot, fits) : nullptr)
                return pick;
        }

    return nullptr;
}

Unit* PickTarget(Player* bot, Unit* boss, Unit* current)
{
    bool const aloft = ThorimAloft(boss);
    if (!aloft && GetThorimPhase2Role(bot) != ThorimPhase2Role::Ranged)
        return boss;

    std::vector<Unit*> mobs = AddsNear(bot);
    if (aloft && GetThorimSquad(bot) == ThorimSquad::Gauntlet)
        return GauntletPick(bot, boss, current, mobs);

    std::erase_if(mobs, [](Unit* mob) { return !ThorimInArenaBox(mob); });
    if (aloft)
        return ArenaPick(bot, current, mobs);

    Unit* evoker = PickAmong(bot, mobs, current, ULDUAR_THORIM_NEAR_ARENA_CENTER,
                             [](Unit* mob) { return mob->GetEntry() == NPC_DARK_RUNE_EVOKER; });
    return evoker ? evoker : boss;
}

Unit* DpsTarget(Player* bot, Unit* current)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    if (!boss || !boss->IsAlive() || !ThorimHostile(boss, bot))
        return nullptr;

    Unit* pick = PickTarget(bot, boss, current);
    WriteThorimState(bot).dpsTargets[bot->GetGUID()] = pick ? pick->GetGUID() : ObjectGuid::Empty;
    return pick;
}

void ClearStaleMarks(Player* bot)
{
    AiOf(bot)->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->Set({});

    Group* group = bot->GetGroup();
    ThorimEncounterState& state = WriteThorimState(bot);
    if (!group || state.marksCleared)
        return;

    state.marksCleared = true;
    for (int8 const icon : {RtiTargetValue::skullIndex, RtiTargetValue::crossIndex, RtiTargetValue::moonIndex})
        if (group->GetTargetIcon(icon))
            group->SetTargetIcon(icon, bot->GetGUID(), ObjectGuid::Empty);
}
}

std::vector<Unit*> ThorimMobsInReach(Player* bot)
{
    std::vector<Unit*> mobs = AddsNear(bot);
    std::erase_if(mobs, [bot](Unit* mob) { return !Attackable(bot, mob); });
    return mobs;
}

bool ThorimSifBlizzardNear(Player* bot)
{
    return std::ranges::any_of(inRoom.All(bot, BLIZZARDS), [bot](Creature* blizzard)
                               { return bot->IsWithinDist(blizzard, ULDUAR_THORIM_SIF_BLIZZARD_RADIUS); });
}

bool ThorimHasDpsTarget(Player* bot)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    ThorimEncounterState const* state = boss && boss->IsAlive() ? ThorimStateOf(bot) : nullptr;
    ObjectGuid const* pick = state ? Known(state->dpsTargets, bot->GetGUID()) : nullptr;
    return pick && !pick->IsEmpty();
}

bool IsThorimDpsPriorityDue(Player* bot)
{
    Unit* boss = NearThorimEncounter(bot) ? GetThorim(bot) : nullptr;
    if (!boss || !boss->IsInCombat())
        return false;

    Unit* const current = CurrentTargetOf(bot);
    bool const heals = PartOf(bot).heals;
    bool const leads = !heals && PartOf(bot).tank && !ThorimPhase2Active(bot);
    if (leads)
        for (auto const held : {&ThorimGauntletColossusPull, &ThorimGauntletColossusHeld, &ThorimGauntletGiantHeld})
            if (Unit* giant = held(bot))
                return giant != current;

    if (current && !TargetAllowed(bot, current))
        return true;

    if (heals || leads)
        return false;

    Unit* target = DpsTarget(bot, current);
    return target && target != current;
}

bool AttackDpsPick(RaidTankAction& self, Player* bot)
{
    if (!IsThorimDpsPriorityDue(bot))
        return false;

    ClearStaleMarks(bot);

    Unit* current = CurrentTargetOf(bot);
    if (current && !TargetAllowed(bot, current))
    {
        bot->AttackStop();
        bot->InterruptNonMeleeSpells(true);
        bot->SetTarget(ObjectGuid::Empty);
        bot->SetSelection(ObjectGuid());
        current = nullptr;
        AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(nullptr);
    }

    Unit* target = DpsTarget(bot, current);
    if (!target || !TargetAllowed(bot, target) ||
        (target == current && (!PlayerbotAI::IsMelee(bot) || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))))
        return false;

    return self.Attack(target);
}
}
