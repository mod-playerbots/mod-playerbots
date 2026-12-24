/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GormokTanks.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <vector>

#include "GormokState.h"
#include "Group.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "ObjectAccessor.h"
#include "PaladinHelper.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCEncounterGate.h"
#include "Unit.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr uint32 HOP_FORBEARANCE = 25771;
constexpr uint32 HOP_DEAL_MS = 3000;

bool OnMap(Player* member, Map* map)
{
    return member && member->IsInWorld() && member->IsAlive() && member->GetMap() == map;
}

bool NeedsImpaleReset(Player* member, std::vector<Unit*> const& victims)
{
    return IsBeastsTank(member) && std::find(victims.begin(), victims.end(), member) == victims.end() &&
           GetGormokImpaleStacks(member) >= GORMOK_HOP_RESET_STACKS && !member->HasAura(HOP_FORBEARANCE) &&
           !member->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL);
}

bool CanProtect(Player* paladin, Player* target)
{
    PlayerbotAI* paladinAI = GET_PLAYERBOT_AI(paladin);
    if (!paladinAI || paladin->getClass() != CLASS_PALADIN || paladin->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        paladin->IsNonMeleeSpellCast(false))
        return false;

    uint32 const spellId = paladinAI->GetAiObjectContext()->GetValue<uint32>("spell id", "hand of protection")->Get();
    return spellId && !paladin->GetSpellHistory()->HasCooldown(spellId) &&
           paladin->GetExactDist2d(target) <= GORMOK_HOP_RANGE && paladin->IsWithinLOSInMap(target) &&
           paladinAI->CanCastSpell(spellId, target);
}

uint32 CasterRank(Player* paladin, Player* target)
{
    if (paladin == target)
        return 0;

    if (PlayerbotAI::IsHeal(paladin))
        return 3;

    return IsBeastsTank(paladin) ? 2 : 1;
}
}

void RefreshImpaleReset(PlayerbotAI* botAI, Map* map, ImpaleResetState& state)
{
    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;
    Group* group = bot->GetGroup();
    if (!group || !ToCEncounterGateOpen(botAI, ToCEncounter::NorthrendBeasts))
    {
        state.target.Clear();
        state.caster.Clear();
        return;
    }

    std::vector<Unit*> victims;
    for (NorthrendBeast beast :
         {NorthrendBeast::Gormok, NorthrendBeast::Acidmaw, NorthrendBeast::Dreadscale, NorthrendBeast::Icehowl})
        if (Unit* engaged = GetEngagedBeast(botAI, beast))
            if (Unit* victim = engaged->GetVictim())
                victims.push_back(victim);

    if (!state.target.IsEmpty())
    {
        Player* target = ObjectAccessor::GetPlayer(map, state.target);
        Player* caster = ObjectAccessor::GetPlayer(map, state.caster);
        if (OnMap(target, map) && OnMap(caster, map) && getMSTimeDiff(state.dealtMs, now) < HOP_DEAL_MS &&
            NeedsImpaleReset(target, victims))
            return;

        state.target.Clear();
        state.caster.Clear();
    }

    std::vector<Player*> members;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (OnMap(ref->GetSource(), map))
            members.push_back(ref->GetSource());

    Player* target = nullptr;
    for (Player* member : members)
        if (NeedsImpaleReset(member, victims) &&
            (!target || GetGormokImpaleStacks(member) > GetGormokImpaleStacks(target)))
            target = member;

    if (!target)
        return;

    Player* caster = nullptr;
    for (Player* paladin : members)
    {
        if (std::find(victims.begin(), victims.end(), paladin) != victims.end() || !CanProtect(paladin, target))
            continue;

        uint32 const rank = CasterRank(paladin, target);
        if (!caster || rank < CasterRank(caster, target) ||
            (rank == CasterRank(caster, target) && paladin->GetGUID() < caster->GetGUID()))
            caster = paladin;
    }

    if (caster)
    {
        state.target = target->GetGUID();
        state.caster = caster->GetGUID();
        state.dealtMs = now;
    }
}

uint32 GetGormokImpaleStacks(Unit* unit)
{
    return unit ? unit->GetAuraCount(sSpellMgr->GetSpellIdForDifficulty(SPELL_IMPALE, unit)) : 0;
}

Player* GetGormokImpaleResetTarget(PlayerbotAI* botAI)
{
    Map* map = nullptr;
    ImpaleResetState const* state = ImpaleResetOf(botAI, map);
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!state || bot->getClass() != CLASS_PALADIN)
        return nullptr;

    return state->caster == bot->GetGUID() ? ObjectAccessor::GetPlayer(map, state->target) : nullptr;
}

bool GormokHandOfProtectionToCancel(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || bot->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !IsBeastsTank(bot) ||
        GetGormokImpaleStacks(bot) || !ToCEncounterGateOpen(botAI, ToCEncounter::NorthrendBeasts))
        return false;

    return bot->HasAura(ai::paladin::SPELL_HAND_OF_PROTECTION) ||
           bot->HasAura(ai::paladin::SPELL_HAND_OF_PROTECTION_RANK_2) ||
           bot->HasAura(ai::paladin::SPELL_HAND_OF_PROTECTION_RANK_3);
}

Unit* GetGormokSwapTauntTarget(PlayerbotAI* botAI)
{
    if (GetBeastsTankDuty(botAI) != BeastsTankDuty::GormokSwap)
        return nullptr;

    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    Player* holder = GetBeastsDutyHolder(botAI, BeastsTankDuty::Gormok);
    if (!gormok || !holder || gormok->GetVictim() != holder)
        return nullptr;

    Player* bot = botAI->GetBot();
    uint32 const holderStacks = GetGormokImpaleStacks(holder);
    uint32 const ownStacks = GetGormokImpaleStacks(bot);
    bool const go = holderStacks >= GORMOK_IMPALE_SWAP_STACKS && ownStacks == 0;

    return go ? gormok : nullptr;
}

bool GormokTankNeedsDefensive(PlayerbotAI* botAI)
{
    if (GetBeastsTankDuty(botAI) != BeastsTankDuty::Gormok)
        return false;

    Player* bot = botAI->GetBot();
    Unit* gormok = GetEngagedBeast(botAI, NorthrendBeast::Gormok);
    if (!gormok || gormok->GetVictim() != bot)
        return false;

    uint32 const stacks = GetGormokImpaleStacks(bot);
    if (stacks >= GORMOK_IMPALE_DEFENSIVE_STACKS)
        return true;

    return stacks >= GORMOK_IMPALE_SWAP_STACKS && !GetBeastsDutyHolder(botAI, BeastsTankDuty::GormokSwap);
}
}
