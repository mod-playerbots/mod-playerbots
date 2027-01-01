/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDFIGHT_H
#define PLAYERBOTS_RAIDFIGHT_H

#include "ObjectGuid.h"
#include "Player.h"
#include "RaidGeometry.h"
#include "RaidInstanceState.h"
#include "Unit.h"
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

class Creature;

namespace RaidRows
{
Point At(WorldObject const* object);
Stance StanceOf(WorldObject const* object);
bool Selectable(Unit const* unit);
Player* HeldBy(Unit const* unit);
float MeleeStandReach(Player* bot, Unit* target);
Point SetBehindSpot(Player* bot, Unit* target);

std::vector<Player*> Raiders(Player* bot);
std::vector<Player*> LivingRaiders(Player* bot);
bool IsDutyBot(Player* player);

template <class Units, class Keep, class Key>
typename Units::value_type Lowest(Units const& units, Keep const& keep, Key const& key)
{
    typename Units::value_type pick{};
    for (auto const& unit : units)
        if (keep(unit) && (!pick || key(unit) < key(pick)))
            pick = unit;

    return pick;
}

template <class Units, class Keep>
typename Units::value_type NearestTo(Unit* from, Units const& units, Keep const& keep)
{
    return Lowest(units, keep, [from](auto* unit) { return Distance(At(from), At(unit)); });
}

uint32 WorldTick();

template <class Known, class Find>
Known const& Once(std::optional<Known>& known, Find const& find)
{
    if (!known)
        known = find();

    return *known;
}

template <class View>
class RaidTickViews
{
public:
    template <class Look>
    View& Of(Player* bot, Look const& look)
    {
        if (!bot->GetInstanceId())
        {
            thread_local View none;
            none = View();
            return none;
        }

        Views& known = _views.For(bot->GetInstanceId());
        if (known.tick != WorldTick())
        {
            known.tick = WorldTick();
            known.byBot.clear();
        }

        auto const [view, missing] = known.byBot.try_emplace(bot->GetGUID());
        if (missing)
            view->second = look(bot);

        return view->second;
    }

    void Forget(Player* bot) { _views.For(bot->GetInstanceId()).byBot.erase(bot->GetGUID()); }

private:
    struct Views
    {
        uint32 tick = 0;
        std::unordered_map<ObjectGuid, View> byBot;
    };

    RaidInstanceState<Views> _views;
};

class RaidCreatureList
{
public:
    RaidCreatureList(Position const& center, float radius, std::vector<uint32> entries)
        : _center(center), _radius(radius), _entries(std::move(entries)) {}

    std::vector<Creature*> All(Player* bot, std::vector<uint32> const& entries);
    std::vector<Creature*> Near(Player* bot, std::vector<uint32> const& entries, float range);

private:
    struct Lists
    {
        uint32 tick = 0;
        std::unordered_map<uint32, GuidVector> byPhase;
    };

    GuidVector const& Listed(Player* bot);

    Position const _center;
    float const _radius;
    std::vector<uint32> const _entries;
    RaidInstanceState<Lists> _lists;
};
}

#endif
