/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyRebuff.h"
#include "IronAssemblyState.h"
#include "PaladinBlessingHelper.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <utility>

namespace UldIronAssembly
{
namespace
{
struct RaidBuff
{
    uint8 playerClass;
    uint32 firstRank;
    char const* single;
    char const* group;
    bool paladinTanksOnly;
};

constexpr RaidBuff RAID_BUFFS[] = {
    {CLASS_DRUID, 1126, "mark of the wild", "gift of the wild", false},
    {CLASS_PRIEST, 1243, "power word: fortitude", "prayer of fortitude", false},
    {CLASS_MAGE, 1459, "arcane intellect", "arcane brilliance", true},
};

struct Rebuff
{
    Player* tank = nullptr;
    uint32 spellId = 0;
};

RaidBuff const* RaidBuffOf(Player* bot)
{
    RaidBuff const* buff = std::ranges::find(RAID_BUFFS, bot->getClass(), &RaidBuff::playerClass);
    return buff != std::end(RAID_BUFFS) ? buff : nullptr;
}

bool Rebuffs(Player* bot) { return bot->getClass() == CLASS_PALADIN || RaidBuffOf(bot); }

std::pair<int, uint64> RebuffOrder(Player* member)
{
    return {PlayerbotAI::IsTank(member) ? 2 : PlayerbotAI::IsHeal(member) ? 1 : 0, member->GetGUID().GetRawValue()};
}

uint32 HighestKnownRank(Player* member, uint32 firstRank)
{
    uint32 known = 0;
    for (uint32 rank = firstRank; rank; rank = sSpellMgr->GetNextSpellInChain(rank))
        if (member->HasSpell(rank))
            known = rank;

    return known;
}

bool CanRebuff(Player* member, Player* tank, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && member->IsAlive() && AiOf(member) && InHall(member) &&
           !member->GetSpellHistory()->HasCooldown(spellId) &&
           static_cast<int32>(member->GetPower(POWER_MANA)) >= info->CalcPowerCost(member, info->GetSchoolMask()) &&
           member->IsWithinDistInMap(tank, ULDUAR_IRON_ASSEMBLY_REBUFF_REACH) && member->IsWithinLOSInMap(tank);
}

std::vector<Player*> RevivedTanks(Player* bot)
{
    std::vector<Player*> revived;
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    if (!state)
        return revived;

    uint32 const now = std::max<uint32>(getMSTime(), 1);
    for (Player* member : Raid(bot))
    {
        auto const up = state->tankUpAtMs.find(member->GetGUID());
        if (up != state->tankUpAtMs.end() && PlayerbotAI::IsTank(member) && InHall(member) &&
            getMSTimeDiff(up->second ? up->second : now, now) < ULDUAR_IRON_ASSEMBLY_REBUFF_WINDOW_MS)
            revived.push_back(member);
    }

    return revived;
}

Rebuff FindBlessing(Player* bot, std::vector<Player*> const& revived)
{
    using namespace ai::blessing;

    std::vector<Player*> paladins = Here(bot);
    bool const renewedHope = std::ranges::any_of(paladins,
                                                 [](Player* member)
                                                 {
                                                     return member->getClass() == CLASS_PRIEST &&
                                                            HasEither(member, SPELL_RENEWED_HOPE_R1,
                                                                      SPELL_RENEWED_HOPE_R2);
                                                 });
    std::erase_if(paladins, [](Player* member) { return member->getClass() != CLASS_PALADIN || !AiOf(member); });
    std::ranges::sort(paladins, {}, &RebuffOrder);

    for (Player* tank : revived)
    {
        std::array<bool, BLESSING_CATEGORY_SLOTS> present{};
        std::vector<Player*> free = paladins;
        for (auto const& applied : tank->GetAppliedAuras())
        {
            Aura const* aura = applied.second ? applied.second->GetBase() : nullptr;
            BaseBlessingCategory const category = aura ? CategoryOfSpell(aura->GetId()) : BASE_NONE;
            if (category == BASE_NONE)
                continue;

            present[category] = true;
            std::erase_if(free, [aura](Player* paladin) { return paladin->GetGUID() == aura->GetCasterGUID(); });
        }

        RoleProfile const role = ResolveRoleProfile(tank);
        std::size_t wanted = 0;
        for (BaseBlessingCategory const category : BASE_BLESSING_PRIORITIES[role].priorities)
        {
            if (category == BASE_NONE || wanted == paladins.size())
                break;

            auto const knows = [category](Player* paladin)
            { return HighestKnownBlessingRank(paladin, category, false).has_value(); };
            if ((renewedHope && category == BASE_SANCTUARY && role != ROLE_PALADIN_TANK) ||
                std::ranges::none_of(paladins, knows))
                continue;

            ++wanted;
            if (present[category])
                continue;

            auto const caster = std::ranges::find_if(
                free, [&](Player* paladin)
                { return CanRebuff(paladin, tank, HighestKnownBlessingRank(paladin, category, false).value_or(0)); });
            if (caster == free.end())
                continue;

            if (*caster == bot)
                return {tank, *HighestKnownBlessingRank(bot, category, false)};

            free.erase(caster);
        }
    }

    return {};
}

Rebuff FindRaidBuff(Player* bot, std::vector<Player*> const& revived)
{
    PlayerbotAI* botAI = AiOf(bot);
    RaidBuff const* buff = RaidBuffOf(bot);
    for (Player* tank : revived)
    {
        if ((buff->paladinTanksOnly && tank->getClass() != CLASS_PALADIN) || botAI->HasAura(buff->single, tank) ||
            botAI->HasAura(buff->group, tank))
            continue;

        Player* caster = Lowest(
            Raid(bot),
            [&](Player* member)
            {
                return member->getClass() == buff->playerClass && !PlayerbotAI::IsTank(member) &&
                       CanRebuff(member, tank, HighestKnownRank(member, buff->firstRank));
            },
            &RebuffOrder);
        if (caster == bot)
            return {tank, HighestKnownRank(bot, buff->firstRank)};
    }

    return {};
}

Rebuff NextRebuff(Player* bot)
{
    if (!Rebuffs(bot) || !ViewOf(bot).active)
        return {};

    std::vector<Player*> const revived = RevivedTanks(bot);
    if (revived.empty())
        return {};

    Rebuff const rebuff = bot->getClass() == CLASS_PALADIN ? FindBlessing(bot, revived) : FindRaidBuff(bot, revived);
    return rebuff.spellId && AiOf(bot)->CanCastSpell(rebuff.spellId, rebuff.tank) ? rebuff : Rebuff();
}
}

void UpdateTankRises(IronAssemblyEncounterState& state, Player* bot)
{
    if (!Rebuffs(bot))
        return;

    for (Player* member : Here(bot))
    {
        auto const up = state.tankUpAtMs.find(member->GetGUID());
        bool const alive = member->IsAlive();
        if ((alive && (up == state.tankUpAtMs.end() || up->second)) || !PlayerbotAI::IsTank(member))
            continue;

        state.tankUpAtMs[member->GetGUID()] = alive ? std::max<uint32>(getMSTime(), 1) : 0;
    }
}

bool RebuffDue(Player* bot) { return NextRebuff(bot).spellId; }

bool RebuffTank(Player* bot)
{
    Rebuff const rebuff = NextRebuff(bot);
    if (!rebuff.spellId)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    SpellInfo const* info = sSpellMgr->GetSpellInfo(rebuff.spellId);
    if (info && info->CheckShapeshift(bot->GetShapeshiftForm()) != SPELL_CAST_OK)
        botAI->RemoveShapeshift();

    return botAI->CastSpell(rebuff.spellId, rebuff.tank);
}
}
