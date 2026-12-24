/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRSTATE_H
#define PLAYERBOTS_TOCTWINVALKYRSTATE_H

#include <array>
#include <unordered_map>
#include <vector>

#include "ObjectGuid.h"
#include "Position.h"
#include "TwinValkyrCommon.h"

namespace ToCTwinValkyr
{
struct TwinOrb
{
    ObjectGuid guid;
    TwinColour colour = TwinColour::None;
    Position position;
    Position destination;
    float speed = 0.0f;
};

struct TwinPortal
{
    ObjectGuid guid;
    TwinColour colour = TwinColour::None;
    Position position;
};

struct TwinApproach
{
    bool valid = false;
    float mark = 0.0f;
    uint32 sinceMs = 0;
};

enum TwinSpecialKind : uint8
{
    TWIN_SPECIAL_LIGHT_VORTEX = 0x1,
    TWIN_SPECIAL_DARK_VORTEX = 0x2,
    TWIN_SPECIAL_LIGHT_PACT = 0x4,
    TWIN_SPECIAL_DARK_PACT = 0x8,
    TWIN_SPECIAL_ALL = 0xF
};

struct TwinPull
{
    bool engaged = false;
    uint32 startMs = 0;
    TwinColour raid = TwinColour::Dark;
    TwinCamp camp = TwinCamp::Staging;
    uint8 cycle = 0;
    uint8 special = 0;
    uint8 specials = 0;
    bool bruteShield = false;
    bool lustOpen = false;
    uint32 lustOpenMs = 0;
    std::array<TwinApproach, 2> approach{};
};

struct TwinValkyrMine
{
    bool standParked = false;
    bool nextPortalParked = false;
};

struct TwinValkyrState
{
    std::unordered_map<ObjectGuid, ObjectGuid> soak;

    uint32 memoMs = 0;
    bool memoValid = false;
    ObjectGuid fjola;
    ObjectGuid eydis;
    ObjectGuid pactTwin;
    ObjectGuid shieldedTwin;
    TwinColour vortex = TwinColour::None;
    std::vector<TwinOrb> orbs;
    std::vector<TwinPortal> portals;
    ObjectGuid tankGroup;
    std::vector<ObjectGuid> tanks;
    TwinPull pull;

    bool standDealValid = false;
    uint32 standDealMs = 0;
    ObjectGuid standGroup;
    TwinCamp standCamp = TwinCamp::Staging;
    std::unordered_map<ObjectGuid, TwinStand> stands;
    std::vector<ObjectGuid> soakers;
    std::unordered_map<ObjectGuid, Position> soakSpots;
    TwinColour coverDue = TwinColour::None;
    std::unordered_map<ObjectGuid, TwinValkyrMine> mine;
};

TwinValkyrState const* StateOf(PlayerbotAI* botAI);
TwinValkyrMine* Mine(Player* self);
void TickTwinValkyr(PlayerbotAI* botAI);
}

#endif
