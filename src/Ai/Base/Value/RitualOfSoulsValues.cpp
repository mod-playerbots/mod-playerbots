/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualOfSoulsValues.h"

#include "GameObject.h"
#include "Group.h"
#include "Playerbots.h"
#include "Spell.h"
#include "Timer.h"

#include <list>
#include <mutex>
#include <unordered_map>

namespace
{
    // The core keeps the portal on its caster's GO list but not the soulwell, so a soulwell
    // takes a grid search. Only done for a while after the group's last portal sighting.
    constexpr uint32 SOULWELL_SEARCH_WINDOW_MS = 190000;  // 3 min soulwell + slack

    std::unordered_map<ObjectGuid, uint32> lastPortalSeen;
    std::mutex lastPortalSeenMutex;

    void StampPortalSeen(ObjectGuid groupGuid)
    {
        std::lock_guard<std::mutex> lock(lastPortalSeenMutex);
        uint32 const now = getMSTime();
        std::erase_if(lastPortalSeen, [now](auto const& entry)
                      { return getMSTimeDiff(entry.second, now) >= SOULWELL_SEARCH_WINDOW_MS; });
        lastPortalSeen[groupGuid] = now;
    }

    bool PortalSeenRecently(ObjectGuid groupGuid)
    {
        std::lock_guard<std::mutex> lock(lastPortalSeenMutex);
        auto it = lastPortalSeen.find(groupGuid);
        return it != lastPortalSeen.end() && getMSTimeDiff(it->second, getMSTime()) < SOULWELL_SEARCH_WINDOW_MS;
    }
}  // namespace

bool IsChannelingRitualOfSouls(Player* bot)
{
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!channel)
        return false;

    uint32 const spellId = channel->GetSpellInfo()->Id;
    return spellId == SPELL_RITUAL_OF_SOULS_R1 || spellId == SPELL_RITUAL_OF_SOULS_R2;
}

ObjectGuid RitualOfSoulsPortalValue::Calculate()
{
    Group* group = bot->GetGroup();
    if (!group)
        return ObjectGuid::Empty;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        // other maps update on other threads, so their GO lists are off limits
        if (!member || member->getClass() != CLASS_WARLOCK || !member->IsInMap(bot))
            continue;

        GameObject* portal = member->GetGameObject(SPELL_RITUAL_OF_SOULS_R2);
        if (!portal)
            portal = member->GetGameObject(SPELL_RITUAL_OF_SOULS_R1);
        if (!portal)
            continue;

        StampPortalSeen(group->GetGUID());

        if (member != bot && bot->IsWithinDistInMap(portal, RITUAL_OF_SOULS_GO_RANGE))
            return portal->GetGUID();
    }

    return ObjectGuid::Empty;
}

ObjectGuid RitualOfSoulsSoulwellValue::Calculate()
{
    Group* group = bot->GetGroup();
    if (!group || !PortalSeenRecently(group->GetGUID()))
        return ObjectGuid::Empty;

    static std::vector<uint32> const entries = {GO_SOULWELL_R1, GO_SOULWELL_R2};
    std::list<GameObject*> soulwells;
    bot->GetGameObjectListWithEntryInGrid(soulwells, entries, RITUAL_OF_SOULS_GO_RANGE);
    for (GameObject* soulwell : soulwells)
        if (group->IsMember(soulwell->GetOwnerGUID()))
            return soulwell->GetGUID();

    return ObjectGuid::Empty;
}
