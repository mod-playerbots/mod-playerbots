/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLHELPERS_H
#define PLAYERBOTS_BWLHELPERS_H

#include "Player.h"
#include "PlayerbotAI.h"
#include <utility>
#include <vector>

namespace BlackwingLairHelpers
{
    enum class BlackwingLairSpells : uint32
    {
        // General
        SPELL_ONYXIA_SCALE_CLOAK = 22683,

        // Razorgore the Untamed
        SPELL_MINDCONTROL = 19832,

        // Vaelastrasz the Corrupt
        SPELL_BURNING_ADRENALINE = 18173,

        // Ebonroc
        SPELL_SHADOW_OF_EBONROC = 23340,

        // Chromaggus
        SPELL_BROOD_AFFLICTION_BRONZE = 23170,
        SPELL_HOURGLASS_SAND = 23645,

        // Nefarian
        SPELL_WILD_MAGIC = 23410,
        SPELL_CORRUPTED_HEALING = 23401,

        // Death Talon Wyrmguard
        SPELL_RED_BROOD_POWER = 22283,
        SPELL_BLUE_BROOD_POWER = 22285,
        SPELL_BRONZE_BROOD_POWER = 22286,
        SPELL_GREEN_BROOD_POWER = 22288,

        // Priest talent and glyph
        SPELL_EMPOWERED_RENEW_R1 = 63534,
        SPELL_EMPOWERED_RENEW_R2 = 63542,
        SPELL_EMPOWERED_RENEW_R3 = 63543,
        SPELL_GLYPH_OF_POWER_WORD_SHIELD = 55672
    };

    enum class BlackwingLairGameObjects : uint32
    {
        // General
        GO_SUPPRESSION_DEVICE = 179784,

        // Razorgore the Untamed
        GO_BLACK_DRAGON_EGG = 177807
    };

    enum class BlackwingLairNPCs : uint32
    {
        // Broodlord Lashlayer
        NPC_CORRUPTED_RED_WHELP = 14022,
        NPC_CORRUPTED_GREEN_WHELP = 14023,
        NPC_CORRUPTED_BLUE_WHELP = 14024,
        NPC_CORRUPTED_BRONZE_WHELP = 14025,

        // Nefarian
        NPC_CORRUPTED_FIRE_NOVA_TOTEM = 14662,
        NPC_CORRUPTED_STONESKIN_TOTEM = 14663,
        NPC_CORRUPTED_HEALING_TOTEM = 14664,
        NPC_CORRUPTED_WINDFURY_TOTEM = 14666,

        // Nefarian phase 3
        NPC_BONE_CONSTRUCT = 14605,

        // Black drakes and Chromaggus
        NPC_FIREMAW = 11983,
        NPC_FLAMEGOR = 11981,
        NPC_EBONROC = 14601,
        NPC_CHROMAGGUS = 14020,

        // Trash
        NPC_DEATH_TALON_WYRMGUARD = 12460,
        NPC_MASTER_ELEMENTAL_SHAPER_KRIXIX = 14401
    };

    constexpr uint32 BWL_MAP_ID = 469;
    constexpr float BROODLORD_SAFE_DISTANCE = 18.0f;
    // War Stomp reaches 15 yd and melee on a Wyrmguard stands up to 7.83 yd from its center.
    constexpr float WYRMGUARD_SPREAD_DISTANCE = 23.0f;
    constexpr float WYRMGUARD_SAFE_DISTANCE = 16.0f;
    constexpr uint32 WYRMGUARD_OWNERS_INTERVAL_MS = 500;
    // The foot of Ebonroc's ramp: the turning point of his route (waypoints 857800).
    constexpr float EBONROC_RAMP_FOOT_X = -7414.41f;
    constexpr float EBONROC_RAMP_FOOT_Y = -963.30f;
    constexpr float EBONROC_RAMP_FOOT_Z = 466.54f;
    constexpr float EBONROC_PULL_CLEARANCE = 20.0f;
    // His route goes from the top down to the foot and back up to the top (waypoint_data).
    constexpr uint32 EBONROC_WAYPOINT_FOOT = 7;
    constexpr uint32 EBONROC_WAYPOINT_TOP = 13;
    // From the foot: Ebonroc's aggro (23 yd), the melee reach (7.83 yd) and a margin.
    constexpr float WYRMGUARD_PULL_BACK_DISTANCE = 45.0f;
    // The taunt reaches 30 yd.
    constexpr float WYRMGUARD_TAKE_RANGE = 28.0f;
    // The tank walks this far past WYRMGUARD_PULL_BACK_DISTANCE, so that the pack ends beyond it.
    constexpr float WYRMGUARD_PULL_BACK_REACH = 10.0f;
    constexpr float WYRMGUARD_STATION_LEADER_RANGE = 110.0f;
    // Other floors lie in the same 2D range. In Z from the foot, the ramp (10.6 yd above) counts as the pack's floor,
    // and a group on the floor 16.6 yd below does not.
    constexpr float WYRMGUARD_FLOOR_TOLERANCE = 12.0f;
    // To the side of the end of the pull back: the Wyrmguards arrive within taunt reach of both off-tanks.
    constexpr float WYRMGUARD_STATION_SIDE = 10.0f;
    constexpr float WYRMGUARD_STATION_RADIUS = 3.0f;
    // The tank fetches a Wyrmguard that is still out of taunt reach this long after the tag.
    constexpr uint32 WYRMGUARD_STATION_TAKE_BOUND_MS = 8 * IN_MILLISECONDS;
    // A ranged tag puts the leader in combat at the cast, the pack only when it lands (0.6 s) and the formation joins.
    // The bots keep waiting for this long, so that the tag does not end the wait.
    constexpr uint32 WYRMGUARD_TAG_FLIGHT_GRACE_MS = 2 * IN_MILLISECONDS;
    // The main tank's wait point, from the foot (Ebonroc's aggro 23 yd, plus 2) and from every pack home and Krixix
    // (their aggro on a bot tank on the move 24.7 yd, plus 2).
    constexpr float EBONROC_WAIT_CLEARANCE = 25.0f;
    constexpr float WYRMGUARD_WAIT_CLEARANCE = 26.7f;
    // The end of the pull back (55 yd), War Stomp and melee reach of a Wyrmguard there (23 yd), plus 2.
    constexpr float WYRMGUARD_RAID_WAIT_DISTANCE = 80.0f;
    // Seen from the foot, the hall has floor for both stations and the raid's line within 18 degrees of 122 degrees
    // (navmesh: 102 to 141).
    constexpr float WYRMGUARD_HALL_ANGLE = 122.0f * static_cast<float>(M_PI) / 180.0f;
    constexpr float WYRMGUARD_HALL_SECTOR = 18.0f * static_cast<float>(M_PI) / 180.0f;
    // From the middle of the pack: a hunter's longest tag (41 yd) plus the spread.
    constexpr float WYRMGUARD_CALL_LEADER_RANGE = 50.0f;
    constexpr uint32 WYRMGUARD_CALL_SETTLE_MS = 1 * IN_MILLISECONDS;
    constexpr uint32 WYRMGUARD_CALL_GAP_MS = 5 * IN_MILLISECONDS;
    constexpr uint32 WYRMGUARD_CALL_REENTRY_MS = 5 * IN_MILLISECONDS;

    // What the main tank tells the leader before the pull.
    enum class WyrmguardEbonrocCall : uint8
    {
        None,
        // Ebonroc can reach the pack.
        Wait,
        // An off-tank is not at its station.
        Position,
        Clear
    };

    bool IsActiveSuppressionDeviceInRange(GameObject const* go, Player const* bot);
    bool AreRazorgoreEggsAlive(PlayerbotAI* botAI);
    bool IsRazorgoreOffTank(Player* bot);
    bool IsNonBABotNearPosition(Player const* bot, Position const& position, float distance);
    bool IsCorruptedWhelp(Unit const* unit);
    bool IsPackWyrmguard(Unit const* unit);
    std::vector<Unit*> GetWyrmguardAttackers(PlayerbotAI* botAI, bool packOnly = true);
    // GUIDs, so that a value can keep the pair from tick to tick.
    struct WyrmguardOwnerGuids
    {
        ObjectGuid wyrmguard;
        ObjectGuid owner;
    };
    using WyrmguardOwners = std::vector<std::pair<Unit*, Player*>>;

    // Only the value "bwl wyrmguard owners" calls this.
    std::vector<WyrmguardOwnerGuids> CalculateWyrmguardOwners(PlayerbotAI* botAI);
    // Only the value "bwl wyrmguard tanks" calls this, with its last result. The main tank comes first, then the assist
    // tanks, bots only. The first three own the slots.
    std::vector<ObjectGuid> CalculateWyrmguardTanks(PlayerbotAI* botAI, std::vector<ObjectGuid> const& previous);
    // The first bot tank that is alive, in tank order.
    Player* GetWyrmguardMainTank(PlayerbotAI* botAI);
    // The angle from the foot to the leader, kept where the hall has floor. It is locked during the pack fight, so
    // that the stations stay put.
    float GetWyrmguardPullBackAngle(PlayerbotAI* botAI);
    // Only the off-tanks, slots 1 and 2, have a station and a side. sign is +1 for slot 1 and -1 for slot 2.
    bool GetWyrmguardStation(PlayerbotAI* botAI, Position& station);
    bool GetWyrmguardSideAngle(PlayerbotAI* botAI, float& angle, float* sign = nullptr);
    // An off-tank waits at its station until its Wyrmguard is on it, dead, on neither the puller nor the main tank, or
    // still out of taunt reach after WYRMGUARD_STATION_TAKE_BOUND_MS.
    bool IsWyrmguardStationActive(PlayerbotAI* botAI);
    // An off-tank that is dead, in combat or released does not count.
    bool AreWyrmguardStationsTaken(PlayerbotAI* botAI);
    // No bot opens on the pack or Krixix by itself while Ebonroc can reach it. The player's `attack` and `pull` pass.
    bool IsWyrmguardTagHeld(PlayerbotAI* botAI, Unit const* target);
    // The living unit that the player told the bot to attack, also while it is not the bot's target.
    Unit* GetAttackOrderTarget(PlayerbotAI* botAI);
    // The same, only for the pack and Krixix and only while it is the bot's target.
    Unit* GetWyrmguardAttackOrder(PlayerbotAI* botAI);
    bool IsWyrmguardTankOrderedAway(PlayerbotAI* botAI);
    bool IsEbonrocClearForPull(Player* bot);
    // The call that the main tank owes the leader now. Not a pure read: it also notes what the main tank sees.
    WyrmguardEbonrocCall GetDueWyrmguardEbonrocCall(PlayerbotAI* botAI);
    void NoteWyrmguardEbonrocCall(PlayerbotAI* botAI, WyrmguardEbonrocCall call);
    // The bot does not follow the leader nearer to the foot than this. 0 for no line.
    float GetWyrmguardWaitLine(PlayerbotAI* botAI);
    // The main tank waits by the puller, the others on the raid's line. A bot nearer to the foot than its line stays
    // where it is.
    bool GetWyrmguardWaitPoint(PlayerbotAI* botAI, Position& point, bool ignoreStay = false);
    // The wait point ends with the tag, but the leader is still at the pack then: no follow during the DPS hold.
    bool IsWyrmguardFollowHeld(PlayerbotAI* botAI);
    // `follow`, `go`, `summon` and `flee` release the bot from its station, wait point and follow hold until the fight
    // ends, the pack is dead or the leader leaves. `attack` on the pack or Krixix does while that target is current.
    void NoteWyrmguardRelease(PlayerbotAI* botAI);
    bool IsWyrmguardReleased(PlayerbotAI* botAI);
    bool IsWyrmguardMainTankWaiting(PlayerbotAI* botAI);
    Unit* FindWyrmguardToPullBack(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(Player* bot, WyrmguardOwners const& owners);
    Unit* GetWyrmguardKillTarget(std::vector<Unit*> const& wyrmguards);
    WyrmguardOwners GetWyrmguardOwners(PlayerbotAI* botAI);
    bool IsAssignedToOtherTank(Player* bot, Unit const* wyrmguard, WyrmguardOwners const& owners);
    bool IsWyrmguardTrackingDue(PlayerbotAI* botAI);
    // Writes the state of the instance: only the action "bwl death talon wyrmguard track" calls this.
    void TrackWyrmguardPack(PlayerbotAI* botAI);
    bool IsWyrmguardPullTagged(PlayerbotAI* botAI);
    // The raid left the pack, so the marks, the pull angle, the calls and the releases are stale.
    bool IsWyrmguardInstanceStale(PlayerbotAI* botAI);
    bool ResetWyrmguardInstance(PlayerbotAI* botAI);
    std::vector<Unit*> GetEngagedPackWyrmguards(Player* bot);
    bool IsWyrmguardHoldActive(PlayerbotAI* botAI);
    bool IsWyrmguardTankHolding(PlayerbotAI* botAI);
    Unit* FindWyrmguardToMoveAwayFrom(PlayerbotAI* botAI);
    Unit* FindWyrmguardToSpreadFrom(PlayerbotAI* botAI, Unit const* wyrmguard);
    bool AreWyrmguardsHeldAndSpread(PlayerbotAI* botAI, std::vector<Unit*> const& wyrmguards);
    bool IsNearWyrmguardPack(Player const* bot);
    bool MarkWyrmguards(PlayerbotAI* botAI);
    std::vector<Unit*> GetUnengagedDrakes(Player* bot);
    bool IsStepTowardsDrake(Player const* bot, std::vector<Unit*> const& drakes, float x, float y);
    bool IsCorruptedTotemEntry(uint32 entry);
    bool IsCorruptedTotem(Unit const* unit);
    Unit* FindCorruptedTotem(PlayerbotAI* botAI);
    bool IsBoneConstruct(Unit const* unit);
    bool HasBoneConstructAttacker(PlayerbotAI* botAI);
}

#endif
