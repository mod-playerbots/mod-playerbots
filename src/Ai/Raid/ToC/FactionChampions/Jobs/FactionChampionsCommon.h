/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSCOMMON_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSCOMMON_H

#include <array>
#include <iterator>
#include <utility>

#include "Define.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "ToCSharedHelpers.h"

class Creature;
class Unit;

namespace ToCFactionChampionsFight
{
enum class ToCFactionChampions : uint32
{
    NPC_ALLIANCE_DRUID_RESTORATION   = 34469,
    NPC_ALLIANCE_SHAMAN_RESTORATION  = 34470,
    NPC_ALLIANCE_PALADIN_HOLY        = 34465,
    NPC_ALLIANCE_PRIEST_DISCIPLINE   = 34466,
    NPC_HORDE_DRUID_RESTORATION      = 34459,
    NPC_HORDE_SHAMAN_RESTORATION     = 34444,
    NPC_HORDE_PALADIN_HOLY           = 34445,
    NPC_HORDE_PRIEST_DISCIPLINE      = 34447,

    NPC_ALLIANCE_DEATH_KNIGHT        = 34461,
    NPC_ALLIANCE_DRUID_BALANCE       = 34460,
    NPC_ALLIANCE_HUNTER              = 34467,
    NPC_ALLIANCE_MAGE                = 34468,
    NPC_ALLIANCE_PALADIN_RETRIBUTION = 34471,
    NPC_ALLIANCE_PRIEST_SHADOW       = 34473,
    NPC_ALLIANCE_ROGUE               = 34472,
    NPC_ALLIANCE_SHAMAN_ENHANCEMENT  = 34463,
    NPC_ALLIANCE_WARLOCK             = 34474,
    NPC_ALLIANCE_WARRIOR             = 34475,
    NPC_HORDE_DEATH_KNIGHT           = 34458,
    NPC_HORDE_DRUID_BALANCE          = 34451,
    NPC_HORDE_HUNTER                 = 34448,
    NPC_HORDE_MAGE                   = 34449,
    NPC_HORDE_PALADIN_RETRIBUTION    = 34456,
    NPC_HORDE_PRIEST_SHADOW          = 34441,
    NPC_HORDE_ROGUE                  = 34454,
    NPC_HORDE_SHAMAN_ENHANCEMENT     = 34455,
    NPC_HORDE_WARLOCK                = 34450,
    NPC_HORDE_WARRIOR                = 34453,
};

inline constexpr uint32 SPELL_COUNTERSPELL = 2139;
inline constexpr int32 LATE_INTERRUPT_MS = 600;
inline constexpr uint32 SPELL_CYCLONE = 33786;
inline constexpr uint32 SPELL_PVP_TRINKET = 65547;

inline constexpr uint32 SPELL_UNSTABLE_AFFLICTION = 65812;
inline constexpr uint32 SPELL_HELLFIRE = 65816;
inline constexpr uint32 SPELL_HAND_OF_FREEDOM = 68757;
inline constexpr uint32 SPELL_POWER_WORD_SHIELD = 66099;
inline constexpr uint32 SPELL_RENEW = 66177;
inline constexpr uint32 SPELL_RIPTIDE = 66053;
inline constexpr uint32 SPELL_REJUVENATION = 66065;
inline constexpr uint32 SPELL_LIFEBLOOM = 66093;
inline constexpr uint32 SPELL_REGROWTH = 66067;

inline constexpr std::array<uint32, 6> DEATH_COIL_RANKS = {47860, 47859, 27223, 17926, 17925, 6789};

inline constexpr uint32 SPELL_POLYMORPH = 65801;
inline constexpr uint32 SPELL_FEAR = 65809;
inline constexpr uint32 SPELL_PSYCHIC_SCREAM = 65543;
inline constexpr uint32 SPELL_REPENTANCE = 66008;
inline constexpr uint32 SPELL_HAMMER_OF_JUSTICE_HOLY = 66613;
inline constexpr uint32 SPELL_HAMMER_OF_JUSTICE_RET = 66007;
inline constexpr uint32 SPELL_SILENCE = 65542;
inline constexpr uint32 SPELL_STRANGULATE = 66018;
inline constexpr uint32 SPELL_HEX = 66054;
inline constexpr uint32 SPELL_WYVERN_STING = 65877;
inline constexpr uint32 SPELL_BLADESTORM = 65947;
inline constexpr uint32 SPELL_HAND_OF_PROTECTION = 66009;
inline constexpr uint32 SPELL_DIVINE_SHIELD = 66010;
inline constexpr uint32 SPELL_EARTH_SHIELD = 66063;
inline constexpr uint32 SPELL_HEROISM = 65983;
inline constexpr uint32 SPELL_BLOODLUST = 65980;
inline constexpr uint32 SPELL_AVENGING_WRATH = 66011;
inline constexpr uint32 SPELL_BARKSKIN = 65860;

inline constexpr uint32 SPELL_MASS_DISPEL = 32375;

inline constexpr uint32 NPC_GROUNDING_TOTEM = 5925;
inline constexpr uint32 NPC_WINDFURY_TOTEM = 6112;
inline constexpr uint32 NPC_TREMOR_TOTEM = 5913;

struct KillOrderRow
{
    ToCFactionChampions alliance;
    ToCFactionChampions horde;
};

constexpr KillOrderRow KILL_ORDER[] = {
    {ToCFactionChampions::NPC_ALLIANCE_PALADIN_HOLY, ToCFactionChampions::NPC_HORDE_PALADIN_HOLY},
    {ToCFactionChampions::NPC_ALLIANCE_PRIEST_DISCIPLINE, ToCFactionChampions::NPC_HORDE_PRIEST_DISCIPLINE},
    {ToCFactionChampions::NPC_ALLIANCE_SHAMAN_RESTORATION, ToCFactionChampions::NPC_HORDE_SHAMAN_RESTORATION},
    {ToCFactionChampions::NPC_ALLIANCE_DRUID_RESTORATION, ToCFactionChampions::NPC_HORDE_DRUID_RESTORATION},
    {ToCFactionChampions::NPC_ALLIANCE_HUNTER, ToCFactionChampions::NPC_HORDE_HUNTER},
    {ToCFactionChampions::NPC_ALLIANCE_MAGE, ToCFactionChampions::NPC_HORDE_MAGE},
    {ToCFactionChampions::NPC_ALLIANCE_WARLOCK, ToCFactionChampions::NPC_HORDE_WARLOCK},
    {ToCFactionChampions::NPC_ALLIANCE_PRIEST_SHADOW, ToCFactionChampions::NPC_HORDE_PRIEST_SHADOW},
    {ToCFactionChampions::NPC_ALLIANCE_DRUID_BALANCE, ToCFactionChampions::NPC_HORDE_DRUID_BALANCE},
    {ToCFactionChampions::NPC_ALLIANCE_ROGUE, ToCFactionChampions::NPC_HORDE_ROGUE},
    {ToCFactionChampions::NPC_ALLIANCE_DEATH_KNIGHT, ToCFactionChampions::NPC_HORDE_DEATH_KNIGHT},
    {ToCFactionChampions::NPC_ALLIANCE_WARRIOR, ToCFactionChampions::NPC_HORDE_WARRIOR},
    {ToCFactionChampions::NPC_ALLIANCE_PALADIN_RETRIBUTION, ToCFactionChampions::NPC_HORDE_PALADIN_RETRIBUTION},
    {ToCFactionChampions::NPC_ALLIANCE_SHAMAN_ENHANCEMENT, ToCFactionChampions::NPC_HORDE_SHAMAN_ENHANCEMENT},
};

constexpr uint8 NOT_A_CHAMPION = static_cast<uint8>(std::size(KILL_ORDER));

constexpr float CHAMPION_SEARCH_RADIUS = 200.0f;

constexpr float ARENA_FLOOR_RADIUS = 44.0f;

constexpr uint32 SPELL_CHAINS_OF_ICE = 45524;

constexpr uint32 SPELL_DEATH_GRIP = 49576;
constexpr float GRIP_RANGE = 30.0f;

constexpr float GRIP_STAND_DIST = 27.0f;

constexpr float GRIP_MIN_GAIN = 12.0f;

constexpr uint32 GRIP_GUARD_TAIL_MS = 6000;

template <std::size_t N>
uint32 FirstKnownRank(Player* player, std::array<uint32, N> const& ranks)
{
    for (uint32 rank : ranks)
        if (player->HasSpell(rank))
            return rank;

    return 0;
}

uint8 KillRank(uint32 entry);
Creature* AliveCreature(Player* bot, ObjectGuid guid);
bool InControl(Player* player);
float Dist2d(float ax, float ay, float bx, float by);
bool MidJump(Unit* unit);

bool IsFactionChampion(uint32 entry);

bool IsFactionChampionHealer(uint32 entry);

bool IsFactionChampionMelee(uint32 entry);

float FactionChampionsSwingReach(Unit* champion, Unit* victim);

float FactionChampionsStrikeReach(Unit* champion, Unit* victim);

bool FactionChampionsIsPackTank(Player* player);

bool FactionChampionsTrinketReady(Unit* champion);
}

#endif
