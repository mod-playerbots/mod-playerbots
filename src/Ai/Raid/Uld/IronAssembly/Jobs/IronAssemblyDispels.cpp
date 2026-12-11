/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyDispels.h"

#include "Group.h"
#include "IronAssemblyCommon.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "UldScripts.h"
#include "Unit.h"

#include <string>
#include <vector>

namespace UldIronAssembly
{
bool IronAssemblyShieldOfRunesUp(Unit* molgeim)
{
    return IronAssemblyHasEitherAura(molgeim, SPELL_SHIELD_OF_RUNES_10_MAN, SPELL_SHIELD_OF_RUNES_25_MAN);
}

bool IronAssemblyHasFusionPunch(Unit* unit)
{
    return IronAssemblyHasEitherAura(unit, SPELL_FUSION_PUNCH_10_MAN, SPELL_FUSION_PUNCH_25_MAN);
}

bool IsIronAssemblyShieldOfRunesDispelDue(PlayerbotAI* botAI)
{
    Unit* molgeim = GetIronAssemblyMember(botAI, NPC_MOLGEIM);
    if (!molgeim || !IronAssemblyShieldOfRunesUp(molgeim))
        return false;

    static std::vector<std::string> const dispels = {"spellsteal", "purge", "dispel magic"};
    for (std::string const& dispel : dispels)
        if (botAI->CanCastSpell(dispel, molgeim))
            return true;

    return false;
}

bool IsIronAssemblyFusionPunchDispelDue(PlayerbotAI* botAI, Player* bot)
{
    if (!GetIronAssemblyMember(botAI, NPC_STEELBREAKER))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return IronAssemblyHasFusionPunch(bot);

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != ULDUAR_MAP_ID)
            continue;

        if (IronAssemblyHasFusionPunch(member))
            return true;
    }

    return false;
}
}
