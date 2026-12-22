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
            // unengaged again.
            bool packEngaged = false;
            uint32 engagedMs = 0;
            ObjectGuid firstVictim;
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
            // The bots that a direct command released from their station or wait point, until the pack fight ends.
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

        // The caller holds wyrmguardHoldMutex.
        WyrmguardInstanceState* FindWyrmguardState(Player const* bot)
        {
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            return it != wyrmguardHolds.end() ? &it->second : nullptr;
        }

        // The leader has been in combat for the tag flight grace. A ranged tag puts the leader in combat when it is
        // cast and the pack when it lands, and the pack reads as unengaged until then.
        bool IsLeaderPastTagFlight(Player* bot, Player const* leader)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState* state = FindWyrmguardState(bot);
            if (!leader->IsInCombat())
            {
                if (state)
                    state->leaderCombatMs = 0;
                return false;
            }

            if (!state)
                return true;

            uint32 const now = getMSTime();
            if (!state->leaderCombatMs)
                state->leaderCombatMs = now;

            return getMSTimeDiff(state->leaderCombatMs, now) >= WYRMGUARD_TAG_FLIGHT_GRACE_MS;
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

        // The list of the instance, shared by the raid, so that the cost is one search for all bots.
        GuidVector GetInstanceGuids(Player* bot, EncounterHelpers::InstanceObjectList WyrmguardInstanceState::*list,
                                    uint32 intervalMs, GuidVector (*search)(Player*))
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            return EncounterHelpers::GetInstanceObjectList(wyrmguardHolds[bot->GetInstanceId()].*list, intervalMs, bot,
                                                           search);
        }

        // The search sees the pack only at home, and the fight takes it away, so every GUID it ever found stays.
        GuidVector GetWyrmguardPackGuids(Player* bot)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState& state = wyrmguardHolds[bot->GetInstanceId()];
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
            for (ObjectGuid const& guid : GetInstanceGuids(bot, &WyrmguardInstanceState::ebonroc,
                                                           EBONROC_CACHE_INTERVAL_MS, FindEbonrocGuids))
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
            GuidVector const guids = GetWyrmguardPackGuids(bot);
            for (ObjectGuid const& guid : guids)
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

        // The angle from the foot of Ebonroc's ramp to the leader, or to the bot if it has none.
        float GetLeaderPullBackAngle(PlayerbotAI* botAI)
        {
            Position const foot(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);
            Player* leader = GetWyrmguardLeader(botAI);
            return leader ? foot.GetAngle(leader->GetPositionX(), leader->GetPositionY())
                          : foot.GetAngle(botAI->GetBot());
        }

        // A pack fight runs while a Wyrmguard was in combat in the last WYRMGUARD_PACK_GAP_MS.
        bool IsWyrmguardPackFightRunning(WyrmguardInstanceState const& state)
        {
            return state.lastSeenMs && getMSTimeDiff(state.lastSeenMs, getMSTime()) < WYRMGUARD_PACK_GAP_MS;
        }

        bool IsWyrmguardPackFightRunning(Player* bot)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            return it != wyrmguardHolds.end() && IsWyrmguardPackFightRunning(it->second);
        }

        void RememberSkull(Player* bot, ObjectGuid guid)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            wyrmguardHolds[bot->GetInstanceId()].skull = guid;
        }

        // The Skull that this module set, on a Wyrmguard that is left over after the fight.
        bool IsLeftoverSkull(Player* bot, ObjectGuid guid)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            return it != wyrmguardHolds.end() && it->second.skull == guid && !IsWyrmguardPackFightRunning(it->second);
        }

        // The distance from the foot, on the pull back angle, where the main tank waits: the puller dies before a tank
        // 55 yd out reaches it, so the tank stands as near as the aggro of Ebonroc and the pack allows.
        float GetMainTankWaitDistance(float angle)
        {
            Position const krixix(-7398.43f, -966.97f, 465.0f);
            float distance = EBONROC_WAIT_CLEARANCE;
            for (; distance < WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH; distance += 0.5f)
            {
                float const x = EBONROC_RAMP_FOOT_X + distance * std::cos(angle);
                float const y = EBONROC_RAMP_FOOT_Y + distance * std::sin(angle);
                bool clear = krixix.GetExactDist2d(x, y) >= WYRMGUARD_WAIT_CLEARANCE;
                for (Position const& home : WYRMGUARD_HOMES)
                    clear = clear && home.GetExactDist2d(x, y) >= WYRMGUARD_WAIT_CLEARANCE;

                if (clear)
                    break;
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

        // True while a pack Wyrmguard is alive and in combat. Each change of the answer is written to the state of the
        // instance, with the time and the first victim of the engagement.
        bool IsWyrmguardPackEngaged(Player* bot)
        {
            bool engaged = false;
            ObjectGuid victim;
            for (ObjectGuid const& guid : GetWyrmguardPackGuids(bot))
            {
                Creature const* wyrmguard = ObjectAccessor::GetCreature(*bot, guid);
                if (!wyrmguard || !wyrmguard->IsAlive() || !wyrmguard->IsInCombat() || !IsPackWyrmguard(wyrmguard))
                    continue;

                engaged = true;
                Unit const* wyrmguardVictim = wyrmguard->GetVictim();
                if (!victim && wyrmguardVictim)
                    victim = wyrmguardVictim->GetGUID();
            }

            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState* state = FindWyrmguardState(bot);
            if (!state)
                return engaged;

            if (engaged && !state->packEngaged)
            {
                state->packEngaged = true;
                state->engagedMs = getMSTime();
                state->firstVictim = victim;
                state->heldApartMs = 0;
            }
            else if (engaged && !state->firstVictim)
                state->firstVictim = victim;
            else if (!engaged && state->packEngaged)
            {
                state->packEngaged = false;
                state->engagedMs = 0;
                state->firstVictim = ObjectGuid::Empty;
                state->heldApartMs = 0;
                state->released.clear();
                state->heldPulls.clear();
            }
            return engaged;
        }

        struct WyrmguardEngagement
        {
            bool engaged = false;
            uint32 engagedMs = 0;
            ObjectGuid firstVictim;
        };

        WyrmguardEngagement GetWyrmguardEngagement(Player* bot)
        {
            WyrmguardEngagement engagement;
            engagement.engaged = IsWyrmguardPackEngaged(bot);
            if (!engagement.engaged)
                return engagement;

            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            if (WyrmguardInstanceState const* state = FindWyrmguardState(bot))
            {
                engagement.engagedMs = state->engagedMs;
                engagement.firstVictim = state->firstVictim;
            }
            return engagement;
        }

        // Held and apart counts only after WYRMGUARD_HOLD_SETTLE_MS without a break. The time is per instance, and a
        // bot that sees a break starts it again.
        bool IsWyrmguardPackSettled(Player* bot, bool heldApart)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState* state = FindWyrmguardState(bot);
            if (!state)
                return heldApart;

            if (!heldApart)
            {
                state->heldApartMs = 0;
                return false;
            }

            uint32 const now = getMSTime();
            if (!state->heldApartMs)
                state->heldApartMs = now;

            return getMSTimeDiff(state->heldApartMs, now) >= WYRMGUARD_HOLD_SETTLE_MS;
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
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
            {
                state->lastCall = WyrmguardEbonrocCall::None;
                state->observed = WyrmguardEbonrocCall::None;
            }
        }

        bool IsWyrmguardGuidReleased(Player const* bot, ObjectGuid guid)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            return state && state->released.find(guid) != state->released.end();
        }

        // A direct command released the bot. The release ends with the pack fight (cleared where the pack goes from
        // engaged to unengaged), when the pack is dead and when the leader is out of the station range.
        bool IsWyrmguardReleased(PlayerbotAI* botAI)
        {
            Player* bot = botAI->GetBot();
            if (!IsWyrmguardGuidReleased(bot, bot->GetGUID()))
                return false;

            Player* leader = GetWyrmguardLeader(botAI);
            if (IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) &&
                IsWyrmguardPackAlive(bot))
                return true;

            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
                state->released.clear();
            return false;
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
    // at least EBONROC_PULL_CLEARANCE from the foot, so that the pack is back before he walks down again.
    bool IsEbonrocClearForPull(Player* bot)
    {
        Creature const* ebonroc = FindEbonroc(bot);
        if (!ebonroc)
            return true;

        float const dx = ebonroc->GetPositionX() - EBONROC_RAMP_FOOT_X;
        float const dy = ebonroc->GetPositionY() - EBONROC_RAMP_FOOT_Y;
        float const facing = ebonroc->GetOrientation();
        bool const walksAway = std::cos(facing) * dx + std::sin(facing) * dy > 0.0f;
        return !ebonroc->IsInCombat() && ebonroc->isMoving() && walksAway &&
               std::hypot(dx, dy) >= EBONROC_PULL_CLEARANCE;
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

    // Shared by the raid. At the start of a pack fight (no Wyrmguard in combat for 30 s before) it locks the pull back
    // angle and prunes the stale state of other instances; returns true when it starts one.
    bool StartWyrmguardHold(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        float const pullAngle = GetLeaderPullBackAngle(botAI);
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        uint32 const now = getMSTime();
        WyrmguardInstanceState& hold = wyrmguardHolds[bot->GetInstanceId()];
        bool const started = !hold.lastSeenMs || getMSTimeDiff(hold.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS;
        if (started)
        {
            hold.pullAngle = pullAngle;
            hold.pullAngleLocked = true;
            for (auto it = wyrmguardHolds.begin(); it != wyrmguardHolds.end();)
            {
                // A raid that waits for its pull keeps its entry: its leader is near (lastNearMs) or a bot is released.
                WyrmguardInstanceState const& other = it->second;
                bool const stale = !other.skull && other.released.empty() &&
                                   getMSTimeDiff(other.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS &&
                                   getMSTimeDiff(other.lastNearMs, now) >= WYRMGUARD_PACK_GAP_MS;
                it = stale && &it->second != &hold ? wyrmguardHolds.erase(it) : std::next(it);
            }
        }

        hold.lastSeenMs = now;
        return started;
    }

    bool IsWyrmguardInstanceStale(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (bot->GetMapId() != BWL_MAP_ID ||
            IsLeaderNearWyrmguardPack(GetWyrmguardLeader(botAI), WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE))
            return false;

        ObjectGuid skull;
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            uint32 const now = getMSTime();
            // The list reads make an entry without encounter data anywhere in the instance: that one is not stale.
            if (!state || (!state->lastSeenMs && !state->lastNearMs && !state->skull && state->released.empty() &&
                           state->heldPulls.empty()))
                return false;

            if (IsWyrmguardPackFightRunning(*state) ||
                (state->lastNearMs && getMSTimeDiff(state->lastNearMs, now) < WYRMGUARD_PACK_GAP_MS))
                return false;

            skull = state->skull;
        }

        // Only the bot that sets and clears the Skull may drop a state that holds it.
        return !skull || EncounterHelpers::IsMechanicTrackerBot(bot, BWL_MAP_ID);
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

    // The pack Wyrmguards of the instance list that are alive and in combat, as IsWyrmguardPackEngaged reads them.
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

    // Reads the instance list, because the attackers value and the 1 s hold trigger lag the engagement. One moment
    // apart in the spread gives the off-tanks too little threat, so the pack must stay held and apart.
    bool IsWyrmguardHoldActive(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        WyrmguardEngagement const engagement = GetWyrmguardEngagement(bot);
        if (!engagement.engaged)
            return false;

        if (engagement.engagedMs && getMSTimeDiff(engagement.engagedMs, getMSTime()) >= WYRMGUARD_HOLD_LIMIT_MS)
            return false;

        return !IsWyrmguardPackSettled(bot, AreWyrmguardsHeldAndSpread(botAI, GetEngagedPackWyrmguards(bot)));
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

            RememberSkull(bot, target->GetGUID());
            return true;
        }

        ObjectGuid const marked = group->GetTargetIcon(RtiTargetValue::skullIndex);
        Unit const* unit = marked ? ObjectAccessor::GetUnit(*bot, marked) : nullptr;
        if (unit && unit->IsAlive() && !IsLeftoverSkull(bot, marked))
            return false;

        if (!EncounterHelpers::ClearStrategyTargetIcon(
                bot, RtiTargetValue::skullIndex, {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)}))
            return false;

        RememberSkull(bot, ObjectGuid::Empty);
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
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(botAI->GetBot()->GetInstanceId());
            if (it != wyrmguardHolds.end() && it->second.pullAngleLocked && IsWyrmguardPackFightRunning(it->second))
                return it->second.pullAngle;
        }
        return GetLeaderPullBackAngle(botAI);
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
            Player const* tank = tanks[slot];
            Position station;
            if (tank && tank->IsAlive() && !tank->IsInCombat() &&
                !IsWyrmguardGuidReleased(botAI->GetBot(), tank->GetGUID()) &&
                GetWyrmguardStationOfSlot(botAI, slot, tank->GetPositionZ(), station) &&
                tank->GetExactDist2d(station) >= WYRMGUARD_STATION_RADIUS)
                return false;
        }
        return true;
    }

    // The off-tank waits at its station until its Wyrmguard is on it, dead, or on neither first victim nor main tank.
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

        WyrmguardEngagement const engagement = GetWyrmguardEngagement(bot);
        if (!engagement.engaged)
            return !IsLeaderPastTagFlight(bot, leader);

        Unit const* own = FindOwnWyrmguard(botAI);
        if (!own)
            return false;

        if (!own->IsInCombat())
            return true;

        Unit const* victim = own->GetVictim();
        if (victim == bot)
            return false;

        if (getMSTimeDiff(engagement.engagedMs, getMSTime()) >= WYRMGUARD_STATION_TAKE_BOUND_MS &&
            bot->GetExactDist(own) > WYRMGUARD_TAKE_RANGE)
            return false;

        // A healer after an evade is not the puller: the first victim holds only as the leader or the main tank.
        bool const puller = (engagement.firstVictim == leader->GetGUID() && leader->IsAlive()) ||
                            (mainTank && engagement.firstVictim == mainTank->GetGUID());
        return !victim || !engagement.firstVictim || victim == mainTank ||
               (victim->GetGUID() == engagement.firstVictim && puller);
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
        if (!target)
            return;

        Player* bot = botAI->GetBot();
        uint32 const now = getMSTime();
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
            state->heldPulls[bot->GetGUID()] = {target->GetGUID(), now};
    }

    bool HasWyrmguardHeldPull(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        ObjectGuid targetGuid;
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            WyrmguardInstanceState const* state = FindWyrmguardState(bot);
            if (!state)
                return false;

            auto const it = state->heldPulls.find(bot->GetGUID());
            if (it == state->heldPulls.end() ||
                getMSTimeDiff(it->second.second, getMSTime()) >= sPlayerbotAIConfig.ExpireActionTime)
                return false;

            targetGuid = it->second.first;
        }

        return IsWyrmguardTagHeld(botAI, botAI->GetUnit(targetGuid));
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

        // Read before the lock: these helpers take it themselves.
        WyrmguardEbonrocCall state = WyrmguardEbonrocCall::Wait;
        if (IsEbonrocClearForPull(bot))
            state = AreWyrmguardStationsTaken(botAI) ? WyrmguardEbonrocCall::Clear : WyrmguardEbonrocCall::Position;

        uint32 const now = getMSTime();
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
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
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        if (WyrmguardInstanceState* instance = FindWyrmguardState(botAI->GetBot()))
        {
            instance->lastCall = call;
            instance->lastCallMs = getMSTime();
        }
    }

    bool NoteWyrmguardRefusal(PlayerbotAI* botAI, Player const* requester, std::string const& actionName)
    {
        uint32 const now = getMSTime();
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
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
        WyrmguardEngagement const engagement = GetWyrmguardEngagement(bot);
        if (GetWyrmguardMainTank(botAI) != bot)
            return IsLeaderPastTagFlight(bot, leader) || engagement.engaged ? 0.0f : WYRMGUARD_RAID_WAIT_DISTANCE;

        if (bot->IsInCombat() || (!engagement.engaged && IsLeaderPastTagFlight(bot, leader)))
            return 0.0f;

        Unit const* own = FindOwnWyrmguard(botAI);
        if (own && own->IsInCombat() && own->GetVictim() == bot)
            return 0.0f;

        bool const waits = !engagement.engaged ||
                           getMSTimeDiff(engagement.engagedMs, getMSTime()) < WYRMGUARD_STATION_TAKE_BOUND_MS ||
                           (own && bot->GetExactDist(own) <= WYRMGUARD_TAKE_RANGE);
        return waits ? GetMainTankWaitDistance(GetWyrmguardPullBackAngle(botAI)) : 0.0f;
    }

    // The main tank waits by the puller's hold point, also through the tag; the others on the line, a bot nearer stays.
    bool GetWyrmguardWaitPoint(PlayerbotAI* botAI, Position& point)
    {
        Player* bot = botAI->GetBot();
        // First, so that a release ends when the leader is out of range, where the line is 0.
        if (IsWyrmguardReleased(botAI))
            return false;

        float const line = GetWyrmguardWaitLine(botAI);
        if (line <= 0.0f)
            return false;

        Position const foot(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y, EBONROC_RAMP_FOOT_Z);
        Player* leader = GetWyrmguardLeader(botAI);
        // The main tank waits while the leader is inside the end of the pull back, whatever its wait point is.
        bool const mainTank = GetWyrmguardMainTank(botAI) == bot;
        float const leaderLimit = mainTank ? WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH : line;
        if (!leader || (!IsWyrmguardPackEngaged(bot) && !IsLeaderNearWyrmguardPack(leader, foot, leaderLimit)))
            return false;

        if (bot->GetExactDist2d(&foot) < line)
        {
            point.Relocate(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            return true;
        }

        float const towardsLeader = GetWyrmguardPullBackAngle(botAI);
        float angle = towardsLeader;
        if (!mainTank)
        {
            float const offset = std::remainder(foot.GetAngle(bot) - towardsLeader, 2.0f * static_cast<float>(M_PI));
            angle += std::clamp(offset, -WYRMGUARD_RAID_WAIT_SECTOR, WYRMGUARD_RAID_WAIT_SECTOR);
        }
        point.Relocate(foot.GetPositionX() + line * std::cos(angle), foot.GetPositionY() + line * std::sin(angle),
                       bot->GetPositionZ());
        return true;
    }

    void NoteWyrmguardRelease(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Player* leader = GetWyrmguardLeader(botAI);
        if (bot->GetMapId() != BWL_MAP_ID ||
            !IsLeaderNearWyrmguardPack(leader, WYRMGUARD_FOOT, WYRMGUARD_STATION_LEADER_RANGE) ||
            !IsWyrmguardPackAlive(bot))
            return;

        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        if (WyrmguardInstanceState* state = FindWyrmguardState(bot))
            state->released.insert(bot->GetGUID());
    }

    bool IsWyrmguardMainTankWaiting(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        return PlayerbotAI::IsTank(bot) && !bot->IsInCombat() && IsWyrmguardPackEngaged(bot) &&
               !IsWyrmguardReleased(botAI) && GetWyrmguardWaitLine(botAI) > 0.0f;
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
