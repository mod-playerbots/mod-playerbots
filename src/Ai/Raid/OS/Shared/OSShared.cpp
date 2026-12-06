/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSShared.h"

#include "GameObject.h"
#include "Group.h"
#include "GroupReference.h"
#include "OSData.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <algorithm>

namespace ObsidianSanctum
{
bool IsOsDutyBot(Player* player) { return player && GET_PLAYERBOT_AI(player) && !IsSelfBot(player); }

bool HasTwilightShift(Unit const* unit)
{
    return unit && (unit->HasAura(SpellId::TwilightShift) || unit->HasAura(SpellId::TwilightShiftAlt));
}

bool InOsPortalUseRange(Player* bot, GameObject* portal)
{
    return portal->IsWithinDistInMap(bot, portal->GetInteractionDistance());
}

bool UseOsPortal(Player* bot, GameObject* portal)
{
    WorldPacket data(CMSG_GAMEOBJ_USE);
    data << portal->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(data);
    return true;
}

std::vector<ObjectGuid> OsPortalSquadOf(Player* bot, ObjectGuid lastHealer, std::size_t healersOut)
{
    std::vector<ObjectGuid> squad;
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return squad;

    std::vector<Player*> healers;
    std::vector<Player*> dps;
    Player* secondOffTank = nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != OS_MAP_ID || !IsOsDutyBot(member))
            continue;

        if (PlayerbotAI::IsAssistTankOfIndex(member, 1, true))
        {
            secondOffTank = member;
            continue;
        }

        if (PlayerbotAI::IsTank(member))
            continue;

        if (PlayerbotAI::IsHeal(member))
            healers.push_back(member);
        else
            dps.push_back(member);
    }

    auto byGuid = [](Player const* lhs, Player const* rhs) { return lhs->GetGUID() < rhs->GetGUID(); };
    std::sort(healers.begin(), healers.end(), byGuid);
    std::stable_partition(healers.begin(), healers.end(),
                          [lastHealer](Player const* healer) { return healer->GetGUID() != lastHealer; });
    std::sort(dps.begin(), dps.end(), byGuid);

    std::size_t const out = healers.size() > healersOut ? healersOut : 1;
    std::size_t const healersIn = std::min(PORTAL_SQUAD_HEALERS, healers.size() - std::min(out, healers.size()));
    for (std::size_t i = 0; i < healersIn; ++i)
        squad.push_back(healers[i]->GetGUID());

    for (Player const* member : dps)
        squad.push_back(member->GetGUID());

    if (secondOffTank)
        squad.push_back(secondOffTank->GetGUID());

    return squad;
}
}
