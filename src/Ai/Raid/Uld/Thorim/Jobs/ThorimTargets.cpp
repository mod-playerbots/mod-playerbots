/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimTargets.h"

#include <algorithm>
#include <array>
#include <vector>

#include "AiObjectContext.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "ThorimBalcony.h"
#include "ThorimGauntlet.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimState.h"

namespace UldThorim
{
void GatherThorimEncounterTargets(PlayerbotAI* botAI, ThorimEncounterTargets& out)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return;

    GuidVector const& units = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get();
    for (ObjectGuid const& guid : units)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !unit->IsHostileTo(bot))
            continue;

        if (bot->GetDistance(unit) > ULDUAR_THORIM_DPS_TARGET_RANGE)
            continue;

        switch (unit->GetEntry())
        {
            case NPC_DARK_RUNE_ACOLYTE_I:
            case NPC_DARK_RUNE_ACOLYTE_G:
                out.acolytes.push_back(unit);
                break;
            case NPC_DARK_RUNE_EVOKER:
                out.evokers.push_back(unit);
                break;
            case NPC_DARK_RUNE_CHAMPION:
                out.champions.push_back(unit);
                break;
            case NPC_DARK_RUNE_WARBRINGER:
                out.warbringers.push_back(unit);
                break;
            case NPC_DARK_RUNE_COMMONER:
                out.commoners.push_back(unit);
                break;
            case NPC_IRON_RING_GUARD:
            case NPC_IRON_HONOR_GUARD:
                out.guards.push_back(unit);
                break;
            case NPC_CAPTURED_MERCENARY_SOLDIER_ALLY:
            case NPC_CAPTURED_MERCENARY_SOLDIER_HORDE:
            case NPC_CAPTURED_MERCENARY_CAPTAIN_ALLY:
            case NPC_CAPTURED_MERCENARY_CAPTAIN_HORDE:
            case NPC_JORMUNGAR_BEHEMOT:
                out.trash.push_back(unit);
                break;
            case NPC_RUNIC_COLOSSUS:
                out.colossus = unit;
                break;
            case NPC_ANCIENT_RUNE_GIANT:
                out.runeGiant = unit;
                break;
            default:
                break;
        }
    }
}

bool ThorimDpsTargetAllowed(PlayerbotAI* botAI, Unit* target)
{
    if (!target || !target->IsAlive())
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || boss->GetPositionZ() < ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return true;

    if (target == boss)
        return ThorimBalconyHitAllowed(botAI, botAI->GetBot());

    return target->GetEntry() != NPC_SIF;
}

namespace
{

Unit* SelectThorimTierTarget(Unit* currentTarget, std::vector<Unit*> const& candidates, Position const& pivot)
{
    Unit* selected = nullptr;
    for (Unit* candidate : candidates)
        if (candidate && candidate == currentTarget)
        {
            selected = candidate;
            break;
        }

    for (Unit* candidate : candidates)
    {
        if (!candidate || candidate == selected)
            continue;

        if (!selected)
        {
            selected = candidate;
            continue;
        }

        float const held = selected->GetExactDist2d(pivot.GetPositionX(), pivot.GetPositionY());
        float const offered = candidate->GetExactDist2d(pivot.GetPositionX(), pivot.GetPositionY());
        if (offered + ULDUAR_THORIM_TARGET_SWITCH_MARGIN < held)
            selected = candidate;
    }

    return selected;
}

Unit* NoteThorimDpsTarget(Player* bot, Unit* target)
{
    ThorimNoteDpsTarget(bot, target ? target->GetGUID() : ObjectGuid::Empty);
    return target;
}

void DropIdleGauntletMobsWhileFighting(ThorimEncounterTargets& targets)
{
    auto const engaged = [](Unit* unit) { return unit && IsThorimGauntletMob(unit) && unit->IsInCombat(); };
    bool const fighting = std::any_of(targets.acolytes.begin(), targets.acolytes.end(), engaged) ||
                          std::any_of(targets.guards.begin(), targets.guards.end(), engaged) ||
                          engaged(targets.colossus) || engaged(targets.runeGiant);
    if (!fighting)
        return;

    auto const idle = [](Unit* unit) { return unit && IsThorimGauntletMob(unit) && !unit->IsInCombat(); };
    std::erase_if(targets.acolytes, idle);
    std::erase_if(targets.guards, idle);
    if (idle(targets.colossus))
        targets.colossus = nullptr;
    if (idle(targets.runeGiant))
        targets.runeGiant = nullptr;
}

}

Unit* GetThorimDpsTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget)
{
    if (!botAI || !bot || !NearThorimEncounter(bot))
        return nullptr;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsAlive() || !boss->IsHostileTo(bot))
        return nullptr;

    if (boss->GetPositionZ() < ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
    {
        if (GetThorimPhase2Role(botAI, bot) == ThorimPhase2Role::Ranged)
        {
            ThorimEncounterTargets leftovers;
            GatherThorimEncounterTargets(botAI, leftovers);

            std::vector<Unit*> inside;
            for (Unit* candidate : leftovers.evokers)
                if (ThorimInArenaBox(candidate))
                    inside.push_back(candidate);

            if (Unit* pick = SelectThorimTierTarget(currentTarget, inside, ULDUAR_THORIM_NEAR_ARENA_CENTER))
                return NoteThorimDpsTarget(bot, pick);
        }

        return NoteThorimDpsTarget(bot, boss);
    }

    ThorimEncounterTargets targets;
    GatherThorimEncounterTargets(botAI, targets);

    if (GetThorimSquad(botAI, bot) == ThorimSquad::Gauntlet)
    {
        if (Unit* giant = ThorimGauntletGiantHeld(botAI, bot))
            return NoteThorimDpsTarget(bot, giant);

        DropIdleGauntletMobsWhileFighting(targets);

        std::vector<std::vector<Unit*> const*> const tiers = {&targets.acolytes, &targets.guards,
                                                              &targets.trash};
        for (auto const* tier : tiers)
            if (Unit* pick = SelectThorimTierTarget(currentTarget, *tier, *bot))
                return NoteThorimDpsTarget(bot, pick);

        if (targets.colossus &&
            (targets.colossus->IsInCombat() || ThorimGauntletColossusPull(botAI, bot) == targets.colossus))
            return NoteThorimDpsTarget(bot, targets.colossus);

        if (targets.runeGiant)
            return NoteThorimDpsTarget(bot, targets.runeGiant);

        if (ThorimBalconyHitAllowed(botAI, bot))
            return NoteThorimDpsTarget(bot, boss);

        return NoteThorimDpsTarget(bot, nullptr);
    }

    bool const melee = PlayerbotAI::IsMelee(bot);
    using TierOrder = std::array<std::vector<Unit*> const*, 6>;
    TierOrder const meleeTiers = {&targets.acolytes, &targets.champions, &targets.warbringers,
                                  &targets.evokers, &targets.commoners, &targets.trash};
    TierOrder const rangedTiers = {&targets.acolytes, &targets.evokers, &targets.champions,
                                   &targets.warbringers, &targets.commoners, &targets.trash};
    TierOrder const& tiers = melee ? meleeTiers : rangedTiers;

    Position const& pivot = melee ? static_cast<Position const&>(*bot) : ULDUAR_THORIM_NEAR_ARENA_CENTER;

    for (int pass = 0; pass < (melee ? 2 : 1); ++pass)
    {
        bool const limitReach = melee && pass == 0;

        for (auto const* tier : tiers)
        {
            std::vector<Unit*> inside;
            for (Unit* candidate : *tier)
            {
                if (!ThorimInArenaBox(candidate))
                    continue;

                if (limitReach && bot->GetExactDist2d(candidate) > ULDUAR_THORIM_MELEE_TARGET_REACH)
                    continue;

                inside.push_back(candidate);
            }

            if (Unit* pick = SelectThorimTierTarget(currentTarget, inside, pivot))
                return NoteThorimDpsTarget(bot, pick);
        }
    }

    return NoteThorimDpsTarget(bot, nullptr);
}

bool ThorimHasDpsTarget(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !NearThorimEncounter(bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsAlive())
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return false;

    auto const itr = state->dpsTargets.find(bot->GetGUID());
    return itr != state->dpsTargets.end() && !itr->second.IsEmpty();
}

void ThorimClearStaleMarks(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return;

    botAI->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->Set({});

    Group* group = bot->GetGroup();
    if (!group)
        return;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (state && state->marksCleared)
        return;

    ThorimNoteMarksCleared(bot);

    for (int8 const icon : {RtiTargetValue::skullIndex, RtiTargetValue::crossIndex, RtiTargetValue::moonIndex})
        if (group->GetTargetIcon(icon))
            group->SetTargetIcon(icon, bot->GetGUID(), ObjectGuid::Empty);
}

bool IsThorimDpsPriorityDue(PlayerbotAI* botAI, Player* bot)
{
    if (!NearThorimEncounter(bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || !boss->IsInCombat())
        return false;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* currentTarget = AI_VALUE(Unit*, "current target");

    if (PlayerbotAI::IsHeal(bot))
        return currentTarget && !ThorimDpsTargetAllowed(botAI, currentTarget);

    if (PlayerbotAI::IsTank(bot) && !ThorimPhase2Active(botAI))
    {
        if (Unit* colossus = ThorimGauntletColossusPull(botAI, bot))
            return colossus != currentTarget;

        if (Unit* giant = ThorimGauntletGiantHeld(botAI, bot))
            return giant != currentTarget;

        return currentTarget && !ThorimDpsTargetAllowed(botAI, currentTarget);
    }

    if (currentTarget && !ThorimDpsTargetAllowed(botAI, currentTarget))
        return true;

    Unit* target = GetThorimDpsTarget(botAI, bot, currentTarget);
    return target && target != currentTarget;
}
}
