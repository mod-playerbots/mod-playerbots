/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidFight.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "GameTime.h"
#include "Group.h"
#include "GroupReference.h"
#include "Map.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include <algorithm>
#include <cmath>

namespace RaidRows
{
namespace
{
constexpr float MELEE_STAND_BACK = 2.0f;
constexpr float SET_BEHIND_DEGREES = 108.0f;
}

Point At(WorldObject const* object) { return {object->GetPositionX(), object->GetPositionY()}; }

Stance StanceOf(WorldObject const* object) { return {At(object), object->GetOrientation()}; }

bool Selectable(Unit const* unit) { return !unit->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }

Player* HeldBy(Unit const* unit) { return unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr; }

float MeleeStandReach(Player* bot, Unit* target)
{
    return std::max(bot->GetMeleeRange(target) - MELEE_STAND_BACK, 1.0f);
}

Point SetBehindSpot(Player* bot, Unit* target)
{
    auto const [at, facing] = StanceOf(target);
    float const side = std::remainder(Bearing(at, At(bot)) - facing, 2.0f * RAID_PI) < 0.0f ? -1.0f : 1.0f;
    return Ahead(at, facing + side * Radians(SET_BEHIND_DEGREES), EncounterHelpers::GetSetBehindRadius(bot, target));
}

std::vector<Player*> Raiders(Player* bot)
{
    std::vector<Player*> raiders;
    Group* group = bot ? bot->GetGroup() : nullptr;
    for (GroupReference* ref = group ? group->GetFirstMember() : nullptr; ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            raiders.push_back(member);

    return raiders;
}

std::vector<Player*> LivingRaiders(Player* bot)
{
    std::vector<Player*> raiders = Raiders(bot);
    std::erase_if(raiders, [bot](Player* member) { return !member->IsAlive() || !member->IsInMap(bot); });
    return raiders;
}

bool IsDutyBot(Player* player) { return player && GET_PLAYERBOT_AI(player) && !IsSelfBot(player); }

uint32 WorldTick() { return static_cast<uint32>(GameTime::GetGameTimeMS().count()); }

GuidVector const& RaidCreatureList::Listed(Player* bot)
{
    static GuidVector const nothing;
    if (!bot->GetInstanceId())
        return nothing;

    Lists& lists = _lists.For(bot->GetInstanceId());
    if (lists.tick != WorldTick())
    {
        lists.tick = WorldTick();
        lists.byPhase.clear();
    }

    auto const [list, missing] = lists.byPhase.try_emplace(bot->GetPhaseMask());
    if (missing)
        list->second = EncounterHelpers::FindCreatureGuidsAround(bot, _center, _radius, _entries);

    return list->second;
}

std::vector<Creature*> RaidCreatureList::All(Player* bot, std::vector<uint32> const& entries)
{
    std::vector<Creature*> found;
    for (ObjectGuid const& guid : Listed(bot))
    {
        Creature* creature = bot->GetMap()->GetCreature(guid);
        if (creature && creature->IsAlive() &&
            std::find(entries.begin(), entries.end(), creature->GetEntry()) != entries.end())
            found.push_back(creature);
    }
    return found;
}

std::vector<Creature*> RaidCreatureList::Near(Player* bot, std::vector<uint32> const& entries, float range)
{
    std::vector<Creature*> found = All(bot, entries);
    std::erase_if(found, [&](Creature* creature) { return !bot->IsWithinDist(creature, range, false); });
    return found;
}
}
