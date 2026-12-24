/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronInterrupts.h"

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
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronBeacon.h"

namespace UldYoggSaron
{
namespace
{
const std::vector<uint32> YOGG_SARON_PHASE_3_CASTER_ENTRIES = {NPC_GUARDIAN_OF_YS, NPC_IMMORTAL_GUARDIAN,
                                                                NPC_MARKED_IMMORTAL_GUARDIAN};

std::vector<Unit*> YoggSaronInterruptCastersAround(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const phaseThree = YoggSaronInPhase3(botAI);

    std::list<Creature*> found;
    if (phaseThree)
        bot->GetCreatureListWithEntryInGrid(found, YOGG_SARON_PHASE_3_CASTER_ENTRIES,
                                            ULDUAR_YOGG_SARON_INTERRUPT_SEARCH_RADIUS);
    else
        bot->GetCreatureListWithEntryInGrid(found, NPC_GUARDIAN_OF_YS, ULDUAR_YOGG_SARON_INTERRUPT_SEARCH_RADIUS);

    std::vector<Unit*> casters;
    for (Creature* guardian : found)
    {
        if (guardian->GetEntry() != NPC_GUARDIAN_OF_YS || !guardian->IsAlive())
            continue;

        if (guardian->FindCurrentSpellBySpellId(SPELL_DARK_VOLLEY) ||
            guardian->FindCurrentSpellBySpellId(SPELL_DARK_VOLLEY_H))
            casters.push_back(guardian);
    }

    if (!phaseThree)
        return casters;

    std::vector<std::pair<int32, Unit*>> drains;
    for (uint32 const entry : {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN})
    {
        for (Creature* guardian : found)
        {
            if (guardian->GetEntry() != entry)
                continue;

            Spell* channel = guardian->IsAlive() ? YoggSaronDrainLifeKickable(guardian) : nullptr;
            if (channel && channel->GetCastTimeRemaining() >= ULDUAR_YOGG_SARON_KICK_MIN_LEFT_MS)
                drains.emplace_back(channel->GetCastTimeRemaining(), guardian);
        }
    }

    std::stable_sort(drains.begin(), drains.end(), [](auto const& a, auto const& b) { return a.first > b.first; });
    for (auto const& [left, guardian] : drains)
        casters.push_back(guardian);

    std::stable_partition(casters.begin(), casters.end(), YoggSaronMarkCaster);

    return casters;
}
}

std::vector<Unit*> GetYoggSaronInterruptCasters(PlayerbotAI* botAI)
{
    std::vector<Unit*> casters = YoggSaronInterruptCastersAround(botAI);

    if (YoggSaronMarkKicker(botAI->GetBot()))
        casters.erase(std::find_if_not(casters.begin(), casters.end(), YoggSaronMarkCaster), casters.end());

    return casters;
}

std::vector<char const*> YoggSaronInterruptSpells(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            return {"mind freeze", "strangulate"};
        case CLASS_HUNTER:
            return {"silencing shot"};
        case CLASS_MAGE:
            return {"counterspell"};
        case CLASS_ROGUE:
            return {"kick"};
        case CLASS_SHAMAN:
            return {"wind shear"};
        case CLASS_WARRIOR:
            return {"pummel", "shield bash"};
        case CLASS_WARLOCK:
            return {"spell lock"};
        default:
            if (bot->getRace() == RACE_BLOODELF)
                return {"arcane torrent"};

            return {};
    }
}

bool YoggSaronCanInterrupt(Player* bot) { return !YoggSaronInterruptSpells(bot).empty(); }

namespace
{
bool YoggSaronKickInReach(PlayerbotAI* botAI, char const* spell, Unit* caster)
{
    Player* bot = botAI->GetBot();
    uint32 const id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
    if (!info || bot->GetSpellHistory()->HasCooldown(id) ||
        info->CheckShapeshift(bot->GetShapeshiftForm()) != SPELL_CAST_OK || !bot->HasItemFitToSpellRequirements(info))
        return false;

    if (info->PowerType < MAX_POWERS &&
        info->CalcPowerCost(bot, info->GetSchoolMask()) > static_cast<int32>(bot->GetPower(Powers(info->PowerType))))
        return false;

    if (info->RangeEntry && (info->RangeEntry->Flags & SPELL_RANGE_MELEE))
        return bot->IsWithinMeleeRange(caster);

    return bot->IsWithinCombatRange(caster, bot->GetSpellMaxRangeForTarget(caster, info));
}
}

bool YoggSaronInterruptReady(PlayerbotAI* botAI, char const* spell, Unit* caster)
{
    if (!YoggSaronKickInReach(botAI, spell, caster))
        return false;

    return botAI->CanCastSpell(botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get(), caster);
}

std::vector<char const*> YoggSaronInterruptSpellsFor(Player* bot, Unit* caster)
{
    std::vector<char const*> spells = YoggSaronInterruptSpells(bot);

    uint32 const entry = caster ? caster->GetEntry() : 0;
    if (entry != NPC_IMMORTAL_GUARDIAN && entry != NPC_MARKED_IMMORTAL_GUARDIAN)
        return spells;

    spells.erase(std::remove_if(spells.begin(), spells.end(),
                                [](char const* spell)
                                {
                                    std::string const name(spell);
                                    return name == "strangulate" || name == "silencing shot" ||
                                           name == "arcane torrent";
                                }),
                 spells.end());

    return spells;
}

bool YoggSaronInterruptClaimedByOther(Player* bot, Unit* caster)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    auto const it = state->interruptClaims.find(caster->GetGUID());
    if (it == state->interruptClaims.end())
        return false;

    if (it->second.first == bot->GetGUID() ||
        getMSTimeDiff(it->second.second, getMSTime()) >= ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS)
        return false;

    return true;
}

namespace
{
uint32 YoggSaronKickRank(char const* spell)
{
    static constexpr char const* order[] = {"wind shear",  "kick",         "pummel",    "mind freeze",
                                            "shield bash", "counterspell", "spell lock"};
    for (uint32 rank = 0; rank < std::size(order); ++rank)
        if (std::string(spell) == order[rank])
            return rank;

    return std::size(order);
}
}

void YoggSaronNudgeDrainLifeKicker(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !bot->IsAlive() || bot->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return;

    constexpr uint32 scanIntervalMs = 200;
    uint32 const now = getMSTime();
    if (getMSTimeDiff(state.kickScanMs, now) < scanIntervalMs)
        return;

    state.kickScanMs = now;
    for (auto it = state.kickNudges.begin(); it != state.kickNudges.end();)
        it = getMSTimeDiff(it->second, now) >= ULDUAR_YOGG_SARON_KICK_NUDGE_MS ? state.kickNudges.erase(it)
                                                                              : std::next(it);

    if (!YoggSaronInPhase3(botAI))
        return;

    std::unordered_set<ObjectGuid> nudged;
    for (Unit* guardian : YoggSaronInterruptCastersAround(botAI))
    {
        Spell* channel = YoggSaronDrainLifeKickable(guardian);

        bool const mark = YoggSaronMarkCaster(guardian);
        if (!channel || state.kickNudges.count(guardian->GetGUID()) ||
            (!mark && channel->GetSpellInfo()->GetDuration() - channel->GetCastTimeRemaining() <
                          static_cast<int32>(ULDUAR_YOGG_SARON_KICK_LAST_RESORT_MS)))
            continue;

        auto const claim = state.interruptClaims.find(guardian->GetGUID());
        if (claim != state.interruptClaims.end() &&
            getMSTimeDiff(claim->second.second, now) < ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS)
            continue;

        bool waiting = false;
        Player* pick = nullptr;
        std::tuple<uint32, int32> pickKey;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            PlayerbotAI* memberAI = IsYoggSaronBot(member) ? GET_PLAYERBOT_AI(member) : nullptr;
            if (!memberAI || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
                nudged.count(member->GetGUID()) || (!mark && YoggSaronMarkKicker(member)))
                continue;

            char const* ready = nullptr;
            for (char const* spell : YoggSaronInterruptSpellsFor(member, guardian))
            {
                if (YoggSaronKickInReach(memberAI, spell, guardian))
                {
                    ready = spell;
                    break;
                }
            }

            if (!ready)
                continue;

            Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            if (cast && cast->getState() != SPELL_STATE_PREPARING)
                cast = nullptr;

            if (!cast)
                cast = member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

            if (!cast || cast->GetCastTimeRemaining() <= static_cast<int32>(ULDUAR_YOGG_SARON_KICK_WAIT_MS))
            {
                waiting = true;
                break;
            }

            if (PlayerbotAI::IsHeal(member))
                continue;

            std::tuple<uint32, int32> const key{YoggSaronKickRank(ready), -cast->GetCastTimeRemaining()};
            if (!pick || key < pickKey)
            {
                pick = member;
                pickKey = key;
            }
        }

        if (waiting || !pick)
            continue;

        GET_PLAYERBOT_AI(pick)->RequestSpellInterrupt();
        state.kickNudges[guardian->GetGUID()] = now;
        nudged.insert(pick->GetGUID());
    }
}
}
