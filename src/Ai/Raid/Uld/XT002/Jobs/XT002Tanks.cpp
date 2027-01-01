/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Tanks.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "RaidInstanceState.h"

namespace UldXT002
{
namespace
{
struct KnownTanks
{
    uint32 tick = 0;
    std::vector<Player*> tanks;
};

RaidInstanceState<KnownTanks> knownTanks;

std::vector<Player*> const& TanksOf(Player* bot)
{
    KnownTanks& known = knownTanks.For(bot->GetInstanceId());
    if (known.tick == WorldTick())
        return known.tanks;

    known.tick = WorldTick();
    known.tanks = Raiders(bot);
    std::erase_if(known.tanks,
                  [bot](Player* member) { return !member->IsInMap(bot) || !PlayerbotAI::IsTank(member); });

    Group* group = bot->GetGroup();
    ObjectGuid const flagged = PlayerbotAI::GetMainTankGuid(group);
    std::ranges::stable_sort(
        known.tanks, {}, [&](Player* tank)
        { return tank->GetGUID() == flagged ? 0 : group->IsAssistant(tank->GetGUID()) ? 1 : 2; });
    return known.tanks;
}

Player* HolderAmong(std::vector<Player*> const& tanks, Unit* xt002)
{
    if (!xt002)
        return tanks.front();

    Unit* victim = xt002->GetVictim();
    if (!victim && xt002->CanHaveThreatList())
        victim = xt002->GetThreatMgr().GetLastVictim();

    auto const held = std::find(tanks.begin(), tanks.end(), victim);
    if (held != tanks.end())
        return *held;

    return *std::ranges::max_element(tanks, {},
                                     [xt002](Player* tank) { return xt002->GetThreatMgr().GetThreat(tank); });
}
}

XT002TankRoles TankRolesFor(Player* bot, Unit* xt002)
{
    std::vector<Player*> tanks = TanksOf(bot);
    std::erase_if(tanks, [](Player* tank) { return !tank->IsAlive(); });
    if (tanks.empty())
        return {};

    XT002TankRoles roles;
    roles.holder = HolderAmong(tanks, xt002);
    auto const other = std::ranges::find_if(tanks, [&](Player* tank) { return tank != roles.holder; });
    roles.pummeller = other != tanks.end() ? *other : roles.holder;
    return roles;
}

XT002TankRoles const& TankRolesOf(Player* bot)
{
    XT002View& view = ViewOf(bot);
    return Once(view.roles, [&] { return TankRolesFor(bot, view.xt002); });
}

Unit* PummellerToTaunt(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    if (!view.tank || !view.xt002 || TankRolesOf(bot).pummeller != bot)
        return nullptr;

    Unit* pummeller = NearestAdd(bot, PB_NPC_XT002_PUMMELLER, ULDUAR_XT002_TAUNT_RANGE);
    return pummeller && pummeller->GetTarget() != bot->GetGUID() ? pummeller : nullptr;
}

bool TauntPummeller(Player* bot) { return EncounterHelpers::CastClassTaunt(AiOf(bot), PummellerToTaunt(bot)); }
}
