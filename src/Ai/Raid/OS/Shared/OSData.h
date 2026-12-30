/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSDATA_H
#define _PLAYERBOT_OSDATA_H

#include "Define.h"
#include <vector>

namespace ObsidianSanctum
{
inline constexpr uint32 OS_MAP_ID = 615;

// must match DATA_* in the core's obsidian_sanctum.h (boss states and object data)
inline constexpr uint32 OS_DATA_SARTHARION = 0;
inline constexpr uint32 OS_DATA_TENEBRON = 1;
inline constexpr uint32 OS_DATA_VESPERON = 2;
inline constexpr uint32 OS_DATA_SHADRON = 3;

namespace NpcId
{
inline constexpr uint32 Sartharion = 28860;
inline constexpr uint32 Tenebron = 30452;
inline constexpr uint32 Shadron = 30451;
inline constexpr uint32 Vesperon = 30449;
inline constexpr uint32 AcolyteOfShadron = 31218;
inline constexpr uint32 AcolyteOfVesperon = 31219;
inline constexpr uint32 DiscipleOfShadron = 30688;
inline constexpr uint32 DiscipleOfVesperon = 30858;
inline constexpr uint32 TwilightWhelp = 30890;
inline constexpr uint32 LavaBlaze = 30643;
inline constexpr uint32 TwilightFissure = 30641;
inline constexpr uint32 FlameTsunami = 30616;
}

namespace SpellId
{
inline constexpr uint32 TwilightShift = 57620;
inline constexpr uint32 TwilightShiftAlt = 57874;
inline constexpr uint32 GiftOfTwilightFire = 58766;
inline constexpr uint32 SartharionBerserk = 61632;
inline constexpr uint32 SartharionFlameBreath = 56908;
inline constexpr uint32 MoltenFury = 60430;
inline constexpr uint32 TwilightTormentSartharion = 58835;
inline constexpr uint32 TwilightTormentVesperon = 57935;
inline constexpr uint32 Misdirection = 34477;
inline constexpr uint32 MisdirectionProc = 35079;
inline constexpr uint32 TricksOfTheTrade = 57934;
inline constexpr uint32 TricksOfTheTradeProc = 59628;
}

namespace GoId
{
inline constexpr uint32 TwilightPortal = 193988;
inline constexpr uint32 NormalPortal = 193989;
}

inline std::vector<uint32> const DRAKE_ENTRIES = {NpcId::Tenebron, NpcId::Shadron, NpcId::Vesperon};

inline std::vector<uint32> const OFFTANK_PICKUP_ENTRIES = {NpcId::LavaBlaze, NpcId::TwilightWhelp};

inline std::vector<uint32> const TWILIGHT_ADD_ENTRIES = {NpcId::AcolyteOfShadron, NpcId::AcolyteOfVesperon,
                                                         NpcId::DiscipleOfShadron, NpcId::DiscipleOfVesperon};
}

#endif
