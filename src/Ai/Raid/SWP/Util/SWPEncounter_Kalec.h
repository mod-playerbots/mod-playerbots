/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERKALEC_H
#define PLAYERBOTS_SWPENCOUNTERKALEC_H

#include "ObjectGuid.h"
#include "Position.h"
#include "SWPShared.h"
#include <array>
#include <limits>
#include <optional>
#include <unordered_map>

class Player;
class PlayerbotAI;
class Unit;

namespace SwpHelpers
{

// The Spectral Realm is on the same map as the surface, 128 yd below it, kept apart only by
// invisibility, which a grid search ignores. One 2D search around Kalecgos's spawn point finds both
// the dragon and humanoid. This radius easily covers the whole encounter area.
inline constexpr float KALECGOS_UNIT_SEARCH_RADIUS = 50.0f;
inline constexpr uint32 KALECGOS_UNIT_CACHE_INTERVAL_MS = 1000;

inline constexpr uint8 KALECGOS_INVALID_GROUP = std::numeric_limits<uint8>::max();
// The most tanks included in the rift rotation: the main tank, then assistant tanks. Three are
// recommended; any more and tanks will spend too long on the surface. TBC content never needs more
// than three tanks, but this code supports up to four. If a player is insane and brings more than
// four tanks, the excess tanks will not enter rifts unless blasted.
inline constexpr uint8 KALECGOS_MAX_ROTATION_TANKS = 4;
// Non-tank bots are sorted into this many groups, with decursers and healers spread evenly.
inline constexpr uint8 KALECGOS_GROUP_COUNT = 4;

// Rotation tanks move inside this arc in front of Kalecgos until they hold him, so that they can
// taunt him without turning him toward the raid.
inline constexpr float KALECGOS_TANK_FRONT_ARC = static_cast<float>(M_PI) / 2.0f;
// Spectral Blast hits everyone else within 10 yd of the blasted player's center, pets included.
inline constexpr float KALECGOS_SPECTRAL_BLAST_HAZARD_RADIUS = 10.0f;
// ...But there isn't really enough room to spread out that far, so the spread is limited to 6 yd.
inline constexpr float KALECGOS_RANGED_SPREAD_CLEARANCE =
    KALECGOS_SPECTRAL_BLAST_HAZARD_RADIUS - 4.0f;
// Ranged bots open the fight on a circle of this radius around KALECGOS_INITIAL_RANGED_POSITION.
inline constexpr float KALECGOS_INITIAL_RANGED_RADIUS = 10.0f;

// A rift lasts 15s after the Spectral Blast that opens it.
inline constexpr uint32 SPECTRAL_RIFT_ACTIVE_WINDOW_MS = 15 * IN_MILLISECONDS;
// Exhaustion must end this long before the rift does for a bot to attempt to enter it (delay for
// AI ticks and latency).
inline constexpr int32 SPECTRAL_RIFT_ENTRY_MARGIN_MS = 200;
inline constexpr float SPECTRAL_RIFT_SEARCH_RADIUS = 75.0f;
inline constexpr uint32 SPECTRAL_RIFT_CACHE_INTERVAL_MS = 200;
// Anything under Z 50 is treated as being in the Spectral Realm, the same test the core uses in
// Spectral Blast's target filter.
inline constexpr float SPECTRAL_REALM_MAX_Z = 50.0f;

// Rogues, mages, and paladins clear Arcane Buffet with an immunity at this many stacks.
inline constexpr uint8 KALECGOS_ARCANE_BUFFET_CLEAR_STACKS = 8;
// Curse of Boundless Agony doubles its tick damage every 5s and, when removed or expired, bounces
// to another player. Decursers wait until this much time is left on the curse to remove it.
inline constexpr int32 KALECGOS_DISPEL_REMAINING_MS = 15 * IN_MILLISECONDS;

// How long assist tanks hold off on attacking after the pull.
inline constexpr uint32 KALECGOS_PULL_THREAT_SUPPRESSION_MS = 5 * IN_MILLISECONDS;
// Both bosses gain Crazed Rage (+attack speed and +physical damage) as soon as one hits 10% health.
inline constexpr float KALECGOS_ENRAGE_HEALTH_PCT = 10.0f;
// The first boss under this health triggers the health comparison raid message.
inline constexpr float KALECGOS_CALL_HEALTH_PCT = 15.0f;
// If the higher-health boss is at this health or more, DPS on the lower-health boss is held until
// the higher is under KALECGOS_CALL_HEALTH_PCT, so the bosses hit 10% concurrently.
inline constexpr float KALECGOS_GAP_HOLD_HEALTH_PCT = 20.0f;
// Kalecgos's banish at 1% ends his Spectral Blasts, so no more players can enter the Spectral
// Realm. Thus, bots hold DPS on Kalecgos under this health until Sathrovarr is banished.
inline constexpr float KALECGOS_END_HOLD_HEALTH_PCT = 5.0f;

inline Position const KALECGOS_SPAWN_POSITION =          { 1704.220f, 924.758f, 53.161f };
inline Position const KALECGOS_TANK_POSITION =           { 1703.584f, 895.626f, 53.076f };
inline Position const KALECGOS_INITIAL_RANGED_POSITION = { 1704.634f, 938.080f, 53.076f };

enum class KalecgosBoss : uint8
{
    Kalecgos,
    Sathrovarr,
};

// How far the fight has proceeded through the health raid calls.
enum class KalecgosHealthCall : uint8
{
    None,       // neither boss has been called under 15% yet
    FirstUnder, // one boss was called under 15%, but not yet the other boss's health
    GapHold,    // the other boss was at 20% or more, so DPS on the first is held
    Together,   // the other boss was under 20%, or has since dropped under 15%; both are attacked
};

// The message a bot should send now, if any. A bot sends messages only about the boss on its own
// side of the realms, the one a player there could see.
enum class KalecgosCall : uint8
{
    None,
    FirstUnder,         // this boss is under 15%
    OtherHealth,        // this boss's health, and whether to hold DPS on the first boss
    GapHoldRelease,     // this boss is under 15%, so attack the first boss again
    EndHold,            // Kalecgos is under 5%; stop attacking him until Sathrovarr is banished
    SathrovarrBanished, // Sathrovarr is banished; finish Kalecgos
};

enum class KalecgosDpsHold : uint8
{
    None,
    HealthGap, // DPS stops on the first boss under 15% until the other is under 15% too
    End,       // DPS stops on Kalecgos under 5% until Sathrovarr is banished
};

bool IsExhausted(Player* player);
bool IsInSpectralRealm(Player* player);
bool IsKalecgosDecurser(Player* player);
bool EnsureKalecgosRaidAssignments(Player* player);
bool UpdateKalecgosEncounterState(Player* player);
Player* FindKalecgosDesignatedTank(Player* player);
Player* GetKalecgosDesignatedTank(Player* player);
ObjectGuid FindKalecgosSpectralRiftGuid(Player* bot);
GuidVector FindKalecgosUnitGuids(Player* bot);
Creature* GetKalecgosUnit(Player* player, SwpNpcs npc);
bool IsInFrontOfKalecgos(Player* bot, Unit* kalecgos);
Position GetKalecgosFrontPosition(Unit* kalecgos);
bool CanDesignatedTankTauntKalecgos(Player* bot, Unit* kalecgos);
bool ShouldEnterKalecgosRift(Player* bot);
void RecordSpectralBlastTarget(Player* player, PlayerbotAI* announcerAI);
void RecordSpectralRealmEnter(Player* player);
Position GetKalecgosInitialRangedSlot(Player* bot);
Unit* FindSathrovarr(Player* bot);
Unit* GetKalecgosSideBoss(Player* bot);
KalecgosCall GetDueKalecgosCall(Player* bot);
KalecgosDpsHold GetKalecgosSideHoldWindow(uint32 instanceId, bool inSpectralRealm);
KalecgosDpsHold GetKalecgosDpsHoldWindow(Player* bot);
KalecgosDpsHold GetKalecgosDpsHold(Player* bot);
bool IsKalecgosPetHoldActive(Player* bot);
bool IsKalecgosAssistTankPullHoldActive(Player* bot);

// Shared encounter state

using KalecgosTankGuids = std::array<ObjectGuid, KALECGOS_MAX_ROTATION_TANKS>;

struct KalecgosEncounterState
{
    std::optional<uint32> encounterStartMs;
    std::optional<uint32> activeRiftOpenedMs;
    uint8 activeRiftGroup = KALECGOS_INVALID_GROUP;
    ObjectGuid blastedPlayerGuid = ObjectGuid::Empty;
    ObjectGuid currentTankGuid = ObjectGuid::Empty;
    ObjectGuid activeRiftOutgoingTankGuid = ObjectGuid::Empty;
    KalecgosHealthCall healthCall = KalecgosHealthCall::None;
    std::optional<KalecgosBoss> firstLowBoss;
    bool endHoldCalled = false;
    bool sathrovarrBanishCalled = false;
    KalecgosTankGuids tankAssignmentGuids{};
    KalecgosTankGuids tankRiftRotationGuids{};
    std::unordered_map<ObjectGuid, uint8> playerToGroup;
    // Spectral Blasts so far. When a group enters a rift, it records the count, so 0 means the
    // group has not entered yet.
    uint32 riftCount = 0;
    std::array<uint32, KALECGOS_GROUP_COUNT> groupLastRiftCounts{};
};

KalecgosEncounterState& KalecgosState(uint32 instanceId);
KalecgosEncounterState* FindKalecgosState(uint32 instanceId);

}

#endif
