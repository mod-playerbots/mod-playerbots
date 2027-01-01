/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HYJALVALUECONTEXT_H
#define PLAYERBOTS_HYJALVALUECONTEXT_H

#include "EncounterHelpers.h"
#include "HyjalHelpers.h"
#include "NamedObjectContext.h"
#include "Value.h"
#include <string>
#include <vector>

class HyjalHazardPositionsValue : public CalculatedValue<std::vector<Position>>
{
public:
    HyjalHazardPositionsValue(
        PlayerbotAI* botAI, std::string const& name, uint32 spellId, float searchRadius)
        : CalculatedValue<std::vector<Position>>(
              botAI, name, HyjalHelpers::HAZARD_CACHE_INTERVAL_MS),
          _spellId(spellId), _searchRadius(searchRadius) {}

protected:
    std::vector<Position> Calculate() override
    {
        return EncounterHelpers::GetDynamicObjectPositions(bot, _searchRadius, _spellId);
    }

private:
    uint32 const _spellId;
    float const _searchRadius;
};

class KazrogalHealerReachTargetValue : public CalculatedValue<ObjectGuid>
{
public:
    KazrogalHealerReachTargetValue(PlayerbotAI* botAI)
        : CalculatedValue<ObjectGuid>(
              botAI, "kaz'rogal healer reach target",
              HyjalHelpers::KAZROGAL_HEALER_LEASH_CACHE_INTERVAL_MS) {}

protected:
    ObjectGuid Calculate() override { return HyjalHelpers::GetKazrogalHealerReachTarget(botAI); }
};

class RaidHyjalValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidHyjalValueContext()
    {
        RegisterNamed<HyjalHazardPositionsValue>(
            "hyjal death and decay",
            HyjalHelpers::Id(HyjalHelpers::HyjalSpells::SPELL_DEATH_AND_DECAY),
            HyjalHelpers::DEATH_AND_DECAY_SEARCH_RADIUS);
        RegisterNamed<HyjalHazardPositionsValue>(
            "hyjal rain of fire", HyjalHelpers::Id(HyjalHelpers::HyjalSpells::SPELL_RAIN_OF_FIRE),
            HyjalHelpers::RAIN_OF_FIRE_SEARCH_RADIUS);
        RegisterNamed<HyjalHazardPositionsValue>(
            "hyjal doomfire trail",
            HyjalHelpers::Id(HyjalHelpers::HyjalSpells::SPELL_DOOMFIRE_TRAIL),
            HyjalHelpers::DOOMFIRE_SEARCH_RADIUS);
        Register<KazrogalHealerReachTargetValue>("kaz'rogal healer reach target");
    }
};

#endif
