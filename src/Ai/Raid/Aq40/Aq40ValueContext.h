/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40VALUECONTEXT_H
#define PLAYERBOTS_AQ40VALUECONTEXT_H

#include "Aq40Helpers.h"
#include "EncounterHelpers.h"
#include "NamedObjectContext.h"
#include "Playerbots.h"
#include "Value.h"
#include <vector>

class Aq40BotCacheValue : public ManualSetValue<Aq40Helpers::Aq40BotCache&>
{
public:
    Aq40BotCacheValue(PlayerbotAI* botAI) : ManualSetValue<Aq40Helpers::Aq40BotCache&>(botAI, _data, "aq40 bot cache")
    {
    }

private:
    Aq40Helpers::Aq40BotCache _data;
};

class Aq40AssignedTargetValue : public CalculatedValue<ObjectGuid>
{
public:
    Aq40AssignedTargetValue(PlayerbotAI* botAI)
        : CalculatedValue<ObjectGuid>(botAI, "aq40 assigned target", Aq40Helpers::BOT_CACHE_INTERVAL_MS)
    {
    }

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = Aq40Helpers::ComputeAssignedTarget(botAI);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }
};

class Aq40BlizzardPositionsValue : public CalculatedValue<std::vector<Position>>
{
public:
    Aq40BlizzardPositionsValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<Position>>(botAI, "aq40 blizzard positions", Aq40Helpers::TRACKER_INTERVAL_MS)
    {
    }

protected:
    std::vector<Position> Calculate() override
    {
        return EncounterHelpers::GetDynamicObjectPositions(bot, Aq40Helpers::BLIZZARD_SEARCH_RADIUS,
                                                           Aq40Helpers::Id(Aq40Helpers::Aq40Spells::SPELL_BLIZZARD));
    }
};

class RaidAq40ValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidAq40ValueContext()
    {
        Register<Aq40BotCacheValue>("aq40 bot cache");
        Register<Aq40AssignedTargetValue>("aq40 assigned target");
        Register<Aq40BlizzardPositionsValue>("aq40 blizzard positions");
    }
};

#endif
