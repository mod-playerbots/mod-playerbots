/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLHelpers.h"
#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "GroupReference.h"
#include "Playerbots.h"
#include "PullStrategy.h"
#include "RtiTargetValue.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>

namespace BlackwingLairHelpers
{
    static constexpr float WYRMGUARD_HOME_TOLERANCE = 5.0f;
    static constexpr float WYRMGUARD_MARK_RANGE = 80.0f;
    static constexpr uint32 WYRMGUARD_HOLD_LIMIT_MS = 20 * IN_MILLISECONDS;
    // The pack stays held and apart this long without a break before the DPS hold ends. An implementation value:
    // the off-tanks get threat before the DPS open.
    static constexpr uint32 WYRMGUARD_HOLD_SETTLE_MS = 2 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_PACK_GAP_MS = 30 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_SEEN_INTERVAL_MS = 1 * IN_MILLISECONDS;
    // The pack stands within this distance of the middle home, and the list is read again after this long.
    static constexpr float WYRMGUARD_PACK_SEARCH_RADIUS = 30.0f;
    static constexpr uint32 WYRMGUARD_PACK_CACHE_INTERVAL_MS = 5 * IN_MILLISECONDS;
    // Ebonroc walks his route within this distance of its foot, and the list is read again after this long.
    static constexpr float EBONROC_SEARCH_RADIUS = 200.0f;
    static constexpr uint32 EBONROC_CACHE_INTERVAL_MS = 5 * IN_MILLISECONDS;
    static constexpr float DRAKE_SEARCH_RANGE = 55.0f;
    // A step that ends inside this distance can pull the drake.
    static constexpr float DRAKE_SAFE_DISTANCE = 35.0f;

    namespace
    {
        constexpr uint8 WYRMGUARD_PACK_SIZE = 3;

        // The pack before Ebonroc. Each Wyrmguard belongs to the slot of its spawn point, so the others keep their tank
        // when one of them dies.
        std::array<Position, WYRMGUARD_PACK_SIZE> const WYRMGUARD_HOMES = {
            Position(-7400.41f, -961.01f, 465.14f), Position(-7394.61f, -956.29f, 465.15f),
            Position(-7389.70f, -951.74f, 465.15f)};

        Position const WYRMGUARD_FOOT(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);

        struct WyrmguardInstanceState
        {
            uint32 lastSeenMs = 0;
            // The Wyrmguard that this module marked with Skull.
            ObjectGuid skull;
            // The pull back direction at the start of the pack fight: the stations stay put when the leader moves.
            float pullAngle = 0.0f;
            bool pullAngleLocked = false;
            // One engagement of the pack: set when the pack goes from unengaged to engaged, cleared when it is
            // unengaged again. The puller is the first victim, or the player whose pet that is.
            bool packEngaged = false;
            uint32 engagedMs = 0;
            ObjectGuid puller;
            // When the engaged pack became held and apart, 0 while it is not.
            uint32 heldApartMs = 0;
            // What the main tank said to the leader, and what it saw since.
            WyrmguardEbonrocCall lastCall = WyrmguardEbonrocCall::None;
            uint32 lastCallMs = 0;
            WyrmguardEbonrocCall observed = WyrmguardEbonrocCall::None;
            uint32 observedSinceMs = 0;
            uint32 lastNearMs = 0;
            // When the leader went into combat, 0 while he is out of it.
            uint32 leaderCombatMs = 0;
            // The bots that a direct command released (see NoteWyrmguardRelease), until the pack fight ends.
            std::set<ObjectGuid> released;
            // When a bot told a player that a command is held, by player and commanded action.
            std::map<std::pair<ObjectGuid, std::string>, uint32> refusals;
            // The held "pull my target" of a bot: its target and when it was refused.
            std::map<ObjectGuid, std::pair<ObjectGuid, uint32>> heldPulls;
            EncounterHelpers::InstanceObjectList pack;
            GuidVector packSeen;
            EncounterHelpers::InstanceObjectList ebonroc;
        };

        std::mutex wyrmguardHoldMutex;
        std::unordered_map<uint32, WyrmguardInstanceState> wyrmguardHolds;

        // The lock covers the map of the instances only. The bots of one instance update on one thread.
        WyrmguardInstanceState& GetWyrmguardState(Player const* bot)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            return wyrmguardHolds[bot->GetInstanceId()];
        }

        WyrmguardInstanceState* FindWyrmguardState(Player const* bot)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            return it != wyrmguardHolds.end() ? &it->second : nullptr;
        }

        // The leader has been in combat for the tag flight grace. A ranged tag puts the leader in combat when it is
        // cast and the pack when it lands, and the pack reads as unengaged until then.
        bool IsLeaderPastTagFlight(Player* bot, Player const* leader)
        {
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return leader->IsInCombat() && state && state->leaderCombatMs &&
                   getMSTimeDiff(state->leaderCombatMs, getMSTime()) >= WYRMGUARD_TAG_FLIGHT_GRACE_MS;
        }

        bool FindWyrmguardSlot(Unit const* wyrmguard, uint8& slot)
        {
            Creature const* creature = wyrmguard->ToCreature();
            if (!creature || creature->GetEntry() != static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD))
                return false;

            Position const& home = creature->GetHomePosition();
            for (uint8 i = 0; i < WYRMGUARD_PACK_SIZE; ++i)
            {
                if (home.GetExactDist(&WYRMGUARD_HOMES[i]) < WYRMGUARD_HOME_TOLERANCE)
                {
                    slot = i;
                    return true;
                }
            }
            return false;
        }

        // The bot tanks of the value "bwl wyrmguard tanks" by slot. A tank that is away from the map is null, so that
        // no other slot moves.
        std::vector<Player*> GetWyrmguardTanks(PlayerbotAI* botAI)
        {
            Player* bot = botAI->GetBot();
            std::vector<Player*> tanks;
            for (ObjectGuid const guid :
                 botAI->GetAiObjectContext()->GetValue<std::vector<ObjectGuid>>("bwl wyrmguard tanks")->Get())
                tanks.push_back(ObjectAccessor::GetPlayer(bot->GetMap(), guid));

            return tanks;
        }

        // The slot of the bot among the tanks that own a Wyrmguard, or -1.
        int GetWyrmguardTankSlot(PlayerbotAI* botAI)
        {
            ObjectGuid const self = botAI->GetBot()->GetGUID();
            auto const tanks =
                botAI->GetAiObjectContext()->GetValue<std::vector<ObjectGuid>>("bwl wyrmguard tanks")->Get();
            for (uint8 slot = 0; slot < WYRMGUARD_PACK_SIZE && slot < tanks.size(); ++slot)
            {
                if (tanks[slot] == self)
                    return slot;
            }
            return -1;
        }

        GuidVector FindWyrmguardPackGuids(Player* bot)
        {
            if (bot->GetMapId() != BWL_MAP_ID)
                return {};

            return EncounterHelpers::FindCreatureGuidsAround(
                bot, WYRMGUARD_HOMES[1], WYRMGUARD_PACK_SEARCH_RADIUS,
                {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)});
        }

        GuidVector FindEbonrocGuids(Player* bot)
        {
            if (bot->GetMapId() != BWL_MAP_ID)
                return {};

            return EncounterHelpers::FindCreatureGuidsAround(
                bot, Position(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z), EBONROC_SEARCH_RADIUS,
                {static_cast<uint32>(BlackwingLairNPCs::NPC_EBONROC)});
        }

        // The search sees the pack only at home, and the fight takes it away, so every GUID it ever found stays.
        GuidVector const& GetWyrmguardPackGuids(Player* bot)
        {
            WyrmguardInstanceState& state = GetWyrmguardState(bot);
            for (ObjectGuid const& guid : EncounterHelpers::GetInstanceObjectList(
                     state.pack, WYRMGUARD_PACK_CACHE_INTERVAL_MS, bot, FindWyrmguardPackGuids))
            {
                if (std::find(state.packSeen.begin(), state.packSeen.end(), guid) == state.packSeen.end())
                    state.packSeen.push_back(guid);
            }
            return state.packSeen;
        }

        // Ebonroc if he is alive.
        Creature const* FindEbonroc(Player* bot)
        {
            for (ObjectGuid const& guid : EncounterHelpers::GetInstanceObjectList(
                     GetWyrmguardState(bot).ebonroc, EBONROC_CACHE_INTERVAL_MS, bot, FindEbonrocGuids))
            {
                Creature const* ebonroc = ObjectAccessor::GetCreature(*bot, guid);
                if (ebonroc && ebonroc->IsAlive())
                    return ebonroc;
            }
            return nullptr;
        }

        // At least one Wyrmguard of the pack is alive.
        bool IsWyrmguardPackAlive(Player* bot)
        {
            for (ObjectGuid const& guid : GetWyrmguardPackGuids(bot))
            {
                Creature const* wyrmguard = ObjectAccessor::GetCreature(*bot, guid);
                if (wyrmguard && wyrmguard->IsAlive() && IsPackWyrmguard(wyrmguard))
                    return true;
            }
            return false;
        }

        // The leader that every bot reads: the group leader, or the master of the bot if the leader is not in the map.
        Player* GetWyrmguardLeader(PlayerbotAI* botAI)
        {
            Player* bot = botAI->GetBot();
            Group* group = bot->GetGroup();
            Player* leader = group ? ObjectAccessor::GetPlayer(bot->GetMap(), group->GetLeaderGUID()) : nullptr;
            if (!leader)
                leader = botAI->GetMaster();

            return leader && bot->IsInMap(leader) ? leader : nullptr;
        }

        // A player leader within range of the center and on the pack's floor: other floors lie in the same 2D range.
        bool IsLeaderNearWyrmguardPack(Player* leader, Position const& center, float range)
        {
            return leader && !GET_PLAYERBOT_AI(leader) && leader->GetMapId() == BWL_MAP_ID &&
                   leader->GetExactDist2d(center) < range &&
                   std::abs(leader->GetPositionZ() - EBONROC_RAMP_FOOT_Z) < WYRMGUARD_FLOOR_TOLERANCE;
        }

        float ClampToWyrmguardHall(float angle)
        {
            float const offset = std::remainder(angle - WYRMGUARD_HALL_ANGLE, 2.0f * static_cast<float>(M_PI));
            return WYRMGUARD_HALL_ANGLE + std::clamp(offset, -WYRMGUARD_HALL_SECTOR, WYRMGUARD_HALL_SECTOR);
        }

        // The angle from the foot of Ebonroc's ramp to the leader, or to the bot if it has none.
        float GetLeaderPullBackAngle(PlayerbotAI* botAI)
        {
            Position const foot(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);
            Player* leader = GetWyrmguardLeader(botAI);
            return ClampToWyrmguardHall(leader ? foot.GetAngle(leader->GetPositionX(), leader->GetPositionY())
                                               : foot.GetAngle(botAI->GetBot()));
        }

        // A pack fight runs while a Wyrmguard was in combat in the last WYRMGUARD_PACK_GAP_MS.
        bool IsWyrmguardPackFightRunning(WyrmguardInstanceState const& state)
        {
            return state.lastSeenMs && getMSTimeDiff(state.lastSeenMs, getMSTime()) < WYRMGUARD_PACK_GAP_MS;
        }

        bool IsWyrmguardPackFightRunning(Player* bot)
        {
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return state && IsWyrmguardPackFightRunning(*state);
        }

        // The Skull that this module set, on a Wyrmguard that is left over after the fight.
        bool IsLeftoverSkull(Player* bot, ObjectGuid guid)
        {
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return state && state->skull == guid && !IsWyrmguardPackFightRunning(*state);
        }

        // The distance from the foot, on the pull back angle, where the main tank waits: the puller dies before a tank
        // 55 yd out reaches it, so the tank stands as near as the aggro of Ebonroc and the pack allows.
        float GetMainTankWaitDistance(float angle)
        {
            Position const krixix(-7398.43f, -966.97f, 465.0f);
            float const farthest = WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH;
            float distance = EBONROC_WAIT_CLEARANCE;
            for (uint32 step = 1; distance < farthest; ++step)
            {
                float const x = EBONROC_RAMP_FOOT_X + distance * std::cos(angle);
                float const y = EBONROC_RAMP_FOOT_Y + distance * std::sin(angle);
                bool clear = krixix.GetExactDist2d(x, y) >= WYRMGUARD_WAIT_CLEARANCE;
                for (Position const& home : WYRMGUARD_HOMES)
                    clear = clear && home.GetExactDist2d(x, y) >= WYRMGUARD_WAIT_CLEARANCE;

                if (clear)
                    break;

                distance = EBONROC_WAIT_CLEARANCE + step * 0.5f;
            }
            return distance;
        }

        // Krixix stands 6.3 yd from the pack, and an attack on him calls it.
        bool IsWyrmguardPackKrixix(Unit const* unit)
        {
            return unit &&
                   unit->GetEntry() == static_cast<uint32>(BlackwingLairNPCs::NPC_MASTER_ELEMENTAL_SHAPER_KRIXIX) &&
                   unit->GetExactDist2d(WYRMGUARD_HOMES[1]) < WYRMGUARD_PACK_SEARCH_RADIUS;
        }

        // The Wyrmguard of a slot from the list of the instance, if it is alive.
        Unit* FindPackWyrmguardOfSlot(Player* bot, uint8 slot)
        {
            for (ObjectGuid const& guid : GetWyrmguardPackGuids(bot))
            {
                Creature* wyrmguard = ObjectAccessor::GetCreature(*bot, guid);
                uint8 wyrmguardSlot = 0;
                if (wyrmguard && wyrmguard->IsAlive() && FindWyrmguardSlot(wyrmguard, wyrmguardSlot) &&
                    wyrmguardSlot == slot)
                    return wyrmguard;
            }
            return nullptr;
        }

        bool IsWyrmguardPackEngaged(Player* bot) { return !GetEngagedPackWyrmguards(bot).empty(); }

        // The time since the pack was engaged, 0 until the tracking has seen it.
        uint32 GetWyrmguardEngagedTime(Player const* bot)
        {
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return state && state->engagedMs ? getMSTimeDiff(state->engagedMs, getMSTime()) : 0;
        }

        // The player that a victim stands for: the owner of a pet, or the player itself.
        Player* GetVictimPlayer(Unit const* wyrmguard)
        {
            Unit const* victim = wyrmguard->GetVictim();
            return victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        }

        // What the tracking writes to the state of the instance, as the bot sees it now. What the bot cannot judge, for
        // lack of the group leader or owners, keeps the value of the state, so that two bots never overwrite each other.
        struct WyrmguardPackView
        {
            bool engaged;
            Player* victim;
            bool heldApart;
            bool leaderInCombat;
            // The leader is near a pack that is alive, so a release still counts.
            bool pullPending;
        };

        WyrmguardPackView ViewWyrmguardPack(PlayerbotAI* botAI)
        {
            Player* bot = botAI->GetBot();
            WyrmguardInstanceState const& state = GetWyrmguardState(bot);
            std::vector<Unit*> const engaged = GetEngagedPackWyrmguards(bot);
            WyrmguardPackView view{!engaged.empty(), nullptr, state.heldApartMs != 0, state.leaderCombatMs != 0, true};
            for (Unit const* wyrmguard : engaged)
            {
                if (!view.victim)
                    view.victim = GetVictimPlayer(wyrmguard);
            }
            if (!view.engaged || GetWyrmguardEngagedTime(bot) >= WYRMGUARD_HOLD_LIMIT_MS)
                view.heldApart = false;
            else if (!GetWyrmguardOwners(botAI).empty())
                view.heldApart = AreWyrmguardsHeldAndSpread(botAI, engaged);

            Player* leader = GetWyrmguardLeader(botAI);
            Group const* group = bot->GetGroup();
            if (leader && (!group || group->IsLeader(leader->GetGUID())))
            {
                view.leaderInCombat = leader->IsInCombat();
                view.pullPending =
                    IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) &&
                    IsWyrmguardPackAlive(bot);
            }
            return view;
        }

        // The pack Wyrmguard of the bot's slot, alive: from the owners while it is in combat, else by its home.
        Unit* FindOwnWyrmguard(PlayerbotAI* botAI)
        {
            if (Unit* own = GetAssignedWyrmguard(botAI))
                return own;

            int const slot = GetWyrmguardTankSlot(botAI);
            return slot >= 0 ? FindPackWyrmguardOfSlot(botAI->GetBot(), slot) : nullptr;
        }

        // The pack is dead or engaged: the next approach of the leader starts with no call said.
        void ResetWyrmguardCalls(Player* bot)
        {
            if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
            {
                state->lastCall = WyrmguardEbonrocCall::None;
                state->observed = WyrmguardEbonrocCall::None;
            }
        }

        bool IsWyrmguardGuidReleased(Player const* bot, ObjectGuid guid)
        {
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return state && state->released.find(guid) != state->released.end();
        }

        // An icon is free when nothing has it, or a creature that is gone, dead or a Wyrmguard has it. An icon on
        // a player or on another creature that is alive stays, because a player put it there.
        bool IsIconFree(Player* bot, Group* group, uint8 icon)
        {
            ObjectGuid const guid = group->GetTargetIcon(icon);
            if (!guid)
                return true;

            Unit const* unit = ObjectAccessor::GetUnit(*bot, guid);
            return !unit || (!unit->IsPlayer() && (!unit->IsAlive() || IsPackWyrmguard(unit)));
        }
    }

    // Ebonroc may stay out of the pull if he is dead or gone. Else he must walk up his route, out of combat, and be
    // at least EBONROC_PULL_CLEARANCE from the foot, so that the pack is back before he walks down again. The 15 s that
    // he wanders at the top and his way back to the route do not count: he is at the foot 13 s after them.
    bool IsEbonrocClearForPull(Player* bot)
    {
        Creature const* ebonroc = FindEbonroc(bot);
        if (!ebonroc)
            return true;

        float const dx = ebonroc->GetPositionX() - EBONROC_RAMP_FOOT_X;
        float const dy = ebonroc->GetPositionY() - EBONROC_RAMP_FOOT_Y;
        uint32 const lastWaypoint = ebonroc->GetCurrentWaypointID();
        bool const onRoute = ebonroc->GetMotionMaster()->GetCurrentMovementGeneratorType() == WAYPOINT_MOTION_TYPE;
        return !ebonroc->IsInCombat() && onRoute && ebonroc->isMoving() && lastWaypoint >= EBONROC_WAYPOINT_FOOT &&
               lastWaypoint < EBONROC_WAYPOINT_TOP && std::hypot(dx, dy) >= EBONROC_PULL_CLEARANCE;
    }

    bool IsActiveSuppressionDeviceInRange(GameObject const* go, Player const* bot)
    {
        constexpr float suppressionDeviceInteractionDistance = 15.0f;
        return go &&
               go->GetEntry() == static_cast<uint32>(BlackwingLairGameObjects::GO_SUPPRESSION_DEVICE) &&
               go->GetDistance(bot) < suppressionDeviceInteractionDistance &&
               go->GetGoState() == GO_STATE_READY;
    }

    bool AreRazorgoreEggsAlive(PlayerbotAI* botAI)
    {
        GuidVector gos = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest game objects")->Get();
        for (auto const& guid : gos)
        {
            GameObject const* go = botAI->GetGameObject(guid);
            if (go && go->GetEntry() == static_cast<uint32>(BlackwingLairGameObjects::GO_BLACK_DRAGON_EGG))
                return true;
        }
        return false;
    }

    bool IsRazorgoreOffTank(Player* bot)
    {
        return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
    }

    bool IsNonBABotNearPosition(Player const* bot, Position const& position, float distance)
    {
        Group const* group = bot->GetGroup();
        if (!group)
            return false;

        for (GroupReference const* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player const* p = gref->GetSource();
            if (!p || p == bot || !p->IsAlive() || p->GetMapId() != bot->GetMapId())
                continue;

            if (p->HasAura(static_cast<uint32>(BlackwingLairSpells::SPELL_BURNING_ADRENALINE)))
                continue;

            if (p->GetDistance2d(position.GetPositionX(), position.GetPositionY()) < distance)
                return true;
        }

        return false;
    }

    bool IsCorruptedWhelp(Unit const* unit)
    {
        if (!unit)
            return false;

        const uint32 entry = unit->GetEntry();
        return entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_RED_WHELP) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_GREEN_WHELP) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_BLUE_WHELP) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_BRONZE_WHELP);
    }

    bool IsCorruptedTotemEntry(uint32 entry)
    {
        return entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_FIRE_NOVA_TOTEM) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_STONESKIN_TOTEM) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_HEALING_TOTEM) ||
            entry == static_cast<uint32>(BlackwingLairNPCs::NPC_CORRUPTED_WINDFURY_TOTEM);
    }

    bool IsCorruptedTotem(Unit const* unit)
    {
        return unit && IsCorruptedTotemEntry(unit->GetEntry());
    }

    Unit* FindCorruptedTotem(PlayerbotAI* botAI)
    {
        // Ranged take the nearest totem, melee only one they can already reach.
        Player* bot = botAI->GetBot();
        Unit* nearest = nullptr;
        float nearestDistance = 0.0f;
        for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet())
        {
            if (!IsCorruptedTotemEntry(guid.GetEntry()))
                continue;

            Unit* unit = botAI->GetUnit(guid);
            if (!unit || !unit->IsAlive() || (!bot->IsWithinMeleeRange(unit) && !PlayerbotAI::IsRanged(bot)))
                continue;

            float const distance = bot->GetExactDist(unit);
            if (!nearest || distance < nearestDistance)
            {
                nearest = unit;
                nearestDistance = distance;
            }
        }
        return nearest;
    }

    bool IsBoneConstruct(Unit const* unit)
    {
        return unit && unit->GetEntry() == static_cast<uint32>(BlackwingLairNPCs::NPC_BONE_CONSTRUCT);
    }

    bool HasBoneConstructAttacker(PlayerbotAI* botAI)
    {
        for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet())
        {
            if (guid.GetEntry() != static_cast<uint32>(BlackwingLairNPCs::NPC_BONE_CONSTRUCT))
                continue;

            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit->IsAlive() && unit->IsInCombat())
                return true;
        }
        return false;
    }

    // Only the pack before Ebonroc counts. Other Wyrmguards, the lone one with the Overseers and the pack before
    // Chromaggus, are ordinary trash.
    bool IsPackWyrmguard(Unit const* unit)
    {
        uint8 slot = 0;
        return unit && FindWyrmguardSlot(unit, slot);
    }

    std::vector<Unit*> GetWyrmguardAttackers(PlayerbotAI* botAI, bool packOnly)
    {
        std::vector<Unit*> wyrmguards;
        for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->RefGet())
        {
            if (guid.GetEntry() != static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD))
                continue;

            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit->IsAlive() && unit->IsInCombat() && (!packOnly || IsPackWyrmguard(unit)))
                wyrmguards.push_back(unit);
        }
        return wyrmguards;
    }

    // The tanks own the slots in the order of the tank value, so one death moves no other slot. A bot tank that is
    // alive and holds none takes the Wyrmguard of a dead owner. A tank holds two only if all of them hold one.
    std::vector<WyrmguardOwnerGuids> CalculateWyrmguardOwners(PlayerbotAI* botAI)
    {
        std::vector<WyrmguardOwnerGuids> owners;
        Player* bot = botAI->GetBot();
        Group* group = bot->GetGroup();
        std::vector<Unit*> const wyrmguards = GetWyrmguardAttackers(botAI);
        if (wyrmguards.empty() || !group)
            return owners;

        std::vector<Player*> const tanks = GetWyrmguardTanks(botAI);
        std::array<Player*, WYRMGUARD_PACK_SIZE> slotOwners = {};
        for (uint8 slot = 0; slot < WYRMGUARD_PACK_SIZE && slot < tanks.size(); ++slot)
            slotOwners[slot] = tanks[slot];

        // By slot, so that every bot hands out the stand-ins in the same order.
        std::array<Unit*, WYRMGUARD_PACK_SIZE> bySlot = {};
        for (Unit* wyrmguard : wyrmguards)
        {
            uint8 slot = 0;
            if (FindWyrmguardSlot(wyrmguard, slot))
                bySlot[slot] = wyrmguard;
        }

        std::vector<Player*> held;
        std::vector<Unit*> orphans;
        for (uint8 slot = 0; slot < WYRMGUARD_PACK_SIZE; ++slot)
        {
            Unit* wyrmguard = bySlot[slot];
            if (!wyrmguard)
                continue;

            if (slotOwners[slot] && slotOwners[slot]->IsAlive())
            {
                owners.push_back({wyrmguard->GetGUID(), slotOwners[slot]->GetGUID()});
                held.push_back(slotOwners[slot]);
            }
            else
                orphans.push_back(wyrmguard);
        }

        for (Unit* wyrmguard : orphans)
        {
            Player* standIn = nullptr;
            size_t standInHolds = 0;
            for (Player* tank : tanks)
            {
                size_t const holds = static_cast<size_t>(std::count(held.begin(), held.end(), tank));
                if (tank && tank->IsAlive() && (!standIn || holds < standInHolds))
                {
                    standIn = tank;
                    standInHolds = holds;
                }
            }

            owners.push_back({wyrmguard->GetGUID(), standIn ? standIn->GetGUID() : ObjectGuid::Empty});
            if (standIn)
                held.push_back(standIn);
        }
        return owners;
    }

    // The owners of the Wyrmguards in combat, from the cached value. The read skips a Wyrmguard that is gone, dead or
    // out of combat, and it gives no owner for one that is dead or gone. The next calculation has the stand-in.
    WyrmguardOwners GetWyrmguardOwners(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        auto* cached = botAI->GetAiObjectContext()->GetValue<std::vector<WyrmguardOwnerGuids>>("bwl wyrmguard owners");
        WyrmguardOwners owners;
        for (WyrmguardOwnerGuids const& entry : cached->Get())
        {
            Unit* wyrmguard = botAI->GetUnit(entry.wyrmguard);
            if (!wyrmguard || !wyrmguard->IsAlive() || !wyrmguard->IsInCombat())
                continue;

            Player* owner = entry.owner.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(bot->GetMap(), entry.owner);
            owners.emplace_back(wyrmguard, owner && owner->IsAlive() ? owner : nullptr);
        }
        return owners;
    }

    // The tank's Wyrmguard, the one it does not hold yet if it has several.
    Unit* GetAssignedWyrmguard(PlayerbotAI* botAI)
    {
        return GetAssignedWyrmguard(botAI->GetBot(), GetWyrmguardOwners(botAI));
    }

    Unit* GetAssignedWyrmguard(Player* bot, WyrmguardOwners const& owners)
    {
        Unit* assigned = nullptr;
        for (auto const& [wyrmguard, owner] : owners)
        {
            if (owner != bot)
                continue;

            if (wyrmguard->GetVictim() != bot)
                return wyrmguard;

            assigned = wyrmguard;
        }
        return assigned;
    }

    // Green, red, bronze, blue is the order raids killed them in. Black is not in that order and goes last. Every bot
    // gets the same Wyrmguard, whatever order its attackers come in.
    Unit* GetWyrmguardKillTarget(std::vector<Unit*> const& wyrmguards)
    {
        static constexpr std::array<BlackwingLairSpells, 4> order = {
            BlackwingLairSpells::SPELL_GREEN_BROOD_POWER, BlackwingLairSpells::SPELL_RED_BROOD_POWER,
            BlackwingLairSpells::SPELL_BRONZE_BROOD_POWER, BlackwingLairSpells::SPELL_BLUE_BROOD_POWER};

        Unit* best = nullptr;
        size_t bestRank = 0;
        for (Unit* wyrmguard : wyrmguards)
        {
            size_t rank = 0;
            while (rank < order.size() && !wyrmguard->HasAura(static_cast<uint32>(order[rank])))
                ++rank;

            if (!best || rank < bestRank || (rank == bestRank && wyrmguard->GetGUID() < best->GetGUID()))
            {
                best = wyrmguard;
                bestRank = rank;
            }
        }
        return best;
    }

    bool IsAssignedToOtherTank(Player* bot, Unit const* wyrmguard, WyrmguardOwners const& owners)
    {
        for (auto const& [candidate, owner] : owners)
        {
            if (candidate == wyrmguard)
                return owner && owner != bot;
        }
        return false;
    }

    bool IsWyrmguardTrackingDue(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (bot->GetMapId() != BWL_MAP_ID)
            return false;

        WyrmguardPackView const view = ViewWyrmguardPack(botAI);
        WyrmguardInstanceState const& state = GetWyrmguardState(bot);
        bool const seenDue = getMSTimeDiff(state.lastSeenMs, getMSTime()) >= WYRMGUARD_SEEN_INTERVAL_MS;
        return view.engaged != state.packEngaged || (view.engaged && (seenDue || (view.victim && !state.puller))) ||
               view.heldApart != (state.heldApartMs != 0) || view.leaderInCombat != (state.leaderCombatMs != 0) ||
               (!view.pullPending && !state.released.empty());
    }

    // Every bot tracks, so that one bot in a long cast delays nothing. At the start of a pack fight (no Wyrmguard in
    // combat for 30 s before) it locks the pull back angle.
    void TrackWyrmguardPack(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        WyrmguardPackView const view = ViewWyrmguardPack(botAI);
        WyrmguardInstanceState& state = GetWyrmguardState(bot);
        uint32 const now = getMSTime();

        if (view.engaged)
        {
            if (!IsWyrmguardPackFightRunning(state))
            {
                state.pullAngle = GetLeaderPullBackAngle(botAI);
                state.pullAngleLocked = true;
            }

            state.lastSeenMs = now;
            if (!state.packEngaged)
                state.engagedMs = now;

            if (!state.puller && view.victim)
                state.puller = view.victim->GetGUID();
        }
        else if (state.packEngaged)
        {
            state.engagedMs = 0;
            state.puller = ObjectGuid::Empty;
            state.released.clear();
            state.heldPulls.clear();
        }
        state.packEngaged = view.engaged;

        if (!view.heldApart)
            state.heldApartMs = 0;
        else if (!state.heldApartMs)
            state.heldApartMs = now;

        if (!view.leaderInCombat)
            state.leaderCombatMs = 0;
        else if (!state.leaderCombatMs)
            state.leaderCombatMs = now;

        if (!view.pullPending)
            state.released.clear();
    }

    bool IsWyrmguardInstanceStale(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (bot->GetMapId() != BWL_MAP_ID ||
            IsLeaderNearWyrmguardPack(GetWyrmguardLeader(botAI), WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE))
            return false;

        WyrmguardInstanceState const* state = FindWyrmguardState(bot);
        // The list reads make an entry without encounter data anywhere in the instance: that one is not stale.
        if (!state || (!state->lastSeenMs && !state->lastNearMs && !state->skull && state->released.empty() &&
                       state->heldPulls.empty()))
            return false;

        if (IsWyrmguardPackFightRunning(*state) ||
            (state->lastNearMs && getMSTimeDiff(state->lastNearMs, getMSTime()) < WYRMGUARD_PACK_GAP_MS))
            return false;

        // Only the bot that sets and clears the Skull may drop a state that holds it.
        return !state->skull || EncounterHelpers::IsMechanicTrackerBot(bot, BWL_MAP_ID);
    }

    bool ResetWyrmguardInstance(PlayerbotAI* botAI)
    {
        if (!IsWyrmguardInstanceStale(botAI))
            return false;

        Player* bot = botAI->GetBot();
        ObjectGuid skull;
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            if (it == wyrmguardHolds.end())
                return false;

            skull = it->second.skull;
            wyrmguardHolds.erase(it);
        }

        Group* group = bot->GetGroup();
        if (skull && group && group->GetTargetIcon(RtiTargetValue::skullIndex) == skull)
            EncounterHelpers::ClearStrategyTargetIcon(
                bot, RtiTargetValue::skullIndex, {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)});

        return true;
    }

    // Reads the instance list, because the attackers value lags the engagement.
    std::vector<Unit*> GetEngagedPackWyrmguards(Player* bot)
    {
        std::vector<Unit*> engaged;
        for (ObjectGuid const& guid : GetWyrmguardPackGuids(bot))
        {
            Creature* wyrmguard = ObjectAccessor::GetCreature(*bot, guid);
            if (wyrmguard && wyrmguard->IsAlive() && wyrmguard->IsInCombat() && IsPackWyrmguard(wyrmguard))
                engaged.push_back(wyrmguard);
        }
        return engaged;
    }

    // One moment apart in the spread gives the off-tanks too little threat, so the pack must stay held and apart.
    bool IsWyrmguardHoldActive(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        std::vector<Unit*> const engaged = GetEngagedPackWyrmguards(bot);
        if (engaged.empty() || GetWyrmguardEngagedTime(bot) >= WYRMGUARD_HOLD_LIMIT_MS)
            return false;

        WyrmguardInstanceState const& state = GetWyrmguardState(bot);
        return !state.heldApartMs || getMSTimeDiff(state.heldApartMs, getMSTime()) < WYRMGUARD_HOLD_SETTLE_MS ||
               !AreWyrmguardsHeldAndSpread(botAI, engaged);
    }

    bool IsWyrmguardTankHolding(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (!PlayerbotAI::IsTank(bot) || bot->IsInCombat())
            return false;

        Position point;
        return IsWyrmguardStationActive(botAI) ||
               (bot == GetWyrmguardMainTank(botAI) && GetWyrmguardWaitPoint(botAI, point));
    }

    // The nearest Wyrmguard that is in War Stomp reach of a ranged bot and does not attack it.
    Unit* FindWyrmguardToMoveAwayFrom(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Unit* closest = nullptr;
        float closestDistance = WYRMGUARD_SAFE_DISTANCE;
        for (Unit* wyrmguard : GetWyrmguardAttackers(botAI, false))
        {
            float const distance = bot->GetDistance2d(wyrmguard);
            if (distance < closestDistance && wyrmguard->GetVictim() != bot)
            {
                closest = wyrmguard;
                closestDistance = distance;
            }
        }
        return closest;
    }

    // The nearest other Wyrmguard that is inside the War Stomp distance of this one.
    Unit* FindWyrmguardToSpreadFrom(PlayerbotAI* botAI, Unit const* wyrmguard)
    {
        Unit* nearest = nullptr;
        float nearestDistance = WYRMGUARD_SPREAD_DISTANCE;
        for (Unit* other : GetWyrmguardAttackers(botAI))
        {
            // Two Wyrmguards on one tank are no reason for the tank to move.
            float const distance = wyrmguard->GetExactDist(other);
            if (other != wyrmguard && distance < nearestDistance && other->GetVictim() != wyrmguard->GetVictim())
            {
                nearest = other;
                nearestDistance = distance;
            }
        }
        return nearest;
    }

    bool AreWyrmguardsHeldAndSpread(PlayerbotAI* botAI, std::vector<Unit*> const& wyrmguards)
    {
        auto const owners = GetWyrmguardOwners(botAI);
        auto const ownerOf = [&owners](Unit const* wyrmguard) -> Player const*
        {
            for (auto const& [candidate, owner] : owners)
            {
                if (candidate == wyrmguard)
                    return owner;
            }
            return nullptr;
        };

        for (size_t i = 0; i < wyrmguards.size(); ++i)
        {
            Unit* victim = wyrmguards[i]->GetVictim();
            Player* tank = victim ? victim->ToPlayer() : nullptr;
            if (!tank || !PlayerbotAI::IsTank(tank))
                return false;

            for (size_t j = i + 1; j < wyrmguards.size(); ++j)
            {
                // Two on one tank are held only when that tank owns both, and they stand together by design.
                if (wyrmguards[j]->GetVictim() == victim)
                {
                    if (ownerOf(wyrmguards[i]) != tank || ownerOf(wyrmguards[j]) != tank)
                        return false;
                }
                else if (wyrmguards[i]->GetExactDist(wyrmguards[j]) < WYRMGUARD_SPREAD_DISTANCE)
                    return false;
            }
        }
        return true;
    }

    bool IsNearWyrmguardPack(Player const* bot)
    {
        return bot->GetExactDist2d(WYRMGUARD_HOMES[1]) < WYRMGUARD_MARK_RANGE;
    }

    // In the fight the Wyrmguard that dies next has Skull. Skull is cleared when its Wyrmguard is dead or gone, or when
    // it is our Skull on a Wyrmguard that is alive after the fight. Returns true when it changes an icon.
    bool MarkWyrmguards(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Group* group = bot->GetGroup();
        if (!group || !EncounterHelpers::IsMechanicTrackerBot(bot, BWL_MAP_ID))
            return false;

        std::vector<Unit*> const wyrmguards = GetWyrmguardAttackers(botAI);
        if (!wyrmguards.empty())
        {
            Unit* target = GetWyrmguardKillTarget(wyrmguards);
            if (!IsIconFree(bot, group, RtiTargetValue::skullIndex) ||
                !EncounterHelpers::MarkTargetWithSkull(bot, target))
                return false;

            GetWyrmguardState(bot).skull = target->GetGUID();
            return true;
        }

        ObjectGuid const marked = group->GetTargetIcon(RtiTargetValue::skullIndex);
        Unit const* unit = marked ? ObjectAccessor::GetUnit(*bot, marked) : nullptr;
        if (unit && unit->IsAlive() && !IsLeftoverSkull(bot, marked))
            return false;

        if (!EncounterHelpers::ClearStrategyTargetIcon(
                bot, RtiTargetValue::skullIndex, {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)}))
            return false;

        GetWyrmguardState(bot).skull = ObjectGuid::Empty;
        return true;
    }

    // The bot tanks in the module's order: the main tank, then the assist tanks. Humans are not in it. While a pack
    // fight runs, the last order stays, dead tanks too, so that a death moves no slot.
    std::vector<ObjectGuid> CalculateWyrmguardTanks(PlayerbotAI* botAI, std::vector<ObjectGuid> const& previous)
    {
        std::vector<ObjectGuid> ordered;
        Player* bot = botAI->GetBot();
        Group* group = bot->GetGroup();
        if (!group)
            return ordered;

        if (IsWyrmguardPackFightRunning(bot))
        {
            std::copy_if(previous.begin(), previous.end(), std::back_inserter(ordered),
                         [group](ObjectGuid const& guid) { return group->IsMember(guid); });
        }

        auto const isOrdered = [&ordered](Player const* tank)
        { return std::find(ordered.begin(), ordered.end(), tank->GetGUID()) != ordered.end(); };

        std::vector<Player*> tanks;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && GET_PLAYERBOT_AI(member) && bot->IsInMap(member) && PlayerbotAI::IsTank(member) &&
                !isOrdered(member))
                tanks.push_back(member);
        }

        size_t const kept = ordered.size();
        for (Player* tank : tanks)
        {
            if (PlayerbotAI::IsMainTank(tank))
                ordered.push_back(tank->GetGUID());
        }

        for (uint8 index = 0; index < group->GetMembersCount() && ordered.size() - kept < tanks.size(); ++index)
        {
            for (Player* tank : tanks)
            {
                if (PlayerbotAI::IsAssistTankOfIndex(tank, index, false) && !isOrdered(tank))
                    ordered.push_back(tank->GetGUID());
            }
        }
        return ordered;
    }

    float GetWyrmguardPullBackAngle(PlayerbotAI* botAI)
    {
        WyrmguardInstanceState const* state = FindWyrmguardState(botAI->GetBot());
        return state && state->pullAngleLocked && IsWyrmguardPackFightRunning(*state) ? state->pullAngle
                                                                                      : GetLeaderPullBackAngle(botAI);
    }

    // The direction out to the side of the tank of a slot. Slot 0 has none.
    static bool GetWyrmguardSideAngleOfSlot(PlayerbotAI* botAI, int slot, float& angle, float* sign)
    {
        if (slot < 1 || !GetWyrmguardLeader(botAI))
            return false;

        float const side = slot == 1 ? 1.0f : -1.0f;
        angle = GetWyrmguardPullBackAngle(botAI) + side * M_PI_2;
        if (sign)
            *sign = side;

        return true;
    }

    bool GetWyrmguardSideAngle(PlayerbotAI* botAI, float& angle, float* sign)
    {
        return GetWyrmguardSideAngleOfSlot(botAI, GetWyrmguardTankSlot(botAI), angle, sign);
    }

    static bool GetWyrmguardStationOfSlot(PlayerbotAI* botAI, int slot, float z, Position& station)
    {
        float side;
        if (!GetWyrmguardSideAngleOfSlot(botAI, slot, side, nullptr))
            return false;

        float const angle = GetWyrmguardPullBackAngle(botAI);
        float const distance = WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH;
        station.Relocate(EBONROC_RAMP_FOOT_X + distance * std::cos(angle) + WYRMGUARD_STATION_SIDE * std::cos(side),
                         EBONROC_RAMP_FOOT_Y + distance * std::sin(angle) + WYRMGUARD_STATION_SIDE * std::sin(side), z);
        return true;
    }

    bool GetWyrmguardStation(PlayerbotAI* botAI, Position& station)
    {
        return GetWyrmguardStationOfSlot(botAI, GetWyrmguardTankSlot(botAI), botAI->GetBot()->GetPositionZ(), station);
    }

    // Slot 1 and 2 of the tanks that are in the map stand at their stations. A tank that is dead, in combat or
    // released by a command is not counted.
    bool AreWyrmguardStationsTaken(PlayerbotAI* botAI)
    {
        std::vector<Player*> const tanks = GetWyrmguardTanks(botAI);
        for (uint8 slot = 1; slot < WYRMGUARD_PACK_SIZE && slot < tanks.size(); ++slot)
        {
            Player* tank = tanks[slot];
            PlayerbotAI* tankAI = tank ? GET_PLAYERBOT_AI(tank) : nullptr;
            Position station;
            if (tankAI && tank->IsAlive() && !tank->IsInCombat() && !IsWyrmguardReleased(tankAI) &&
                GetWyrmguardStationOfSlot(botAI, slot, tank->GetPositionZ(), station) &&
                tank->GetExactDist2d(station) >= WYRMGUARD_STATION_RADIUS)
                return false;
        }
        return true;
    }

    // The off-tank waits at its station until its Wyrmguard is on it, dead, or on neither puller nor main tank.
    bool IsWyrmguardStationActive(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (!PlayerbotAI::IsTank(bot) || bot->IsInCombat() || IsWyrmguardReleased(botAI))
            return false;

        Player* leader = GetWyrmguardLeader(botAI);
        if (!IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) ||
            GetWyrmguardTankSlot(botAI) < 1 || !IsWyrmguardPackAlive(bot))
            return false;

        Player* mainTank = GetWyrmguardMainTank(botAI);
        if (mainTank == bot)
            return false;

        if (!IsWyrmguardPackEngaged(bot))
            return !IsLeaderPastTagFlight(bot, leader);

        Unit const* own = FindOwnWyrmguard(botAI);
        if (!own)
            return false;

        if (!own->IsInCombat())
            return true;

        if (own->GetVictim() == bot)
            return false;

        if (GetWyrmguardEngagedTime(bot) >= WYRMGUARD_STATION_TAKE_BOUND_MS &&
            bot->GetExactDist(own) > WYRMGUARD_TAKE_RANGE)
            return false;

        Player* victim = GetVictimPlayer(own);
        if (!victim || victim == mainTank)
            return true;

        // Any player or bot tank may pull, also with a pet. A bot healer that the pack turns to after an evade did not.
        ObjectGuid const puller = GetWyrmguardState(bot).puller;
        return !puller || (victim->GetGUID() == puller && victim->IsAlive() &&
                           (!GET_PLAYERBOT_AI(victim) || PlayerbotAI::IsTank(victim)));
    }

    // The first bot tank that is alive in tank order: the main tank, unless that one is a human or dead.
    Player* GetWyrmguardMainTank(PlayerbotAI* botAI)
    {
        for (Player* tank : GetWyrmguardTanks(botAI))
        {
            if (tank && tank->IsAlive())
                return tank;
        }
        return nullptr;
    }

    // No bot opens on the pack while Ebonroc can walk into it; Krixix calls the pack.
    bool IsWyrmguardTagHeld(PlayerbotAI* botAI, Unit const* target)
    {
        return target && (IsPackWyrmguard(target) || IsWyrmguardPackKrixix(target)) && target->IsAlive() &&
               !target->IsInCombat() && !IsEbonrocClearForPull(botAI->GetBot());
    }

    // The attack commands read the master's target.
    Unit* GetWyrmguardCommandTarget(PlayerbotAI* botAI, std::string const& actionName)
    {
        Player* master = botAI->GetMaster();
        if (actionName == "attack my target" || actionName == "tank attack chat shortcut")
            return master && master->GetTarget() ? botAI->GetUnit(master->GetTarget()) : nullptr;

        if (actionName != "pull rti target")
            return nullptr;

        AiObjectContext* context = botAI->GetAiObjectContext();
        if (Unit* rtiTarget = context->GetValue<Unit*>("rti target")->Get())
            return rtiTarget;

        Group* group = botAI->GetBot()->GetGroup();
        int32 const index = RtiTargetValue::GetRtiIndex(context->GetValue<std::string>("rti")->Get());
        ObjectGuid const guid = group && index >= 0 ? group->GetTargetIcon(index) : ObjectGuid::Empty;
        return guid.IsEmpty() ? nullptr : botAI->GetUnit(guid);
    }

    void NoteWyrmguardHeldPull(PlayerbotAI* botAI, Unit const* target)
    {
        Player* bot = botAI->GetBot();
        WyrmguardInstanceState* state = FindWyrmguardState(bot);
        if (!state)
            return;

        if (target)
            state->heldPulls[bot->GetGUID()] = {target->GetGUID(), getMSTime()};
        else
            state->heldPulls.erase(bot->GetGUID());
    }

    bool HasWyrmguardHeldPull(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        WyrmguardInstanceState const* state = FindWyrmguardState(bot);
        if (!state)
            return false;

        auto const it = state->heldPulls.find(bot->GetGUID());
        return it != state->heldPulls.end() &&
               getMSTimeDiff(it->second.second, getMSTime()) < sPlayerbotAIConfig.ExpireActionTime &&
               IsWyrmguardTagHeld(botAI, botAI->GetUnit(it->second.first));
    }

    WyrmguardEbonrocCall GetDueWyrmguardEbonrocCall(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (bot->GetMapId() != BWL_MAP_ID || bot->IsInCombat())
            return WyrmguardEbonrocCall::None;

        Player* leader = GetWyrmguardLeader(botAI);
        if (!IsLeaderNearWyrmguardPack(leader, WYRMGUARD_HOMES[1], WYRMGUARD_CALL_LEADER_RANGE) ||
            leader->IsInCombat() || GetWyrmguardMainTank(botAI) != bot || !FindEbonroc(bot))
            return WyrmguardEbonrocCall::None;

        if (!IsWyrmguardPackAlive(bot) || IsWyrmguardPackEngaged(bot))
        {
            ResetWyrmguardCalls(bot);
            return WyrmguardEbonrocCall::None;
        }

        WyrmguardEbonrocCall state = WyrmguardEbonrocCall::Wait;
        if (IsEbonrocClearForPull(bot))
            state = AreWyrmguardStationsTaken(botAI) ? WyrmguardEbonrocCall::Clear : WyrmguardEbonrocCall::Position;

        uint32 const now = getMSTime();
        WyrmguardInstanceState* instance = FindWyrmguardState(bot);
        if (!instance)
            return WyrmguardEbonrocCall::None;

        if (!instance->lastNearMs || getMSTimeDiff(instance->lastNearMs, now) > WYRMGUARD_CALL_REENTRY_MS)
        {
            instance->lastCall = WyrmguardEbonrocCall::None;
            instance->observed = WyrmguardEbonrocCall::None;
        }
        instance->lastNearMs = now;

        if (state != instance->observed)
        {
            instance->observed = state;
            instance->observedSinceMs = now;
        }

        bool const settled = getMSTimeDiff(instance->observedSinceMs, now) >= WYRMGUARD_CALL_SETTLE_MS;
        bool const spaced = !instance->lastCallMs || getMSTimeDiff(instance->lastCallMs, now) >= WYRMGUARD_CALL_GAP_MS;
        return state != instance->lastCall && settled && spaced ? state : WyrmguardEbonrocCall::None;
    }

    void NoteWyrmguardEbonrocCall(PlayerbotAI* botAI, WyrmguardEbonrocCall call)
    {
        if (WyrmguardInstanceState* instance = FindWyrmguardState(botAI->GetBot()))
        {
            instance->lastCall = call;
            instance->lastCallMs = getMSTime();
        }
    }

    bool NoteWyrmguardRefusal(PlayerbotAI* botAI, Player const* requester, std::string const& actionName)
    {
        uint32 const now = getMSTime();
        WyrmguardInstanceState* instance = FindWyrmguardState(botAI->GetBot());
        if (!instance)
            return true;

        for (auto it = instance->refusals.begin(); it != instance->refusals.end();)
            it = getMSTimeDiff(it->second, now) >= WYRMGUARD_CALL_GAP_MS ? instance->refusals.erase(it) : std::next(it);

        return instance->refusals.emplace(std::make_pair(requester->GetGUID(), actionName), now).second;
    }

    // The main tank waits at the hold point by the puller, to taunt before the puller dies; the others behind it. It
    // waits until a Wyrmguard is on it or the take bound passes.
    float GetWyrmguardWaitLine(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (bot->GetMapId() != BWL_MAP_ID)
            return 0.0f;

        Player* leader = GetWyrmguardLeader(botAI);
        if (!IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) ||
            !IsWyrmguardPackAlive(bot) || IsWyrmguardStationActive(botAI))
            return 0.0f;

        // The tag of the leader puts him in combat: only the main tank keeps its line through it.
        bool const engaged = IsWyrmguardPackEngaged(bot);
        if (GetWyrmguardMainTank(botAI) != bot)
            return IsLeaderPastTagFlight(bot, leader) || engaged ? 0.0f : WYRMGUARD_RAID_WAIT_DISTANCE;

        if (bot->IsInCombat() || (!engaged && IsLeaderPastTagFlight(bot, leader)))
            return 0.0f;

        Unit const* own = FindOwnWyrmguard(botAI);
        if (own && own->IsInCombat() && own->GetVictim() == bot)
            return 0.0f;

        bool const waits = !engaged || GetWyrmguardEngagedTime(bot) < WYRMGUARD_STATION_TAKE_BOUND_MS ||
                           (own && bot->GetExactDist(own) <= WYRMGUARD_TAKE_RANGE);
        return waits ? GetMainTankWaitDistance(GetWyrmguardPullBackAngle(botAI)) : 0.0f;
    }

    // The main tank waits by the puller's hold point, also through the tag; the others on the line, a bot nearer stays.
    bool GetWyrmguardWaitPoint(PlayerbotAI* botAI, Position& point, bool ignoreStay)
    {
        Player* bot = botAI->GetBot();
        if (IsWyrmguardReleased(botAI))
            return false;

        float const line = GetWyrmguardWaitLine(botAI);
        if (line <= 0.0f)
            return false;

        Position const foot(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);
        Player* leader = GetWyrmguardLeader(botAI);
        // The main tank waits while the leader is inside the end of the pull back, whatever its wait point is.
        bool const mainTank = GetWyrmguardMainTank(botAI) == bot;
        // The player parked this bot. Only the tanks leave that spot for the pull.
        if (!mainTank && !ignoreStay && botAI->HasStrategy("stay", BOT_STATE_NON_COMBAT))
            return false;

        float const leaderLimit = mainTank ? WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH : line;
        if (!leader || (!IsWyrmguardPackEngaged(bot) && !IsLeaderNearWyrmguardPack(leader, foot, leaderLimit)))
            return false;

        if (bot->GetExactDist2d(&foot) < line)
        {
            point.Relocate(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            return true;
        }

        float const angle =
            mainTank ? GetWyrmguardPullBackAngle(botAI) : ClampToWyrmguardHall(foot.GetAngle(bot));
        point.Relocate(foot.GetPositionX() + line * std::cos(angle), foot.GetPositionY() + line * std::sin(angle),
                       bot->GetPositionZ());
        return true;
    }

    // A direct command released the bot. The release ends with the pack fight, when the pack is dead and when the
    // leader is out of the station range (see TrackWyrmguardPack). A bot that flees takes no part in the pull.
    bool IsWyrmguardReleased(PlayerbotAI* botAI)
    {
        if (botAI->HasStrategy("passive", BOT_STATE_NON_COMBAT))
            return true;

        Player* bot = botAI->GetBot();
        return IsWyrmguardGuidReleased(bot, bot->GetGUID()) &&
               IsLeaderNearWyrmguardPack(GetWyrmguardLeader(botAI), WYRMGUARD_FOOT,
                                         WYRMGUARD_STATION_LEADER_RANGE) &&
               IsWyrmguardPackAlive(bot);
    }

    // Only where a command of the leader can release the bot.
    bool IsWyrmguardFollowHeld(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        return bot->GetMapId() == BWL_MAP_ID && !(PlayerbotAI::IsTank(bot) && GetAssignedWyrmguard(botAI)) &&
               IsLeaderNearWyrmguardPack(GetWyrmguardLeader(botAI), WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) &&
               !IsWyrmguardReleased(botAI) && IsWyrmguardHoldActive(botAI);
    }

    void NoteWyrmguardRelease(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Player* leader = GetWyrmguardLeader(botAI);
        if (bot->GetMapId() != BWL_MAP_ID ||
            !IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) ||
            !IsWyrmguardPackAlive(bot))
            return;

        if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
            state->released.insert(bot->GetGUID());
    }

    bool IsWyrmguardMainTankWaiting(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        return PlayerbotAI::IsTank(bot) && !bot->IsInCombat() && IsWyrmguardPackEngaged(bot) &&
               !IsWyrmguardReleased(botAI) && GetWyrmguardWaitLine(botAI) > 0.0f;
    }

    // The bot tank tagged the pack or Krixix on a pull command. The pull keeps every other action of the bot from running
    // until the bot is back where it got the command, so it must end here.
    bool IsWyrmguardPullTagged(PlayerbotAI* botAI)
    {
        PullStrategy const* pull = PlayerbotAI::IsTank(botAI->GetBot()) ? PullStrategy::Get(botAI) : nullptr;
        Unit const* target = pull && pull->HasPullStarted() ? pull->GetTarget() : nullptr;
        return target && (IsPackWyrmguard(target) || IsWyrmguardPackKrixix(target)) && target->IsInCombat();
    }

    // The nearest Wyrmguard that is on the bot and within WYRMGUARD_PULL_BACK_DISTANCE of the foot.
    Unit* FindWyrmguardToPullBack(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Unit* nearest = nullptr;
        for (Unit* wyrmguard : GetWyrmguardAttackers(botAI))
        {
            if (wyrmguard->GetVictim() != bot ||
                wyrmguard->GetExactDist2d(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y) >= WYRMGUARD_PULL_BACK_DISTANCE)
                continue;

            if (!nearest || bot->GetExactDist(wyrmguard) < bot->GetExactDist(nearest))
                nearest = wyrmguard;
        }
        return nearest;
    }

    std::vector<Unit*> GetUnengagedDrakes(Player* bot)
    {
        std::vector<Unit*> drakes;
        for (BlackwingLairNPCs const npc : { BlackwingLairNPCs::NPC_FIREMAW, BlackwingLairNPCs::NPC_FLAMEGOR,
                                             BlackwingLairNPCs::NPC_EBONROC, BlackwingLairNPCs::NPC_CHROMAGGUS })
        {
            Creature* drake = bot->FindNearestCreature(static_cast<uint32>(npc), DRAKE_SEARCH_RANGE);
            if (drake && !drake->IsInCombat())
                drakes.push_back(drake);
        }
        return drakes;
    }

    // A bot already inside the radius may still step away from the drake.
    bool IsStepTowardsDrake(Player const* bot, std::vector<Unit*> const& drakes, float x, float y)
    {
        for (Unit const* drake : drakes)
        {
            float const distance = drake->GetDistance2d(x, y);
            if (distance < DRAKE_SAFE_DISTANCE && distance < drake->GetDistance2d(bot))
                return true;
        }
        return false;
    }
}
