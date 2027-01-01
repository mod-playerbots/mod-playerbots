/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleTanks.h"
#include "Group.h"
#include "RazorscaleState.h"
#include "SpellAuras.h"
#include <algorithm>

namespace UldRazorscale
{
namespace
{
bool IsFused(Player* player)
{
    Aura* fuseArmor = player->GetAura(SPELL_FUSE_ARMOR);
    return fuseArmor && fuseArmor->GetStackAmount() >= FUSEARMOR_THRESHOLD;
}
}

bool PickMainTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !MayPickMainTank(bot))
        return false;

    std::vector<Player*> const raiders = Raiders(bot);
    Player* pick = Lowest(
        raiders,
        [](Player* member) { return PlayerbotAI::IsTank(member, true) && member->IsAlive() && !IsFused(member); },
        [](Player* member) { return -static_cast<int64>(member->GetMaxHealth()); });
    if (!pick)
        return false;

    for (Player* member : raiders)
        if (PlayerbotAI::IsMainTank(member))
            group->SetGroupMemberFlag(member->GetGUID(), false, MEMBER_FLAG_MAINTANK);

    group->SetGroupMemberFlag(pick->GetGUID(), true, MEMBER_FLAG_MAINTANK);
    bot->Yell(pick->GetName() + " set as main tank!", LANG_UNIVERSAL);
    NoteMainTankPick(bot);
    return true;
}

bool FuseArmorSwapDue(Player* bot)
{
    return ViewOf(bot).boss && PlayerbotAI::IsTank(bot) &&
           std::ranges::any_of(Raiders(bot),
                               [](Player* member) { return PlayerbotAI::IsMainTank(member) && IsFused(member); });
}

bool SwapMainTank(Player* bot) { return FuseArmorSwapDue(bot) && PickMainTank(bot); }
}
