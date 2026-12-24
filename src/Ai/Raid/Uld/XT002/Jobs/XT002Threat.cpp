/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Threat.h"

#include <unordered_set>

#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "Unit.h"
#include "XT002State.h"
#include "XT002Tanks.h"

namespace UldXT002
{
bool IsXT002ThreatBraked(Player* bot, Unit* xt002)
{
    if (!bot || !bot->GetInstanceId() || !IsRaidDpsBot(bot))
        return false;

    XT002State const* state = XT002StateOf(bot);
    ObjectGuid const guid = bot->GetGUID();
    bool const held = state && state->braked.count(guid) != 0;

    uint32 const now = getMSTime();
    thread_local uint32 readInstance = 0;
    thread_local uint32 readMs = 0;
    thread_local std::unordered_set<ObjectGuid> read;
    if (readInstance != bot->GetInstanceId() || readMs != now)
    {
        readInstance = bot->GetInstanceId();
        readMs = now;
        read.clear();
    }

    if (!read.insert(guid).second)
        return held;

    bool brake = false;
    if (bot->IsAlive() && xt002 && xt002->IsAlive() && xt002->IsInCombat() && xt002->CanHaveThreatList())
    {
        if (Player* holder = GetXT002TankRoles(bot, xt002).holder)
        {
            ThreatManager& threat = xt002->GetThreatMgr();
            float const share = held ? ULDUAR_XT002_THREAT_RELEASE : ULDUAR_XT002_THREAT_CAP;
            brake = threat.GetThreat(bot) >= share * threat.GetThreat(holder);
        }
    }

    if (brake != held)
        SetXT002Braked(bot, brake);

    return brake;
}

Player* GetXT002RedirectTank(PlayerbotAI* botAI, Player* bot, Unit* xt002)
{
    XT002TankRoles const roles = GetXT002TankRoles(bot, xt002);

    if (GetXT002EngageableAdd(botAI, bot, PB_NPC_XT002_PUMMELLER, ULDUAR_XT002_ADD_LEASH_RADIUS))
        return roles.pummeller;

    return roles.holder;
}

bool IsXT002RedirectDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    Unit* xt002 = GetXT002(botAI);
    if (!xt002 || !xt002->IsAlive())
        return false;

    return !IsXT002Submerged(xt002);
}
}
