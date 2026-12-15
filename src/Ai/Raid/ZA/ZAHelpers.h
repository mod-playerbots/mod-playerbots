/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZAHELPERS_H
#define PLAYERBOTS_ZAHELPERS_H

#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <array>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Unit;

namespace ZaHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from zulaman.h, matching DungeonEncounter.dbc's encounterIndex.
enum class ZaBosses : uint32
{
    DATA_AKILZON            = 0,
    DATA_NALORAKK           = 1,
    DATA_JANALAI            = 2,
    DATA_HALAZZI            = 3,
    DATA_HEX_LORD_MALACRASS = 4,
    DATA_ZULJIN             = 5,
};

enum class ZaSpells : uint32
{
    // Strange Gong
    SPELL_ZULAMAN_OBJECT_VISUAL     = 45222,

    // Akil'zon <Eagle Avatar>
    SPELL_ELECTRICAL_STORM          = 43648,

    // Nalorakk <Bear Avatar>
    SPELL_BEARFORM                  = 42377,

    // Jan'alai <Dragonhawk Avatar>
    SPELL_FIRE_BOMB_CHANNEL         = 42621,

    // Hex Lord Malacrass
    SPELL_HEX_LORD_WHIRLWIND        = 43442,
    SPELL_HEX_LORD_SPELL_REFLECTION = 43443,
    SPELL_UNSTABLE_AFFLICTION       = 43522,

    // Zul'jin
    SPELL_ZULJIN_WHIRLWIND          = 17207,
    SPELL_GRIEVOUS_THROW            = 43093,
    SPELL_SHAPE_OF_THE_BEAR         = 42594,
    SPELL_SHAPE_OF_THE_EAGLE        = 42606,
    SPELL_SHAPE_OF_THE_LYNX         = 42607,
    SPELL_SHAPE_OF_THE_DRAGONHAWK   = 42608,
    SPELL_CREEPING_PARALYSIS        = 43095,

    // Priest
    SPELL_MASS_DISPEL               = 32375,
};

enum class ZaNpcs : uint32
{
    // Trash
    NPC_AMANI_HEALING_WARD         = 23757,
    NPC_AMANI_PROTECTIVE_WARD      = 23822,

    // Jan'alai <Dragonhawk Avatar>
    NPC_AMANI_DRAGONHAWK_HATCHLING = 23598,
    NPC_AMANISHI_HATCHER           = 23818,
    NPC_FIRE_BOMB                  = 23920,

    // Halazzi <Lynx Avatar>
    NPC_SPIRIT_OF_THE_LYNX         = 24143,
    NPC_CORRUPTED_LIGHTNING_TOTEM  = 24224,

    // Hex Lord Malacrass
    NPC_ALYSON_ANTILLE             = 24240,
    NPC_THURG                      = 24241,
    NPC_SLITHER                    = 24242,
    NPC_LORD_RAADAN                = 24243,
    NPC_GAZAKROTH                  = 24244,
    NPC_FENSTALKER                 = 24245,
    NPC_DARKHEART                  = 24246,
    NPC_KORAGG                     = 24247,
};

enum class ZaObjects : uint32
{
    GO_FREEZING_TRAP = 186669, // Hex Lord Malacrass drops this after siphoning a hunter's soul
    GO_STRANGE_GONG  = 187359,
};

// Shared

inline constexpr uint32 ZA_MAP_ID = 568;
// The bot must be this close to the STRANGE_GONG_POSITION to move to and ring the gong.
inline constexpr float STRANGE_GONG_APPROACH_RADIUS = 30.0f;
// Ringing the gong has two separate parts. Using it causes the ringer to channel Zul'Aman Object
// Visual (45222) for 5s, after which Ritual of Power is cast, setting off the events that start the
// timed run. The gong's swing animation comes from 45222's second effect, which tells the nearest
// gong within 5 yd to play its custom animation (AnimateCustom0). That search subtracts the gong's
// 0.39 yd size, so the ringer must be within about 5.4 yd of the gong's center. But players can use
// the gong from 5.5 yd off the edge of its model, which is 6-to-10 yd from its center depending on
// the side, meaning the gong can be rung without playing the animation. The tl;dr is we ring the
// gong from well inside its interaction distance just for the visual.
inline constexpr float STRANGE_GONG_USE_DISTANCE = 5.0f;
// For Hex Lord Malacrass and Zul'jin. Their Whirlwinds hit everybody within 8 yd, center to center.
inline constexpr float ZA_WHIRLWIND_HAZARD_RADIUS = 8.0f;
// The padding is greater than usual because when a bot can't run straight away from the boss,
// MoveAway has it run the same distance at an angle, so it doesn't get as far from him.
inline constexpr float ZA_WHIRLWIND_CLEARANCE = ZA_WHIRLWIND_HAZARD_RADIUS + 4.0f;
// Distance for the multiplier, which is wider than the avoidance so bots don't run back in.
inline constexpr float ZA_WHIRLWIND_HOLD_DISTANCE = ZA_WHIRLWIND_CLEARANCE + 3.0f;
// Measured from the bot. For the Medicine Man's wards, Halazzi's totem, and Jan'alai's Hatchers.
inline constexpr float ZA_CREATURE_SEARCH_RADIUS = 40.0f;
inline constexpr float ZA_ARRIVAL_DISTANCE = 2.0f;

// The gong's spawn point. The gong never moves or despawns, so a small search radius and a long
// cache interval are enough.
inline Position const STRANGE_GONG_POSITION = { 134.009f, 1642.8f, 42.084f };
inline constexpr float STRANGE_GONG_OBJECT_SEARCH_RADIUS = 5.0f;
inline constexpr uint32 STRANGE_GONG_CACHE_INTERVAL_MS = 10 * IN_MILLISECONDS;

Unit* GetZaBoss(Player* bot, ZaBosses boss);
GuidVector FindStrangeGongGuids(Player* bot);
GameObject* GetStrangeGong(Player* bot);

// Akil'zon <Eagle Avatar>

// Akil'zon casts Electrical Storm every 60s, starting 60s into the encounter.
inline constexpr uint32 AKILZON_STORM_PERIOD_MS = 60 * IN_MILLISECONDS;
// Bots stack on the main tank this long before each cast, then move to the storm's target.
inline constexpr uint32 AKILZON_STORM_LEAD_MS = 5 * IN_MILLISECONDS;
// The storm itself lasts for 8s, but bots stay stacked for 1s after it ends for realism.
inline constexpr uint32 AKILZON_STORM_DURATION_MS = 9 * IN_MILLISECONDS;
// Static Disruption hits everybody within 12 yd of its target, center to center.
inline constexpr float AKILZON_RANGED_SPREAD_DISTANCE = 13.0f;

// Centerish of the platform.
inline Position const AKILZON_TANK_POSITION = { 378.369f, 1407.718f, 74.797f };

bool IsInStormWindow(uint32 startMs);
Player* GetElectricalStormTarget(Player* bot);

// Nalorakk <Bear Avatar>

// Surge hits everybody within 10 yd of its target, center to center.
inline constexpr float NALORAKK_RANGED_SPREAD_DISTANCE = 11.0f;
// Toward the back, down the stairs from his starting position.
inline Position const NALORAKK_TANK_POSITION = { -80.208f, 1324.530f, 40.942f };

bool IsNalorakkInBearForm(Unit* nalorakk);

// Jan'alai <Dragonhawk Avatar>

inline constexpr float JANALAI_PLATFORM_Z = 19.146f;
inline constexpr float JANALAI_RANGED_SPREAD_RADIUS = 15.0f;
// Measured from Jan'alai's tank position, where he teleports for each Fire Bomb event. All bombs
// and the Fire Wall are within 34 yd of it.
inline constexpr float JANALAI_FIRE_BOMB_SEARCH_RADIUS = 35.0f;
inline constexpr float JANALAI_FIRE_BOMB_SAFE_POSITION_SEARCH_RADIUS = 30.0f;
// Fire Bomb (42630) has a 4 yd radius, center to center. The extra 1.5 yd is added for realism as
// standing 4 yd from a Fire Bomb looks very scary, and a human player would not feel safe there.
inline constexpr float JANALAI_FIRE_BOMB_HAZARD_RADIUS = 4.0f;
inline constexpr float JANALAI_FIRE_BOMB_CLEARANCE = JANALAI_FIRE_BOMB_HAZARD_RADIUS + 1.5f;
// The bombs all spawn at once and go off 11s later, so bots have plenty of time to react.
inline constexpr uint32 JANALAI_FIRE_BOMB_CACHE_INTERVAL_MS = 1000;
// Hatchers open more eggs each time, every 5s: 1 egg, then 2, then 3, and so on. There are 20 eggs
// per side. Bloodlust is held until this many Hatchlings are active.
inline constexpr uint32 JANALAI_BLOODLUST_HATCHLING_COUNT = 6;
// Jan'alai hatches every remaining egg at once at 35% HP. If somehow a group killed both sides of
// eggs incrementally and so fast that 6 Hatchlings were never up at a time, then Bloodlust goes out
// at this point. Using 33% accounts for some delay for the hatching event to occur.
inline constexpr float JANALAI_HATCH_ALL_HEALTH_PCT = 33.0f;
// The assist tank ignores Hatchlings until they're this close, measured east-west (along the
// bridges) from Jan'alai's tank position. The narrow bridges to the eggs start 25 yd from it.
// Hatchlings fly at the raid, so this has the tank meet them on the platform around when they get
// to the ranged bots, but also the tank should not run down the bridge and out of healing range.
inline constexpr float JANALAI_HATCHLING_PICKUP_DISTANCE = 35.0f;

// Centerish of the platform.
inline Position const JANALAI_TANK_POSITION = { -33.873f, 1149.571f, 19.146f };
// The safe zone is about the entire reachable platform, minus the destroyed, fenced-off corner and
// the parts that jut out on each side and connect to the bridges to the eggs. The measured area
// is right up against the Fire Wall, but that's fine because the Fire Wall's damage actually comes
// from the same Fire Bomb trigger NPCs so the Fire Bomb avoidance will keep away from the wall too.
inline std::vector<Position> const JANALAI_SAFE_ZONE = {
    Position(-12.576924f, 1131.9163f, JANALAI_PLATFORM_Z),
    Position(-52.068108f, 1132.8198f, JANALAI_PLATFORM_Z),
    Position(-51.508590f, 1158.4890f, JANALAI_PLATFORM_Z),
    Position(-44.008713f, 1168.6125f, JANALAI_PLATFORM_Z),
    Position(-12.115170f, 1167.6681f, JANALAI_PLATFORM_Z)
};

// Measured from Jan'alai's tank position. This covers the whole encounter area, including both egg
// platforms. The farthest egg is 69 yd away, and the far ends of the platforms are 79 yd away.
inline constexpr float JANALAI_ADD_SEARCH_RADIUS = 80.0f;
inline constexpr uint32 JANALAI_ADD_CACHE_INTERVAL_MS = 200;

GuidVector FindJanalaiAddGuids(Player* bot);
std::vector<Unit*> GetJanalaiAdds(Player* bot, ZaNpcs npc);
std::pair<Unit*, Unit*> GetAmanishiHatcherPair(Player* bot);
uint32 CountJanalaiHatchlingsByEntry(Player* bot);
bool IsJanalaiBombing(Unit* janalai);
GuidVector FindFireBombGuids(Player* bot);
std::vector<Unit*> GetFireBombs(Player* bot);
bool IsClearOfFireBombs(std::vector<Unit*> const& bombs, float x, float y);
bool FindSafeStepInJanalaiZone(
    Player* bot, std::vector<Unit*> const& bombs, float& stepX, float& stepY, float& stepZ);

// Halazzi <Lynx Avatar>

// Measured from Halazzi's tank position. The farthest corner of his room is 77 yd from it, so this
// covers the totem wherever he is tanked.
inline constexpr float HALAZZI_TOTEM_SEARCH_RADIUS = 80.0f;
inline constexpr uint32 HALAZZI_TOTEM_CACHE_INTERVAL_MS = 200;

// Right near his starting position.
inline Position const HALAZZI_TANK_POSITION = { 370.733f, 1131.202f, 6.516f };

GuidVector FindCorruptedLightningTotemGuids(Player* bot);
Creature* GetNearestCorruptedLightningTotem(Player* bot);

// Hex Lord Malacrass

// Freezing Trap (43448) stuns everybody within 10 yd of it for 10s, center to center, even though
// its trigger radius is much shorter at 2.5 yd.
inline constexpr float HEX_LORD_FREEZING_TRAP_HAZARD_RADIUS = 10.0f;
inline constexpr float HEX_LORD_FREEZING_TRAP_CLEARANCE =
    HEX_LORD_FREEZING_TRAP_HAZARD_RADIUS + 1.0f;
// Measured from the bot. This is also the distance for the multiplier, which is wider than the
// avoidance so bots don't run back in.
inline constexpr float HEX_LORD_FREEZING_TRAP_SEARCH_RADIUS =
    HEX_LORD_FREEZING_TRAP_CLEARANCE + 5.0f;
inline constexpr uint32 HEX_LORD_FREEZING_TRAP_CACHE_INTERVAL_MS = 200;
// Measured from HEX_LORD_ROOM_CENTER. Both gates of Malacrass's room are shut during the encounter,
// and no part of the room between them is more than 60 yd from its center.
inline constexpr float HEX_LORD_ADD_SEARCH_RADIUS = 65.0f;
inline constexpr uint32 HEX_LORD_ADD_CACHE_INTERVAL_MS = 200;

// Listed in kill order.
inline std::vector<uint32> const HEX_LORD_ADD_ENTRIES = {
    Id(ZaNpcs::NPC_LORD_RAADAN),
    Id(ZaNpcs::NPC_ALYSON_ANTILLE),
    Id(ZaNpcs::NPC_KORAGG),
    Id(ZaNpcs::NPC_DARKHEART),
    Id(ZaNpcs::NPC_FENSTALKER),
    Id(ZaNpcs::NPC_GAZAKROTH),
    Id(ZaNpcs::NPC_THURG),
    Id(ZaNpcs::NPC_SLITHER),
};

inline Position const HEX_LORD_ROOM_CENTER = { 118.0f, 968.0f, 30.6f };

ObjectGuid FindNearbyFreezingTrapGuid(Player* bot);
GameObject* GetNearbyFreezingTrap(PlayerbotAI* botAI);
GuidVector FindHexLordAddGuids(Player* bot);

// Zul'jin

// Zul'jin is in troll form above this, and then takes the form of a new animal every 20%.
inline constexpr float ZULJIN_PHASE_1_HEALTH_PCT = 80.0f;
// Columns of Fire in the dragonhawk phase hit everybody within 4 yd, center to center.
inline constexpr float ZULJIN_DRAGONHAWK_RANGED_SPREAD_DISTANCE = 6.0f;
inline constexpr float ZULJIN_SPREAD_Z = 45.111f;

// Centerish of the platform.
inline Position const ZULJIN_TANK_POSITION = { 120.210f, 705.564f, 45.111f };

// For the eagle phase. 4 Cyclones (Feather Vortexes) chase random raid members at 7 yd/s (player
// run speed) and have a 4 yd radius. They're not really dodgeable as a result, so the approach is
// just to spread ranged out for the Cyclones to have to travel farther and not be able to hit as
// many targets at once.
//
// Ranged are ordered by healers first. The healer positions are centered at (1) the top of the
// stairs leading to Zul'jin's battle area and (2) the bottom of the stairs leading to his starting
// position. The intent is to allow each healer to reach every other bot's position (accordingly,
// every position is within 39 yd of both healer positions).
inline std::array<Position, 8> const ZULJIN_SPREAD_POSITIONS = {{
    // Healer positions.
    Position(120.462f, 728.502f, ZULJIN_SPREAD_Z),
    Position(119.984f, 693.188f, ZULJIN_SPREAD_Z),
    // Ranged DPS positions. Three positions each at opposite ends of the platform.
    Position(94.939f, 713.698f, ZULJIN_SPREAD_Z),
    Position(145.286f, 713.034f, ZULJIN_SPREAD_Z),
    Position(103.869f, 728.703f, ZULJIN_SPREAD_Z),
    Position(135.847f, 728.816f, ZULJIN_SPREAD_Z),
    Position(143.862f, 697.302f, ZULJIN_SPREAD_Z),
    Position(95.618f, 698.439f, ZULJIN_SPREAD_Z)
}};

bool IsZuljinTransforming(Unit* zuljin);
bool GetZuljinSpreadSlotIndex(Player* bot, size_t slotCount, size_t& slotIndex);
uint32 GetZuljinGrievousThrowHealSpellId(PlayerbotAI* botAI);
Player* GetZuljinGrievousThrowHealTarget(PlayerbotAI* botAI);
Player* GetZuljinCreepingParalysisDispelTarget(Player* bot);

// Shared encounter state

struct ZaInstanceState
{
    // Read outside encounters, so ZaResetInstance keeps it.
    EncounterHelpers::InstanceObjectList strangeGong;
    std::optional<uint32> akilzonStormCycleStartMs;
    EncounterHelpers::InstanceObjectList janalaiAdds;
    EncounterHelpers::InstanceObjectList janalaiFireBombs;
    EncounterHelpers::InstanceObjectList halazziTotems;
    EncounterHelpers::InstanceObjectList hexLordAdds;
};

ZaInstanceState& ZaState(uint32 instanceId);
bool ZaResetInstance(uint32 instanceId);

}

#endif
