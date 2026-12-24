/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyFocus.h"

#include "EncounterHelpers.h"
#include "Group.h"
#include "IronAssemblyCommon.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldIronAssembly
{
static Unit* DeriveIronAssemblyFocusTarget(PlayerbotAI* botAI, Player* bot)
{
    if (Group* group = bot->GetGroup())
    {
        ObjectGuid const skull = group->GetTargetIcon(RtiTargetValue::skullIndex);
        if (skull)
        {
            Unit* marked = botAI->GetUnit(skull);
            if (marked && marked->IsAlive() &&
                (marked->GetEntry() == NPC_STEELBREAKER || marked->GetEntry() == NPC_MOLGEIM ||
                 marked->GetEntry() == NPC_BRUNDIR))
            {
                return marked;
            }
        }
    }

    return GetIronAssemblyNextKillTarget(botAI);
}

Unit* IronAssemblyFocusTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot)
        return nullptr;

    return DeriveIronAssemblyFocusTarget(botAI, bot);
}

Player* GetIronAssemblyRedirectTank(PlayerbotAI* botAI, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Unit* focus = IronAssemblyFocusTarget(botAI);
    if (focus)
    {
        if (Unit* victim = focus->GetVictim())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || !member->IsAlive() || member == bot)
                    continue;

                if (PlayerbotAI::IsTank(member) && member == victim)
                    return member;
            }
        }
    }

    return GetGroupMainTank(bot);
}

bool IsIronAssemblyRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    return IronAssemblyFocusTarget(botAI) != nullptr;
}

bool IsIronAssemblyDpsPriorityDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    if (!IronAssemblyFormationActive(botAI))
        return false;

    return IronAssemblyFocusTarget(botAI) != nullptr;
}
}
