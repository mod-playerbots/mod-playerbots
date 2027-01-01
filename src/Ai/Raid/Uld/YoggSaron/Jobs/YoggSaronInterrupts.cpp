/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronInterrupts.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "YoggSaronBeacon.h"
#include <algorithm>
#include <functional>
#include <string_view>
#include <tuple>
#include <unordered_set>

namespace UldYoggSaron
{
namespace
{
constexpr uint32 KICK_SCAN_INTERVAL_MS = 200;

std::vector<Unit*> CastersAround(Player* bot)
{
    std::vector<uint32> entries{NPC_GUARDIAN_OF_YS};
    if (YoggSaronInPhase3(bot))
        entries.insert(entries.end(), {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN});

    std::vector<Unit*> casters;
    std::vector<std::pair<int32, Unit*>> drains;
    for (Creature* guardian : LivingAround(bot, entries, ULDUAR_YOGG_SARON_INTERRUPT_SEARCH_RADIUS))
    {
        if (!IsImmortalGuardian(guardian))
        {
            if (guardian->FindCurrentSpellBySpellId(SPELL_DARK_VOLLEY) ||
                guardian->FindCurrentSpellBySpellId(SPELL_DARK_VOLLEY_H))
                casters.push_back(guardian);
        }
        else if (Spell* channel = YoggSaronDrainLifeKickable(guardian);
                 channel && channel->GetCastTimeRemaining() >= ULDUAR_YOGG_SARON_KICK_MIN_LEFT_MS)
            drains.emplace_back(channel->GetCastTimeRemaining(), guardian);
    }

    std::ranges::stable_sort(drains, std::greater{}, &std::pair<int32, Unit*>::first);
    for (auto const& [left, guardian] : drains)
        casters.push_back(guardian);

    std::ranges::stable_partition(casters, YoggSaronMarkCaster);
    return casters;
}

std::vector<Unit*> CastersFor(Player* bot)
{
    std::vector<Unit*> casters = CastersAround(bot);
    if (YoggSaronMarkKicker(bot))
        casters.erase(std::ranges::find_if_not(casters, YoggSaronMarkCaster), casters.end());

    return casters;
}

std::vector<char const*> KicksOf(Player* bot)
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
            break;
    }

    if (bot->getRace() == RACE_BLOODELF)
        return {"arcane torrent"};

    return {};
}

bool InReach(Player* bot, char const* spell, Unit* caster)
{
    uint32 const id = SpellIdOf(bot, spell);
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

bool Ready(Player* bot, char const* spell, Unit* caster)
{
    return InReach(bot, spell, caster) && AiOf(bot)->CanCastSpell(SpellIdOf(bot, spell), caster);
}

bool Claimed(YoggSaronEncounterState const& state, Unit* caster, ObjectGuid except)
{
    auto const claim = state.interruptClaims.find(caster->GetGUID());
    return claim != state.interruptClaims.end() && claim->second.first != except &&
           getMSTimeDiff(claim->second.second, getMSTime()) < ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS;
}

bool ClaimedByOther(Player* bot, Unit* caster)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && Claimed(*state, caster, bot->GetGUID());
}

bool KickCaster(Player* bot, Unit* caster)
{
    if (ClaimedByOther(bot, caster))
        return false;

    for (char const* spell : YoggSaronInterruptSpellsFor(bot, caster))
        if (Ready(bot, spell, caster) && AiOf(bot)->CastSpell(spell, caster))
        {
            ClaimYoggSaronInterrupt(bot, caster);
            return true;
        }

    return false;
}

std::size_t TurnAmongKickers(Player* bot)
{
    std::size_t turn = 0;
    for (Player* member : Raiders(bot))
    {
        if (!member->IsAlive() || KicksOf(member).empty())
            continue;

        if (member == bot)
            return turn;

        ++turn;
    }

    return 0;
}

uint32 KickRank(std::string_view spell)
{
    static constexpr std::string_view order[] = {"wind shear",  "kick",         "pummel",    "mind freeze",
                                                 "shield bash", "counterspell", "spell lock"};
    return static_cast<uint32>(std::ranges::find(order, spell) - std::begin(order));
}

Spell* CastInTheWay(Player* member)
{
    Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return cast && cast->getState() == SPELL_STATE_PREPARING ? cast : member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
}

struct Nudge
{
    Player* kicker = nullptr;
    char const* spell = nullptr;
};

Nudge KickerToNudge(Player* bot, Unit* guardian, bool mark, std::unordered_set<ObjectGuid> const& nudged)
{
    Nudge pick;
    std::tuple<uint32, int32> pickKey;
    for (Player* member : LivingRaiders(bot))
    {
        if (!IsYoggSaronBot(member) || !AiOf(member) || nudged.count(member->GetGUID()) ||
            (!mark && YoggSaronMarkKicker(member)))
            continue;

        std::vector<char const*> const kicks = YoggSaronInterruptSpellsFor(member, guardian);
        auto const ready =
            std::ranges::find_if(kicks, [&](char const* spell) { return InReach(member, spell, guardian); });
        if (ready == kicks.end())
            continue;

        Spell* cast = CastInTheWay(member);
        if (!cast || cast->GetCastTimeRemaining() <= static_cast<int32>(ULDUAR_YOGG_SARON_KICK_WAIT_MS))
            return {};

        std::tuple<uint32, int32> const key{KickRank(*ready), -cast->GetCastTimeRemaining()};
        if (!PlayerbotAI::IsHeal(member) && (!pick.kicker || key < pickKey))
        {
            pick = {member, *ready};
            pickKey = key;
        }
    }

    return pick;
}
}

std::vector<char const*> YoggSaronInterruptSpellsFor(Player* bot, Unit* caster)
{
    std::vector<char const*> spells = KicksOf(bot);
    if (caster && IsImmortalGuardian(caster))
        std::erase_if(spells, [](std::string_view spell)
                      { return spell == "strangulate" || spell == "silencing shot" || spell == "arcane torrent"; });

    return spells;
}

void YoggSaronNudgeDrainLifeKicker(YoggSaronEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !bot->IsAlive() || !OnPlatformLevel(bot) ||
        !ScanDue(state.kickScanMs, KICK_SCAN_INTERVAL_MS))
        return;

    uint32 const now = getMSTime();
    std::erase_if(state.kickNudges, [now](auto const& nudge)
                  { return getMSTimeDiff(nudge.second, now) >= ULDUAR_YOGG_SARON_KICK_NUDGE_MS; });

    if (!YoggSaronInPhase3(bot))
        return;

    std::unordered_set<ObjectGuid> nudged;
    for (Unit* guardian : CastersAround(bot))
    {
        Spell* channel = YoggSaronDrainLifeKickable(guardian);
        bool const mark = YoggSaronMarkCaster(guardian);
        if (!channel || state.kickNudges.count(guardian->GetGUID()) || Claimed(state, guardian, ObjectGuid::Empty) ||
            (!mark && channel->GetSpellInfo()->GetDuration() - channel->GetCastTimeRemaining() <
                          static_cast<int32>(ULDUAR_YOGG_SARON_KICK_LAST_RESORT_MS)))
            continue;

        Nudge const pick = KickerToNudge(bot, guardian, mark, nudged);
        if (!pick.kicker)
            continue;

        AiOf(pick.kicker)->RequestSpellInterrupt();
        state.kickNudges[guardian->GetGUID()] = now;
        nudged.insert(pick.kicker->GetGUID());
    }
}

bool KickDue(Player* bot)
{
    if (KicksOf(bot).empty())
        return false;

    return std::ranges::any_of(CastersFor(bot),
                               [bot](Unit* caster)
                               {
                                   return !ClaimedByOther(bot, caster) &&
                                          std::ranges::any_of(YoggSaronInterruptSpellsFor(bot, caster),
                                                              [&](char const* spell)
                                                              { return Ready(bot, spell, caster); });
                               });
}

bool Kick(Player* bot)
{
    std::vector<Unit*> const casters = CastersFor(bot);
    auto const others = std::ranges::find_if_not(casters, YoggSaronMarkCaster);
    if (std::any_of(casters.begin(), others, [bot](Unit* caster) { return KickCaster(bot, caster); }))
        return true;

    std::vector<Unit*> rest(others, casters.end());
    if (rest.empty())
        return false;

    std::size_t const start = YoggSaronInPhase3(bot) ? 0 : TurnAmongKickers(bot) % rest.size();
    std::ranges::rotate(rest, rest.begin() + start);
    return std::ranges::any_of(rest, [bot](Unit* caster) { return KickCaster(bot, caster); });
}
}
