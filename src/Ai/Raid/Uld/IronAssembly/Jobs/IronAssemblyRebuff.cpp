/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyRebuff.h"

#include "Group.h"
#include "IronAssemblyState.h"
#include "PaladinBlessingHelper.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace UldIronAssembly
{
namespace
{
struct IronAssemblyRaidBuff
{
    uint8 playerClass;
    uint32 firstRank;
    char const* single;
    char const* group;
    bool paladinTanksOnly;
};

std::array<IronAssemblyRaidBuff, 3> const IRON_ASSEMBLY_RAID_BUFFS = {{
    {CLASS_DRUID, 1126, "mark of the wild", "gift of the wild", false},
    {CLASS_PRIEST, 1243, "power word: fortitude", "prayer of fortitude", false},
    {CLASS_MAGE, 1459, "arcane intellect", "arcane brilliance", true},
}};

IronAssemblyRaidBuff const* IronAssemblyRaidBuffOf(uint8 playerClass)
{
    for (IronAssemblyRaidBuff const& buff : IRON_ASSEMBLY_RAID_BUFFS)
    {
        if (buff.playerClass == playerClass)
            return &buff;
    }

    return nullptr;
}

bool IronAssemblyRebuffsFirst(Player* lhs, Player* rhs)
{
    auto const order = [](Player* member)
    { return PlayerbotAI::IsTank(member) ? 2 : (PlayerbotAI::IsHeal(member) ? 1 : 0); };

    int const left = order(lhs);
    int const right = order(rhs);
    return left != right ? left < right : lhs->GetGUID() < rhs->GetGUID();
}

uint32 IronAssemblyHighestKnownRank(Player* member, uint32 firstRank)
{
    uint32 known = 0;
    for (uint32 rank = firstRank; rank; rank = sSpellMgr->GetNextSpellInChain(rank))
    {
        if (member->HasSpell(rank))
            known = rank;
    }

    return known;
}

bool IronAssemblyRebuffCaster(Player* member, uint32 instanceId)
{
    return IronAssemblyMemberCounts(member, instanceId) && GET_PLAYERBOT_AI(member) && IronAssemblyBotInHall(member);
}

bool IronAssemblyCanRebuff(Player* member, Player* tank, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && !member->GetSpellHistory()->HasCooldown(spellId) &&
           static_cast<int32>(member->GetPower(POWER_MANA)) >= info->CalcPowerCost(member, info->GetSchoolMask()) &&
           member->IsWithinDistInMap(tank, ULDUAR_IRON_ASSEMBLY_REBUFF_REACH) && member->IsWithinLOSInMap(tank);
}

void GatherIronAssemblyRevivedTanks(Player* bot, Group* group, std::vector<Player*>& revived)
{
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    if (!state)
        return;

    uint32 const now = std::max<uint32>(getMSTime(), 1);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != ULDUAR_MAP_ID || member->GetInstanceId() != bot->GetInstanceId())
            continue;

        auto const up = state->tankUpAtMs.find(member->GetGUID());
        if (!member->IsAlive() || up == state->tankUpAtMs.end() || !PlayerbotAI::IsTank(member))
            continue;

        uint32 const upAt = up->second ? up->second : now;
        if (getMSTimeDiff(upAt, now) < ULDUAR_IRON_ASSEMBLY_REBUFF_WINDOW_MS && IronAssemblyBotInHall(member))
            revived.push_back(member);
    }
}

bool DeriveIronAssemblyBlessing(Player* bot, Group* group, std::vector<Player*> const& revived,
                                IronAssemblyTankRebuff& duty)
{
    using namespace ai::blessing;

    std::vector<Player*> paladins;
    bool renewedHope = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != ULDUAR_MAP_ID || member->GetInstanceId() != bot->GetInstanceId())
            continue;

        if (member->getClass() == CLASS_PRIEST &&
            (member->HasAura(SPELL_RENEWED_HOPE_R1) || member->HasAura(SPELL_RENEWED_HOPE_R2)))
            renewedHope = true;

        if (member->getClass() == CLASS_PALADIN && GET_PLAYERBOT_AI(member))
            paladins.push_back(member);
    }

    std::sort(paladins.begin(), paladins.end(), IronAssemblyRebuffsFirst);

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
            ObjectGuid const caster = aura->GetCasterGUID();
            free.erase(std::remove_if(free.begin(), free.end(),
                                      [&caster](Player* paladin) { return paladin->GetGUID() == caster; }),
                       free.end());
        }

        RoleProfile const role = ResolveRoleProfile(tank);
        std::size_t wanted = 0;
        for (BaseBlessingCategory const category : BASE_BLESSING_PRIORITIES[role].priorities)
        {
            if (category == BASE_NONE || wanted == paladins.size())
                break;

            if (renewedHope && category == BASE_SANCTUARY && role != ROLE_PALADIN_TANK)
                continue;

            if (std::none_of(paladins.begin(), paladins.end(), [category](Player* paladin)
                             { return HighestKnownBlessingRank(paladin, category, false).has_value(); }))
                continue;

            ++wanted;
            if (present[category])
                continue;

            for (auto paladin = free.begin(); paladin != free.end(); ++paladin)
            {
                std::optional<uint32> const spell = HighestKnownBlessingRank(*paladin, category, false);
                if (!spell || !IronAssemblyRebuffCaster(*paladin, bot->GetInstanceId()) ||
                    !IronAssemblyCanRebuff(*paladin, tank, *spell))
                    continue;

                if (*paladin == bot)
                {
                    duty.tank = tank;
                    duty.spellId = *spell;
                    return true;
                }

                free.erase(paladin);
                break;
            }
        }
    }

    return false;
}
}

void UpdateIronAssemblyTankRises(IronAssemblyEncounterState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || (bot->getClass() != CLASS_PALADIN && !IronAssemblyRaidBuffOf(bot->getClass())))
        return;

    uint32 const now = std::max<uint32>(getMSTime(), 1);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->GetMapId() != ULDUAR_MAP_ID || member->GetInstanceId() != bot->GetInstanceId())
            continue;

        auto const up = state.tankUpAtMs.find(member->GetGUID());
        if ((member->IsAlive() && up == state.tankUpAtMs.end()) || !PlayerbotAI::IsTank(member))
            continue;

        if (!member->IsAlive())
        {
            state.tankUpAtMs[member->GetGUID()] = 0;
            continue;
        }

        if (!up->second)
            up->second = now;
    }
}

static bool DeriveIronAssemblyTankRebuff(PlayerbotAI* botAI, Player* bot, IronAssemblyTankRebuff& duty)
{
    std::vector<Player*> revived;
    Group* group = bot->GetGroup();
    if (group)
        GatherIronAssemblyRevivedTanks(bot, group, revived);

    if (revived.empty())
        return false;

    if (bot->getClass() == CLASS_PALADIN)
        return DeriveIronAssemblyBlessing(bot, group, revived, duty);

    IronAssemblyRaidBuff const* buff = IronAssemblyRaidBuffOf(bot->getClass());
    for (Player* tank : revived)
    {
        if ((buff->paladinTanksOnly && tank->getClass() != CLASS_PALADIN) || botAI->HasAura(buff->single, tank) ||
            botAI->HasAura(buff->group, tank))
            continue;

        Player* caster = nullptr;
        uint32 casterSpell = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member->getClass() != buff->playerClass || PlayerbotAI::IsTank(member) ||
                !IronAssemblyRebuffCaster(member, bot->GetInstanceId()) ||
                (caster && !IronAssemblyRebuffsFirst(member, caster)))
                continue;

            uint32 const spell = IronAssemblyHighestKnownRank(member, buff->firstRank);
            if (spell && IronAssemblyCanRebuff(member, tank, spell))
            {
                caster = member;
                casterSpell = spell;
            }
        }

        if (caster == bot)
        {
            duty.tank = tank;
            duty.spellId = casterSpell;
            return true;
        }
    }

    return false;
}

bool IronAssemblyTankRebuffDuty(PlayerbotAI* botAI, Player* bot, IronAssemblyTankRebuff& duty)
{
    duty = IronAssemblyTankRebuff();
    if (!botAI || !bot || (bot->getClass() != CLASS_PALADIN && !IronAssemblyRaidBuffOf(bot->getClass())) ||
        !IronAssemblyFormationActive(botAI))
        return false;

    return DeriveIronAssemblyTankRebuff(botAI, bot, duty) && botAI->CanCastSpell(duty.spellId, duty.tank);
}
}
