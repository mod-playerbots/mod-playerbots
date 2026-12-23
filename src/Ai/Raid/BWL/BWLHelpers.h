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
    // Ranged bots keep this far from a Wyrmguard that does not attack them.
    constexpr float WYRMGUARD_SAFE_DISTANCE = 16.0f;
    // How often a bot refreshes the Wyrmguard tanks and owners (ms).
    constexpr uint32 WYRMGUARD_OWNERS_INTERVAL_MS = 500;
    // The foot of Ebonroc's ramp: the turning point of his route (waypoints 857800).
    constexpr float EBONROC_RAMP_FOOT_X = -7414.41f;
    constexpr float EBONROC_RAMP_FOOT_Y = -963.30f;
    constexpr float EBONROC_RAMP_FOOT_Z = 466.54f;
    // No bot opens on the pack unless Ebonroc walks up his route at least this far from the foot.
    constexpr float EBONROC_PULL_CLEARANCE = 20.0f;
    // His route goes from the top down to the foot and back up to the top (waypoint_data).
    constexpr uint32 EBONROC_WAYPOINT_FOOT = 7;
    constexpr uint32 EBONROC_WAYPOINT_TOP = 13;
    // A held Wyrmguard is pulled back until it is this far from the foot: aggro 23 yd, reach 7.83 yd and a margin.
    constexpr float WYRMGUARD_PULL_BACK_DISTANCE = 45.0f;
    // An owner taunts its Wyrmguard as soon as it is this close (the taunt reaches 30 yd).
    constexpr float WYRMGUARD_TAKE_RANGE = 28.0f;
    // The tank walks to this far past WYRMGUARD_PULL_BACK_DISTANCE from the foot, so that the pack ends beyond it.
    constexpr float WYRMGUARD_PULL_BACK_REACH = 10.0f;
    // The off-tanks go to their stations while the leader is this close to the foot of Ebonroc's ramp.
    constexpr float WYRMGUARD_STATION_LEADER_RANGE = 110.0f;
    // The leader is on the pack's floor within this Z of the foot: the ramp is 10.6 yd above, a group below 16.6.
    constexpr float WYRMGUARD_FLOOR_TOLERANCE = 12.0f;
    // A station is this far to the side of the point where the pull back ends, so that the Wyrmguards arrive within
    // taunt reach of both off-tanks.
    constexpr float WYRMGUARD_STATION_SIDE = 10.0f;
    constexpr float WYRMGUARD_STATION_RADIUS = 3.0f;
    // The take bound: a Wyrmguard that stays out of taunt reach this long after the tag is fetched.
    constexpr uint32 WYRMGUARD_STATION_TAKE_BOUND_MS = 8 * IN_MILLISECONDS;
    // The pack reads as unengaged until the tag lands (0.6 s) and the formation joins, so holds stay this long.
    constexpr uint32 WYRMGUARD_TAG_FLIGHT_GRACE_MS = 2 * IN_MILLISECONDS;
    // The main tank waits by the puller: its point is at least this far from the foot (Ebonroc's aggro 23 yd, plus 2)
    // and this far from every pack home and Krixix (the aggro of a bot tank on the move 24.7 yd, plus 2).
    constexpr float EBONROC_WAIT_CLEARANCE = 25.0f;
    constexpr float WYRMGUARD_WAIT_CLEARANCE = 26.7f;
    // The pull back line (55 yd), plus War Stomp and melee reach of a Wyrmguard on it (23 yd), plus 2 yd.
    constexpr float WYRMGUARD_RAID_WAIT_DISTANCE = 80.0f;
    // Seen from the foot, the hall has floor for both stations and the raid's line within 18 degrees of 122 degrees
    // (navmesh: 102 to 141).
    constexpr float WYRMGUARD_HALL_ANGLE = 122.0f * static_cast<float>(M_PI) / 180.0f;
    constexpr float WYRMGUARD_HALL_SECTOR = 18.0f * static_cast<float>(M_PI) / 180.0f;
    // The leader is at the pack within this distance of its middle (a hunter's longest tag, 41 yd, plus the spread).
    constexpr float WYRMGUARD_CALL_LEADER_RANGE = 50.0f;
    // A state holds this long before it is called, calls are this far apart (also two refusals of one command), and a
    // leader away this long starts again.
    constexpr uint32 WYRMGUARD_CALL_SETTLE_MS = 1 * IN_MILLISECONDS;
    constexpr uint32 WYRMGUARD_CALL_GAP_MS = 5 * IN_MILLISECONDS;
    constexpr uint32 WYRMGUARD_CALL_REENTRY_MS = 5 * IN_MILLISECONDS;

    // What the main tank tells the leader before the pull.
    enum class WyrmguardEbonrocCall : uint8
    {
        None,
        // Ebonroc can reach the pack.
        Wait,
        // Ebonroc is clear but an off-tank is not at its station.
        Position,
        // Ebonroc is clear and both stations are taken.
        Clear
    };

    bool IsActiveSuppressionDeviceInRange(GameObject const* go, Player const* bot);
    bool AreRazorgoreEggsAlive(PlayerbotAI* botAI);
    bool IsRazorgoreOffTank(Player* bot);
    bool IsNonBABotNearPosition(Player const* bot, Position const& position, float distance);
    bool IsCorruptedWhelp(Unit const* unit);
    bool IsPackWyrmguard(Unit const* unit);
    std::vector<Unit*> GetWyrmguardAttackers(PlayerbotAI* botAI, bool packOnly = true);
    // The owner of each Wyrmguard in combat, a guid pair so that a value can keep it from tick to tick.
    struct WyrmguardOwnerGuids
    {
        ObjectGuid wyrmguard;
        ObjectGuid owner;
    };
    using WyrmguardOwners = std::vector<std::pair<Unit*, Player*>>;

    // Only the value "bwl wyrmguard owners" calls this.
    std::vector<WyrmguardOwnerGuids> CalculateWyrmguardOwners(PlayerbotAI* botAI);
    // The group scan: only the value "bwl wyrmguard tanks" calls this, with its last result. The bot tanks are in the
    // module's tank order (main tank, then the assist tanks); the first three own the slots.
    std::vector<ObjectGuid> CalculateWyrmguardTanks(PlayerbotAI* botAI, std::vector<ObjectGuid> const& previous);
    // The first bot tank that is alive in tank order: the main tank, unless that one is a human or dead.
    Player* GetWyrmguardMainTank(PlayerbotAI* botAI);
    // The angle from the foot of Ebonroc's ramp to the leader at the start of the pack fight (to the leader now before
    // it), or to the bot if it has none, kept where the hall has floor.
    float GetWyrmguardPullBackAngle(PlayerbotAI* botAI);
    // The station of an off-tank: beside the point where the pull back ends. False for slot 0 and for a bot that is
    // not an owner.
    bool GetWyrmguardStation(PlayerbotAI* botAI, Position& station);
    // The direction out to the side of an off-tank, at right angles to the line from the foot to the leader. sign is +1
    // for slot 1 and -1 for slot 2.
    bool GetWyrmguardSideAngle(PlayerbotAI* botAI, float& angle, float* sign = nullptr);
    // True while an off-tank must stay at its station: out of combat before the pull, and while its own Wyrmguard is
    // not on a tank yet or on the puller or its pet, for the take bound at most.
    bool IsWyrmguardStationActive(PlayerbotAI* botAI);
    // Both off-tanks in the map stand at their stations. One that is dead, in combat or released does not count.
    bool AreWyrmguardStationsTaken(PlayerbotAI* botAI);
    // True for an unengaged pack Wyrmguard or Krixix while Ebonroc can reach the pack: no bot opens on it.
    bool IsWyrmguardTagHeld(PlayerbotAI* botAI, Unit const* target);
    // The target that the commanded action "attack my target", "tank attack chat shortcut" (the master's target) or
    // "pull rti target" will use, or null.
    Unit* GetWyrmguardCommandTarget(PlayerbotAI* botAI, std::string const& actionName);
    // Ebonroc is dead or gone, or walks up his ramp clear of the foot, so that a pull may start.
    bool IsEbonrocClearForPull(Player* bot);
    // A held "pull my target" of the bot, so that the multiplier drops the command that the refusal answered.
    void NoteWyrmguardHeldPull(PlayerbotAI* botAI, Unit const* target);
    // True while that note is younger than the action expiry and its target is still held.
    bool HasWyrmguardHeldPull(PlayerbotAI* botAI);
    // The call that the main tank owes the leader now, or None. Only this and NoteWyrmguardEbonrocCall write the
    // bookkeeping of the calls.
    WyrmguardEbonrocCall GetDueWyrmguardEbonrocCall(PlayerbotAI* botAI);
    void NoteWyrmguardEbonrocCall(PlayerbotAI* botAI, WyrmguardEbonrocCall call);
    // True when this refusal is the first to the requester for the commanded action within WYRMGUARD_CALL_GAP_MS, so
    // that one command gets one answer from the raid.
    bool NoteWyrmguardRefusal(PlayerbotAI* botAI, Player const* requester, std::string const& actionName);
    // The distance from the foot that the bot does not follow the leader nearer than, or 0 for none.
    float GetWyrmguardWaitLine(PlayerbotAI* botAI);
    // Where the bot waits for the pull, or false: see the definition. The bot walks there and does not follow.
    bool GetWyrmguardWaitPoint(PlayerbotAI* botAI, Position& point, bool ignoreStay = false);
    // The wait point ends with the tag, and the leader is still at the pack then: the bot does not follow him there
    // during the DPS hold.
    bool IsWyrmguardFollowHeld(PlayerbotAI* botAI);
    // A direct command (follow, go, summon, flee) releases the bot from its station, wait point and follow hold until
    // the fight ends.
    void NoteWyrmguardRelease(PlayerbotAI* botAI);
    bool IsWyrmguardReleased(PlayerbotAI* botAI);
    // The main tank is out of combat after the tag and its wait line still holds: no follow, assist or reach.
    bool IsWyrmguardMainTankWaiting(PlayerbotAI* botAI);
    Unit* FindWyrmguardToPullBack(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(Player* bot, WyrmguardOwners const& owners);
    Unit* GetWyrmguardKillTarget(std::vector<Unit*> const& wyrmguards);
    WyrmguardOwners GetWyrmguardOwners(PlayerbotAI* botAI);
    bool IsAssignedToOtherTank(Player* bot, Unit const* wyrmguard, WyrmguardOwners const& owners);
    // Writes what the bot sees of the pack fight to the state of the instance. Only the action
    // "bwl death talon wyrmguard track" calls it, while IsWyrmguardTrackingDue sees a difference.
    bool IsWyrmguardTrackingDue(PlayerbotAI* botAI);
    void TrackWyrmguardPack(PlayerbotAI* botAI);
    bool IsWyrmguardPullTagged(PlayerbotAI* botAI);
    // The raid left the pack: no pack fight runs and the leader is out of the station range, so the state of the
    // instance (marks, pull angle, calls, releases) is stale.
    bool IsWyrmguardInstanceStale(PlayerbotAI* botAI);
    // Drops the stale state of the instance and the Skull that this module set. Returns true when it dropped one.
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
