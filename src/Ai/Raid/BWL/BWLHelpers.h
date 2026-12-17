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
        NPC_DEATH_TALON_WYRMGUARD = 12460
    };

    constexpr uint32 BWL_MAP_ID = 469;
    constexpr float BROODLORD_SAFE_DISTANCE = 18.0f;
    // War Stomp reaches 15 yd and melee on a Wyrmguard stands up to 7.83 yd from its center.
    constexpr float WYRMGUARD_SPREAD_DISTANCE = 23.0f;
    // Ranged bots keep this far from a Wyrmguard that does not attack them.
    constexpr float WYRMGUARD_SAFE_DISTANCE = 16.0f;
    // How often a bot refreshes the Wyrmguard tanks and owners (ms).
    constexpr uint32 WYRMGUARD_OWNERS_INTERVAL_MS = 500;
    // The foot of Ebonroc's ramp: the last point of his route (waypoints 857800).
    constexpr float EBONROC_RAMP_FOOT_X = -7414.41f;
    constexpr float EBONROC_RAMP_FOOT_Y = -963.30f;
    constexpr float EBONROC_RAMP_FOOT_Z = 466.54f;
    // The puller tags a Wyrmguard only while Ebonroc walks up his route at least this far from the foot.
    constexpr float EBONROC_PULL_CLEARANCE = 20.0f;
    // A held Wyrmguard is pulled back until it is this far from the foot: aggro 23 yd, reach 7.83 yd and a margin.
    constexpr float WYRMGUARD_PULL_BACK_DISTANCE = 45.0f;
    // An owner taunts its Wyrmguard as soon as it is this close (the taunt reaches 30 yd).
    constexpr float WYRMGUARD_TAKE_RANGE = 28.0f;
    // The puller waits at most this long for Ebonroc to walk up his route (a cycle of his is about 50 s), then the
    // request ends with an error to the leader.
    constexpr time_t WYRMGUARD_PULL_WAIT_LIMIT_S = 60;
    // The puller walks to this far past WYRMGUARD_PULL_BACK_DISTANCE from the foot, so that the pack ends beyond it.
    constexpr float WYRMGUARD_PULL_BACK_REACH = 10.0f;
    // The off-tanks go to their stations while the leader is this close to the foot of Ebonroc's ramp.
    constexpr float WYRMGUARD_STATION_LEADER_RANGE = 110.0f;
    // A station is this far to the side of the point where the puller ends the pull back, so that the Wyrmguards
    // arrive within taunt reach of both off-tanks.
    constexpr float WYRMGUARD_STATION_SIDE = 10.0f;
    constexpr float WYRMGUARD_STATION_RADIUS = 3.0f;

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
    Player* GetWyrmguardPuller(PlayerbotAI* botAI);
    // The angle from the foot of Ebonroc's ramp to the leader at the start of the pack fight (to the leader now before
    // it), or to the bot if it has none.
    float GetWyrmguardPullBackAngle(PlayerbotAI* botAI);
    // The station of an off-tank: beside the point where the puller ends the pull back. False for slot 0 and for a bot
    // that is not an owner.
    bool GetWyrmguardStation(PlayerbotAI* botAI, Position& station);
    // The direction out to the side of an off-tank, at right angles to the line from the foot to the leader. sign is +1
    // for slot 1 and -1 for slot 2.
    bool GetWyrmguardSideAngle(PlayerbotAI* botAI, float& angle, float* sign = nullptr);
    // True while an off-tank must stay at its station: out of combat before the pull, and while its own Wyrmguard
    // attacks the puller.
    bool IsWyrmguardStationActive(PlayerbotAI* botAI);
    // The request of the puller has waited WYRMGUARD_PULL_WAIT_LIMIT_S and extraS more for Ebonroc.
    bool IsWyrmguardPullWaitOver(PlayerbotAI* botAI, time_t extraS = 0);
    // A warrior puller that is not in Defensive Stance yet, and the same while the leader is near the live pack.
    bool NeedsWyrmguardPullStance(PlayerbotAI* botAI);
    bool IsWyrmguardPullStanceDue(PlayerbotAI* botAI);
    bool IsWyrmguardPullHeld(PlayerbotAI* botAI, Unit const* target);
    Unit* FindWyrmguardToPullBack(PlayerbotAI* botAI);
    // The puller has cast on the Wyrmguard of its pull request: the tag is out.
    bool IsWyrmguardPullTagged(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(PlayerbotAI* botAI);
    Unit* GetAssignedWyrmguard(Player* bot, WyrmguardOwners const& owners);
    Unit* GetWyrmguardKillTarget(std::vector<Unit*> const& wyrmguards);
    WyrmguardOwners GetWyrmguardOwners(PlayerbotAI* botAI);
    bool IsAssignedToOtherTank(Player* bot, Unit const* wyrmguard, WyrmguardOwners const& owners);
    bool StartWyrmguardHold(PlayerbotAI* botAI);
    bool IsWyrmguardHoldActive(PlayerbotAI* botAI);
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
