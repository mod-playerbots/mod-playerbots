/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRCOMMON_H
#define PLAYERBOTS_TOCTWINVALKYRCOMMON_H

#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Position.h"
#include "ToCData.h"

class Creature;

namespace ToCTwinValkyr
{
inline constexpr uint32 SPELL_LIGHT_SHIELD = 65858;
inline constexpr uint32 SPELL_DARK_SHIELD = 65874;

inline constexpr uint32 NPC_CONCENTRATED_LIGHT = 34630;
inline constexpr uint32 NPC_CONCENTRATED_DARK = 34628;

enum class TwinColour : uint8
{
    None,
    Light,
    Dark
};

enum class TwinCamp : uint8
{
    Staging,
    Light,
    Dark
};

enum class TwinEssenceReason : uint8
{
    None,
    Tank,
    Stack,
    Soak,
    Hold,
    Vortex
};

struct TwinEssenceWant
{
    TwinColour colour = TwinColour::None;
    TwinEssenceReason reason = TwinEssenceReason::None;
};

enum class TwinTankRole : uint8
{
    None,
    Fjola,
    Eydis,
    Both
};

enum class TwinStandRole : uint8
{
    None,
    Tank,
    Stack,
    Soak
};

struct TwinStand
{
    TwinStandRole role = TwinStandRole::None;
    Position spot;
};

inline constexpr float TWIN_STAND_PARK = 1.0f;
inline constexpr float TWIN_STAND_UNPARK = 2.5f;
inline constexpr float TWIN_STACK_MELEE_REACH = 10.0f;

Unit* GetFjola(PlayerbotAI* botAI);
Unit* GetEydis(PlayerbotAI* botAI);
bool IsTwinAttackable(Unit* twin);

TwinColour TwinColourOf(Unit* twin);
TwinColour EssenceOf(Unit* unit);
TwinColour OtherColour(TwinColour colour);

bool HasLightEssence(Unit* unit);
bool HasDarkEssence(Unit* unit);

Unit* GetTwinCastingPact(PlayerbotAI* botAI);
Unit* GetShieldedTwin(PlayerbotAI* botAI);
Creature* ResolveAlive(PlayerbotAI* botAI, ObjectGuid guid);
}

#endif
