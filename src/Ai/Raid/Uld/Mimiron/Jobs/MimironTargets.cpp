/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironTargets.h"

#include <algorithm>
#include <list>
#include <string>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Map.h"
#include "MimironState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "ServerFacade.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
bool MimironFireBotsInPlay(PlayerbotAI* botAI, Player* bot)
{
    return botAI && bot && IsMimironHardModeActive(botAI) && IsNearMimironRoom(bot) &&
           BossStateGateLive(botAI, ULD_BOSS_MIMIRON);
}

bool IsMimironPhase4Handover(Player* bot)
{
    Creature* aerialCommandUnit =
        bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    return aerialCommandUnit && aerialCommandUnit->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
           aerialCommandUnit->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT;
}

void ScanMimironFireBots(MimironFightState& state, Player* bot)
{
    if (state.fireBotScanMs &&
        GetMSTimeDiffToNow(state.fireBotScanMs) < ULDUAR_MIMIRON_OBS_SCAN_INTERVAL_MS)
        return;

    state.fireBotScanMs = getMSTime();
    state.keptFireBots.clear();
    state.culledFireBots.clear();

    std::list<Creature*> fireBots;
    bot->GetCreatureListWithEntryInGrid(fireBots, NPC_EMERGENCY_FIRE_BOT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);

    std::vector<ObjectGuid> alive;
    for (Creature* fireBot : fireBots)
        if (fireBot && fireBot->IsAlive())
            alive.push_back(fireBot->GetGUID());

    if (alive.empty())
        return;

    std::sort(alive.begin(), alive.end());
    bool const cull = IsMimironPhase4Handover(bot) || IsMimironPhase4(bot);
    (cull ? state.culledFireBots : state.keptFireBots) = std::move(alive);
}

struct MimironDpsPicker
{
    PlayerbotAI* botAI;
    Player* bot;
    AiObjectContext* context;

    std::vector<std::pair<uint32, Unit*>> BuildPriorityList();

    Unit* SelectByEntry(Unit* currentTarget, uint32 entry, std::vector<Unit*> const& candidates) const;

    bool IsAllowedTarget(Unit* unit) const;

    Unit* ResolveTarget(Unit* currentTarget, bool allowFallback);
};

std::vector<std::pair<uint32, Unit*>> MimironDpsPicker::BuildPriorityList()
{
    Unit* leviathanMkII = nullptr;
    Unit* vx001 = nullptr;
    Unit* aerialCommandUnit = nullptr;
    std::vector<Unit*> bombBots;
    std::vector<Unit*> assaultBots;
    std::vector<Unit*> junkBots;
    std::vector<Unit*> fireBots;

    for (ObjectGuid const& guid :
         botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_LEVIATHAN_MKII:      leviathanMkII = unit; break;
            case NPC_VX001:               vx001 = unit; break;
            case NPC_AERIAL_COMMAND_UNIT: aerialCommandUnit = unit; break;
            case NPC_BOMB_BOT:            bombBots.push_back(unit); break;
            case NPC_ASSAULT_BOT:         assaultBots.push_back(unit); break;
            case NPC_JUNK_BOT:            junkBots.push_back(unit); break;
            case NPC_EMERGENCY_FIRE_BOT:  fireBots.push_back(unit); break;
            default: break;
        }
    }

    Unit* currentTarget = AI_VALUE(Unit*, "current target");

    std::vector<std::pair<uint32, Unit*>> priority;
    if (PlayerbotAI::IsRangedDps(bot))
    {
        std::vector<Unit*> reachable;
        for (Unit* bombBot : bombBots)
            if (bot->GetExactDist2d(bombBot) <= sPlayerbotAIConfig.SpellDistance)
                reachable.push_back(bombBot);

        priority.emplace_back(NPC_BOMB_BOT, SelectByEntry(currentTarget, NPC_BOMB_BOT, reachable));
    }

    if (aerialCommandUnit && (PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsRangedDps(bot)) &&
        IsMimironAcuGrounded(botAI) && !IsMimironPhase4(bot))
        priority.emplace_back(NPC_AERIAL_COMMAND_UNIT, aerialCommandUnit);

    std::vector<Unit*> heldJunkBots;
    if (!bot->GetMap()->Is25ManRaid() && IsMimironPhase3(botAI))
        if (Player* mainTank = GetGroupMainTank(bot))
            for (Unit* junkBot : junkBots)
                if (junkBot->GetVictim() == mainTank)
                    heldJunkBots.push_back(junkBot);

    if (PlayerbotAI::IsMelee(bot) &&
        (junkBots.size() >= ULDUAR_MIMIRON_JUNK_BOT_PILE || !heldJunkBots.empty() ||
         (currentTarget && currentTarget->GetEntry() == NPC_JUNK_BOT)))
        priority.emplace_back(NPC_JUNK_BOT, SelectByEntry(currentTarget, NPC_JUNK_BOT,
                                                          heldJunkBots.empty() ? junkBots : heldJunkBots));

    priority.emplace_back(NPC_ASSAULT_BOT, SelectByEntry(currentTarget, NPC_ASSAULT_BOT, assaultBots));

    priority.emplace_back(NPC_JUNK_BOT, SelectByEntry(currentTarget, NPC_JUNK_BOT, junkBots));

    if (!PlayerbotAI::IsHeal(bot) && IsMimironFireBotCullActive(botAI, bot))
        priority.emplace_back(NPC_EMERGENCY_FIRE_BOT,
                              SelectByEntry(currentTarget, NPC_EMERGENCY_FIRE_BOT, fireBots));

    if (IsMimironPhase4(bot))
    {
        if (Unit* focus = GetMimironPhase4Focus(botAI, bot, PlayerbotAI::IsMelee(bot)))
            priority.emplace_back(focus->GetEntry(), focus);

        return priority;
    }

    for (Unit* mech : {leviathanMkII, vx001, aerialCommandUnit})
        if (mech)
            priority.emplace_back(mech->GetEntry(), mech);

    return priority;
}

Unit* MimironDpsPicker::SelectByEntry(Unit* currentTarget, uint32 entry,
                                                std::vector<Unit*> const& candidates) const
{
    Unit* selected = nullptr;
    if (currentTarget && currentTarget->IsAlive() && currentTarget->GetEntry() == entry)
        selected = currentTarget;

    constexpr float switchMargin = 10.0f;
    for (Unit* candidate : candidates)
    {
        if (!candidate || candidate == selected)
            continue;

        if (!selected)
        {
            selected = candidate;
            continue;
        }

        if (candidate->GetExactDist2d(bot) + switchMargin < selected->GetExactDist2d(bot))
            selected = candidate;
    }

    return selected;
}

bool MimironDpsPicker::IsAllowedTarget(Unit* unit) const
{
    if (!unit || !unit->IsAlive())
        return false;

    switch (unit->GetEntry())
    {
        case NPC_BOMB_BOT:
            if (PlayerbotAI::IsMelee(bot))
                return false;

            return unit->GetExactDist2d(bot) >= ULDUAR_MIMIRON_BOMB_BOT_RADIUS ||
                   GetMimironBombBotChasing(botAI, bot) == unit;

        case NPC_AERIAL_COMMAND_UNIT:
        {
            if (!PlayerbotAI::IsMelee(bot))
                return true;

            if (!IsMimironPhase4(bot))
                return IsMimironAcuGrounded(botAI);

            return GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) == nullptr ||
                   GetUldUnitByEntry(botAI, NPC_VX001) == nullptr ||
                   GetMimironPhase4Focus(botAI, bot, true) == unit;
        }

        case NPC_EMERGENCY_FIRE_BOT:
            return !IsMimironFireBotProtected(botAI, bot, unit);

        default:
            return true;
    }
}

Unit* MimironDpsPicker::ResolveTarget(Unit* currentTarget, bool allowFallback)
{
    std::vector<std::pair<uint32, Unit*>> const priority = BuildPriorityList();

    Unit* target = nullptr;
    for (auto const& candidate : priority)
    {
        if (IsAllowedTarget(candidate.second))
        {
            target = candidate.second;
            break;
        }
    }

    auto const priorityIndex = [&](Unit* unit) -> size_t
    {
        if (!IsAllowedTarget(unit))
            return priority.size();

        for (size_t index = 0; index < priority.size(); ++index)
        {
            if (priority[index].first == unit->GetEntry())
                return index;
        }

        return priority.size();
    };

    if (currentTarget && IsAllowedTarget(currentTarget) &&
        priorityIndex(currentTarget) <= priorityIndex(target))
        target = currentTarget;

    if (target)
        return target;

    if (!allowFallback)
        return nullptr;

    return AI_VALUE(Unit*, "dps target");
}
}

std::string GetMimironBombBotSnare(Player* bot)
{
    if (!bot)
        return "";

    switch (bot->getClass())
    {
        case CLASS_HUNTER:  return "concussive shot";
        case CLASS_SHAMAN:  return "frost shock";
        case CLASS_WARLOCK: return "curse of exhaustion";
        default:            return "";
    }
}

Unit* GetMimironBombBotChasing(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return nullptr;

    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_BOMB_BOT)
            continue;

        if (ServerFacade::instance().GetChaseTarget(unit) == bot)
            return unit;
    }

    return nullptr;
}

float GetMimironBombBotApproach(Player* bot, Unit* bombBot)
{
    if (!bot || !bombBot)
        return 0.0f;

    if (Unit* victim = ServerFacade::instance().GetChaseTarget(bombBot))
        return bombBot->GetExactDist2d(victim);

    return bombBot->GetExactDist2d(bot);
}

Unit* GetMimironPhase4Focus(PlayerbotAI* botAI, Player* bot, bool melee)
{
    if (!botAI || !bot)
        return nullptr;

    UldTargetReadScope const share(botAI);
    if (!IsMimironPhase4(bot))
        return nullptr;

    std::vector<Unit*> parts;
    for (uint32 entry : {NPC_LEVIATHAN_MKII, NPC_VX001, NPC_AERIAL_COMMAND_UNIT})
        if (Unit* part = GetUldUnitByEntry(botAI, entry))
            parts.push_back(part);

    if (parts.empty())
        return nullptr;

    auto const highest = [](std::vector<Unit*> const& candidates) -> Unit*
    {
        auto const band = [](Unit* unit)
        { return static_cast<int32>(unit->GetHealthPct() / ULDUAR_MIMIRON_PHASE4_FOCUS_BAND_PCT); };

        Unit* best = nullptr;
        for (Unit* candidate : candidates)
            if (!best || band(candidate) > band(best))
                best = candidate;

        return best;
    };

    if (parts.size() < 3)
        return highest(parts);

    std::vector<Unit*> allowed;
    for (Unit* part : parts)
    {
        if (part->GetEntry() == NPC_AERIAL_COMMAND_UNIT && (melee || !PlayerbotAI::IsRangedDps(bot)))
            continue;

        allowed.push_back(part);
    }

    if (allowed.empty())
        return nullptr;

    bool levelled = true;
    for (Unit* part : parts)
        if (part->GetHealthPct() > ULDUAR_MIMIRON_PHASE4_HOLD_PCT)
            levelled = false;

    if (levelled)
        return allowed.back()->GetEntry() == NPC_AERIAL_COMMAND_UNIT ? allowed.back() : highest(allowed);

    float leader = 0.0f;
    for (Unit* part : parts)
        leader = std::max(leader, part->GetHealthPct());

    float const floorPct =
        std::max(ULDUAR_MIMIRON_PHASE4_HOLD_PCT, leader - ULDUAR_MIMIRON_PHASE4_CONVERGE_PCT);

    std::vector<Unit*> aboveFloor;
    for (Unit* part : allowed)
        if (part->GetHealthPct() > floorPct)
            aboveFloor.push_back(part);

    if (!aboveFloor.empty())
        return highest(aboveFloor);

    if (melee)
    {
        Unit* aerialCommandUnit = nullptr;
        float pairLow = 100.0f;
        for (Unit* part : parts)
        {
            if (part->GetEntry() == NPC_AERIAL_COMMAND_UNIT)
                aerialCommandUnit = part;
            else
                pairLow = std::min(pairLow, part->GetHealthPct());
        }

        if (aerialCommandUnit && aerialCommandUnit->GetHealthPct() > floorPct &&
            pairLow >= leader - 2.0f * ULDUAR_MIMIRON_PHASE4_CONVERGE_PCT)
            return aerialCommandUnit;
    }

    return nullptr;
}

std::vector<ObjectGuid> GetMimironKeptFireBots(PlayerbotAI* botAI, Player* bot)
{
    if (!MimironFireBotsInPlay(botAI, bot))
        return {};

    MimironState const* state = MimironStateOf(bot);
    return state ? state->fight.keptFireBots : std::vector<ObjectGuid>();
}

bool IsMimironFireBotCullActive(PlayerbotAI* botAI, Player* bot)
{
    if (!MimironFireBotsInPlay(botAI, bot))
        return false;

    MimironState const* state = MimironStateOf(bot);
    return state && !state->fight.culledFireBots.empty();
}

void UpdateMimironFireBots(MimironFightState& state, PlayerbotAI* botAI, Player* bot)
{
    if (MimironFireBotsInPlay(botAI, bot))
        ScanMimironFireBots(state, bot);
}

bool IsMimironFireBotProtected(PlayerbotAI* botAI, Player* bot, Unit* fireBot)
{
    if (!fireBot || fireBot->GetEntry() != NPC_EMERGENCY_FIRE_BOT)
        return false;

    std::vector<ObjectGuid> const kept = GetMimironKeptFireBots(botAI, bot);
    return std::find(kept.begin(), kept.end(), fireBot->GetGUID()) != kept.end();
}

Unit* GetMimironDpsTarget(PlayerbotAI* botAI, Player* bot, Unit* currentTarget, bool allowFallback)
{
    UldTargetReadScope const share(botAI);
    MimironDpsPicker picker{botAI, bot, botAI->GetAiObjectContext()};
    return picker.ResolveTarget(currentTarget, allowFallback);
}

bool IsMimironPetControlDue(PlayerbotAI* botAI, Player* bot)
{
    if (!bot->GetGuardianPet())
        return false;

    if (IsMimironPhase4(bot))
        return true;

    return IsMimironPhase3(botAI);
}

bool IsMimironBombBotSnareDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    std::string const spell = GetMimironBombBotSnare(bot);
    if (spell.empty())
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive() || target->GetEntry() != NPC_BOMB_BOT)
        return false;

    if (GetMimironBombBotApproach(bot, target) < ULDUAR_MIMIRON_BOMB_BOT_SNARE_MIN_APPROACH)
        return false;

    return !botAI->HasAura(spell, target);
}

bool IsMimironDpsPriorityDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    return IsMimironEngaged(botAI) || (!PlayerbotAI::IsHeal(bot) && IsMimironFireBotCullActive(botAI, bot));
}
}
