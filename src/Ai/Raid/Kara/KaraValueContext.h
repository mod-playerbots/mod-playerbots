/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_KARAVALUECONTEXT_H
#define PLAYERBOTS_KARAVALUECONTEXT_H

#include "EncounterHelpers.h"
#include "KaraHelpers.h"
#include "NamedObjectContext.h"
#include "Value.h"
#include <vector>

class ShadeOfAranBlizzardPatchesValue : public CalculatedValue<std::vector<Position>>
{
public:
    ShadeOfAranBlizzardPatchesValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<Position>>(
              botAI, "shade of aran blizzard patches",
              KaraHelpers::ARAN_BLIZZARD_CACHE_INTERVAL_MS) {}

protected:
    std::vector<Position> Calculate() override
    {
        return EncounterHelpers::GetDynamicObjectPositions(
            bot, KaraHelpers::ARAN_ROOM_SEARCH_RADIUS,
            KaraHelpers::Id(KaraHelpers::KaraSpells::SPELL_ARAN_BLIZZARD));
    }
};

class ShadeOfAranFlameWreathRingsValue : public CalculatedValue<std::vector<Position>>
{
public:
    ShadeOfAranFlameWreathRingsValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<Position>>(
              botAI, "shade of aran flame wreath rings",
              KaraHelpers::ARAN_FLAME_WREATH_RING_CACHE_INTERVAL_MS) {}

protected:
    std::vector<Position> Calculate() override
    {
        return EncounterHelpers::GetDynamicObjectPositions(
            bot, KaraHelpers::ARAN_ROOM_SEARCH_RADIUS,
            KaraHelpers::Id(KaraHelpers::KaraSpells::SPELL_FLAME_WREATH_AURA));
    }
};

class NightbaneCharredEarthsValue : public CalculatedValue<std::vector<Position>>
{
public:
    NightbaneCharredEarthsValue(PlayerbotAI* botAI)
        : CalculatedValue<std::vector<Position>>(
              botAI, "nightbane charred earths", KaraHelpers::CHARRED_EARTH_CACHE_INTERVAL_MS) {}

protected:
    std::vector<Position> Calculate() override
    {
        return EncounterHelpers::GetDynamicObjectPositions(
            bot, KaraHelpers::CHARRED_EARTH_SEARCH_RADIUS,
            KaraHelpers::Id(KaraHelpers::KaraSpells::SPELL_CHARRED_EARTH));
    }
};

class RaidKarazhanValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RaidKarazhanValueContext()
    {
        Register<ShadeOfAranBlizzardPatchesValue>("shade of aran blizzard patches");
        Register<ShadeOfAranFlameWreathRingsValue>("shade of aran flame wreath rings");
        Register<NightbaneCharredEarthsValue>("nightbane charred earths");
    }
};

#endif
