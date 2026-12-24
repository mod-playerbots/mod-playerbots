/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Tanks.h"

#include <algorithm>
#include <string>
#include <vector>

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ThreatManager.h"
#include "Unit.h"

namespace UldXT002
{
XT002TankRoles GetXT002TankRoles(Player* bot, Unit* xt002)
{
    std::vector<Player*> tanks;
    if (Group* group = bot->GetGroup())
    {
        ObjectGuid const flagged = PlayerbotAI::GetMainTankGuid(group);
        std::vector<Player*> rest;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId() ||
                !PlayerbotAI::IsTank(member))
                continue;

            if (member->GetGUID() == flagged)
                tanks.insert(tanks.begin(), member);
            else if (group->IsAssistant(member->GetGUID()))
                tanks.push_back(member);
            else
                rest.push_back(member);
        }

        tanks.insert(tanks.end(), rest.begin(), rest.end());
    }
    else if (bot->IsAlive() && PlayerbotAI::IsTank(bot))
        tanks.push_back(bot);

    XT002TankRoles roles;
    if (tanks.empty())
        return roles;

    if (xt002)
    {
        Unit* victim = xt002->GetVictim();
        if (!victim && xt002->CanHaveThreatList())
            victim = xt002->GetThreatMgr().GetLastVictim();

        auto const held = std::find(tanks.begin(), tanks.end(), victim);
        if (held != tanks.end())
            roles.holder = *held;
        else
        {
            float most = 0.0f;
            for (Player* tank : tanks)
            {
                float const threat = xt002->GetThreatMgr().GetThreat(tank);
                if (threat > most)
                {
                    most = threat;
                    roles.holder = tank;
                }
            }
        }
    }

    if (!roles.holder)
        roles.holder = tanks.front();

    for (Player* tank : tanks)
    {
        if (tank != roles.holder)
        {
            roles.pummeller = tank;
            break;
        }
    }

    if (!roles.pummeller)
        roles.pummeller = roles.holder;

    return roles;
}

bool IsXT002PummellerTank(Player* bot, Unit* xt002)
{
    return PlayerbotAI::IsTank(bot) && GetXT002TankRoles(bot, xt002).pummeller == bot;
}

bool IsXT002PummellerTauntDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* xt002 = GetXT002(botAI);
    if (!xt002)
        return false;

    if (!IsXT002PummellerTank(bot, xt002))
        return false;

    Unit* pummeller = GetXT002EngageableAdd(botAI, bot, PB_NPC_XT002_PUMMELLER, ULDUAR_XT002_TAUNT_RANGE);
    if (!pummeller)
        return false;

    return botAI->GetPlayer(pummeller->GetTarget()) != bot;
}
}
