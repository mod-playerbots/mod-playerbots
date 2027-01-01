/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYACOMMON_H
#define PLAYERBOTS_ULDFREYACOMMON_H

#include "EncounterHelpers.h"
#include "FreyaState.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <optional>
#include <vector>

namespace UldFreya
{
using namespace RaidRows;

enum UlduarFreyaIds
{
    NPC_SNAPLASHER = 32916,
    NPC_STORM_LASHER = 32919,
    NPC_DETONATING_LASHER = 32918,
    NPC_ANCIENT_WATER_SPIRIT = 33202,
    NPC_ANCIENT_CONSERVATOR = 33203,
    NPC_HEALTHY_SPORE = 33215,
    NPC_EONARS_GIFT = 33228,
    GOBJECT_NATURE_BOMB = 194902,
    SPELL_ATTUNED_TO_NATURE = 62519,

    SPELL_FREYA_GROUND_TREMOR_10 = 62437,
    SPELL_FREYA_GROUND_TREMOR_25 = 62859,

    SPELL_FREYA_SUNBEAM_10 = 62623,
    SPELL_FREYA_SUNBEAM_25 = 62872,

    SPELL_NATURES_FURY_10 = 62589,
    SPELL_NATURES_FURY_25 = 63571,

    NPC_FREYA_IRON_ROOTS = 33088,
    NPC_FREYA_STRENGTHENED_IRON_ROOTS = 33168,
    NPC_FREYA_SUN_BEAM = 33170,
    NPC_FREYA_UNSTABLE_SUN_BEAM = 33050,
    SPELL_IRON_ROOTS_DAMAGE_10 = 62283,
    SPELL_IRON_ROOTS_DAMAGE_25 = 62930,
    SPELL_IRON_ROOTS_FREYA_DAMAGE_10 = 62861,
    SPELL_IRON_ROOTS_FREYA_DAMAGE_25 = 62438,

    SPELL_POTENT_PHEROMONES = 64321,
    SPELL_SPORE_AUTO_GROW = 62559,

    SPELL_ARMY_OF_THE_DEAD = 42650,

    SPELL_HARDENED_BARK_STACK_10 = 62663,
    SPELL_HARDENED_BARK_STACK_25 = 64190,
};

extern const Position ULDUAR_FREYA_TANK_ANCHOR;
inline constexpr float ULDUAR_FREYA_TANK_LEASH = 20.0f;

inline constexpr float ULDUAR_FREYA_HAZARD_SEARCH_RADIUS = 30.0f;

inline constexpr float ULDUAR_FREYA_NATURE_BOMB_BLAST_RADIUS = 10.0f;
inline constexpr float ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS = 11.0f;
inline constexpr float ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS = 13.0f;

inline constexpr float ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS = 8.0f;
inline constexpr float ULDUAR_FREYA_SUN_BEAM_CLEARANCE = 11.0f;

inline constexpr float ULDUAR_FREYA_SPORE_RADIUS = 6.0f;
inline constexpr float ULDUAR_FREYA_SPORE_STAND_RANGE = 4.0f;

inline constexpr float ULDUAR_FREYA_TRIO_SYNC_WINDOW_PCT = 30.0f;
inline constexpr float ULDUAR_FREYA_TRIO_FLOOR_RELEASE_PCT = 15.0f;

inline constexpr float ULDUAR_FREYA_DETONATE_RADIUS = 15.0f;
inline constexpr float ULDUAR_FREYA_LASHER_BAIL_PCT = 15.0f;
inline constexpr float ULDUAR_FREYA_LASHER_PACK_CLEAR = 16.0f;
inline constexpr float ULDUAR_FREYA_LASHER_CAMP_STANDOFF = 18.0f;
inline constexpr float ULDUAR_FREYA_MELEE_LASHER_RANGE = 12.0f;

inline constexpr float ULDUAR_FREYA_SNAPLASHER_KITE_MARGIN = 5.0f;

struct FreyaWave
{
    Unit* gift = nullptr;
    Unit* conservator = nullptr;
    Unit* snaplasher = nullptr;
    Unit* stormLasher = nullptr;
    Unit* waterSpirit = nullptr;
    std::vector<Unit*> lashers;

    std::vector<Unit*> Trio() const;
    bool TrioLocked() const;
    bool TrioReleased() const;
};

struct FreyaView
{
    Unit* freya = nullptr;
    bool tank = false;
    bool heal = false;
    bool melee = false;
    bool rangedDps = false;
    bool dps = false;

    std::optional<std::vector<Unit*>> hostiles;
    std::optional<std::vector<Creature*>> beams;
    std::optional<std::vector<Creature*>> spores;
    std::optional<FreyaWave> wave;
    std::optional<Player*> campAnchor;
    std::optional<Unit*> packFocus;
    std::optional<Unit*> kited;
    std::optional<bool> armyPending;
    std::optional<std::optional<Position>> burnSpot;
};

FreyaView& ViewOf(Player* bot);
void ForgetView(Player* bot);

std::vector<Unit*> const& Hostiles(Player* bot);
Unit* Hostile(Player* bot, uint32 entry);
FreyaWave const& WaveOf(Player* bot);
std::vector<Unit*> const& Lashers(Player* bot);
std::vector<Creature*> const& SunBeams(Player* bot);
bool SunBeamWithin(Player* bot, float range);
std::vector<Creature*> const& Spores(Player* bot);
std::vector<Creature*> CreaturesAround(Player* bot, WorldObject const* from, float range,
                                       std::vector<uint32> const& entries);
std::vector<GameObject*> NatureBombs(Player* bot);

std::vector<Player*> OthersNear(Player* bot, Position const& centre, float radius);
Player* CampAnchor(Player* bot);
Unit* TargetedGift(Player* bot);
bool ChannelsArmy(Player* player);
bool CannotWalk(Player* bot);
}

#endif
