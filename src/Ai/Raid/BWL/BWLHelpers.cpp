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
#include "LastSpellCastValue.h"
#include "Playerbots.h"
#include "PullStrategy.h"
#include "RtiTargetValue.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <mutex>
#include <unordered_map>

namespace BlackwingLairHelpers
{
    static constexpr float WYRMGUARD_HOME_TOLERANCE = 5.0f;
    static constexpr float WYRMGUARD_MARK_RANGE = 80.0f;
    static constexpr uint32 WYRMGUARD_HOLD_LIMIT_MS = 20 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_PACK_GAP_MS = 30 * IN_MILLISECONDS;
    // The pack stands within this distance of the middle home, and the list is read again after this long.
    static constexpr float WYRMGUARD_PACK_SEARCH_RADIUS = 30.0f;
    static constexpr uint32 WYRMGUARD_PACK_CACHE_INTERVAL_MS = 5 * IN_MILLISECONDS;
    // Ebonroc walks his route within this distance of its foot, and the list is read again after this long.
    static constexpr float EBONROC_SEARCH_RADIUS = 200.0f;
    static constexpr uint32 EBONROC_CACHE_INTERVAL_MS = 5 * IN_MILLISECONDS;
    // The puller walks back for this long after its tag, until a Wyrmguard has it as victim.
    static constexpr time_t WYRMGUARD_TAG_WINDOW_S = 6;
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

        struct WyrmguardInstanceState
        {
            uint32 startedMs = 0;
            uint32 lastSeenMs = 0;
            // The Wyrmguard that this module marked with Skull.
            ObjectGuid skull;
            // The pull back direction at the start of the pack fight: the stations stay put when the leader moves.
            float pullAngle = 0.0f;
            bool pullAngleLocked = false;
            EncounterHelpers::InstanceObjectList pack;
            EncounterHelpers::InstanceObjectList ebonroc;
        };

        std::mutex wyrmguardHoldMutex;
        std::unordered_map<uint32, WyrmguardInstanceState> wyrmguardHolds;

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

        // At least one Wyrmguard of the pack is alive.
        bool IsWyrmguardPackAlive(Player* bot)
        {
            GuidVector const guids = GetInstanceGuids(bot, &WyrmguardInstanceState::pack,
                                                      WYRMGUARD_PACK_CACHE_INTERVAL_MS, FindWyrmguardPackGuids);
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
            return leader ? leader : botAI->GetMaster();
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

        bool IsWyrmguardHoldRunning(Player* bot)
        {
            std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
            auto const it = wyrmguardHolds.find(bot->GetInstanceId());
            return it != wyrmguardHolds.end() && it->second.startedMs &&
                   getMSTimeDiff(it->second.startedMs, getMSTime()) < WYRMGUARD_HOLD_LIMIT_MS;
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

    // Shared by the raid, so a bot that joins late does not wait on its own. A gap of 30 s without a Wyrmguard in
    // combat ends the pack. Returns true when this call starts the window.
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
            hold.startedMs = now;
            hold.pullAngle = pullAngle;
            hold.pullAngleLocked = true;
            for (auto it = wyrmguardHolds.begin(); it != wyrmguardHolds.end();)
            {
                bool const stale =
                    !it->second.skull && getMSTimeDiff(it->second.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS;
                it = stale && &it->second != &hold ? wyrmguardHolds.erase(it) : std::next(it);
            }
        }

        hold.lastSeenMs = now;
        return started;
    }

    bool IsWyrmguardHoldActive(PlayerbotAI* botAI)
    {
        return IsWyrmguardHoldRunning(botAI->GetBot()) &&
               !AreWyrmguardsHeldAndSpread(botAI, GetWyrmguardAttackers(botAI));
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

    bool GetWyrmguardSideAngle(PlayerbotAI* botAI, float& angle, float* sign)
    {
        int const slot = GetWyrmguardTankSlot(botAI);
        if (slot < 1 || !GetWyrmguardLeader(botAI))
            return false;

        float const side = slot == 1 ? 1.0f : -1.0f;
        angle = GetWyrmguardPullBackAngle(botAI) + side * M_PI_2;
        if (sign)
            *sign = side;

        return true;
    }

    bool GetWyrmguardStation(PlayerbotAI* botAI, Position& station)
    {
        float side;
        if (!GetWyrmguardSideAngle(botAI, side))
            return false;

        float const angle = GetWyrmguardPullBackAngle(botAI);
        float const distance = WYRMGUARD_PULL_BACK_DISTANCE + WYRMGUARD_PULL_BACK_REACH;
        station.Relocate(EBONROC_RAMP_FOOT_X + distance * std::cos(angle) + WYRMGUARD_STATION_SIDE * std::cos(side),
                         EBONROC_RAMP_FOOT_Y + distance * std::sin(angle) + WYRMGUARD_STATION_SIDE * std::sin(side),
                         botAI->GetBot()->GetPositionZ());
        return true;
    }

    // The off-tank waits at its station out of combat while the leader is near the live pack, until its own Wyrmguard
    // is gone, loose or on the off-tank. The station trigger and the multiplier for follow, assist and reach read it.
    bool IsWyrmguardStationActive(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Player* leader = GetWyrmguardLeader(botAI);
        if (!PlayerbotAI::IsTank(bot) || !leader ||
            leader->GetExactDist2d(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y) >= WYRMGUARD_STATION_LEADER_RANGE ||
            GetWyrmguardTankSlot(botAI) < 1 || !IsWyrmguardPackAlive(bot))
            return false;

        Player* puller = GetWyrmguardPuller(botAI);
        if (puller == bot || bot->IsInCombat())
            return false;

        if (GetWyrmguardAttackers(botAI).empty())
            return !leader->IsInCombat();

        // The owners come up to 500 ms after the first attacker, so no owners yet is no reason to leave.
        WyrmguardOwners const owners = GetWyrmguardOwners(botAI);
        if (owners.empty())
            return true;

        Unit const* own = GetAssignedWyrmguard(bot, owners);
        return own && puller && own->GetVictim() == puller;
    }

    // The first bot tank that is alive is the puller: the main tank, unless that one is a human or dead.
    Player* GetWyrmguardPuller(PlayerbotAI* botAI)
    {
        for (Player* tank : GetWyrmguardTanks(botAI))
        {
            if (tank && tank->IsAlive())
                return tank;
        }
        return nullptr;
    }

    // True while a bot may not pull the pack yet: only the puller pulls, and only when Ebonroc is clear and a warrior
    // is in Defensive Stance. With no bot tank nothing is held, so a human or another module can pull.
    bool IsWyrmguardPullHeld(PlayerbotAI* botAI, Unit const* target)
    {
        if (!IsPackWyrmguard(target) || target->IsInCombat())
            return false;

        Player* puller = GetWyrmguardPuller(botAI);
        if (!puller)
            return false;

        if (puller != botAI->GetBot())
            return true;

        return NeedsWyrmguardPullStance(botAI) || !IsEbonrocClearForPull(puller);
    }

    bool NeedsWyrmguardPullStance(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        return bot->getClass() == CLASS_WARRIOR && botAI->HasSpell("defensive stance") &&
               !botAI->HasAura("defensive stance", bot);
    }

    // A warrior puller takes Defensive Stance while the leader is near the live pack, before any request exists.
    bool IsWyrmguardPullStanceDue(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Player* leader = GetWyrmguardLeader(botAI);
        return NeedsWyrmguardPullStance(botAI) && !bot->IsInCombat() && leader &&
               leader->GetExactDist2d(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y) < WYRMGUARD_STATION_LEADER_RANGE &&
               GetWyrmguardPuller(botAI) == bot && IsWyrmguardPackAlive(bot);
    }

    // The request has waited for Ebonroc this long, and the puller has not tagged.
    bool IsWyrmguardPullWaitOver(PlayerbotAI* botAI, time_t extraS)
    {
        PullStrategy const* strategy = PullStrategy::Get(botAI);
        return strategy && strategy->HasPullStarted() &&
               time(nullptr) - strategy->GetPullStartTime() >= WYRMGUARD_PULL_WAIT_LIMIT_S + extraS;
    }

    // The cast of the puller on the Wyrmguard of its request: the tag is out.
    bool IsWyrmguardPullTagged(PlayerbotAI* botAI)
    {
        PullStrategy const* strategy = PullStrategy::Get(botAI);
        Unit const* target = strategy ? strategy->GetTarget() : nullptr;
        if (!IsPackWyrmguard(target) || !strategy->HasPullStarted())
            return false;

        LastSpellCast const& last = botAI->GetAiObjectContext()->GetValue<LastSpellCast&>("last spell cast")->Get();
        return last.target == target->GetGUID() && last.timer >= strategy->GetPullStartTime();
    }

    // The pack Wyrmguard that the puller cast on a moment ago and that is still near the foot.
    static Unit* FindTaggedWyrmguard(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        LastSpellCast const& last = botAI->GetAiObjectContext()->GetValue<LastSpellCast&>("last spell cast")->Get();
        if (!last.timer || time(nullptr) - last.timer >= WYRMGUARD_TAG_WINDOW_S || GetWyrmguardPuller(botAI) != bot)
            return nullptr;

        Unit* wyrmguard = botAI->GetUnit(last.target);
        if (!IsPackWyrmguard(wyrmguard) || !wyrmguard->IsAlive())
            return nullptr;

        float const footDistance = wyrmguard->GetExactDist2d(EBONROC_RAMP_FOOT_X, EBONROC_RAMP_FOOT_Y);
        return footDistance < WYRMGUARD_PULL_BACK_DISTANCE ? wyrmguard : nullptr;
    }

    // The Wyrmguard that the puller walks away from: a held one nearer to the foot than WYRMGUARD_PULL_BACK_DISTANCE,
    // else the one it cast on a moment ago, so that it walks while the tag is on its way.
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
        return nearest ? nearest : FindTaggedWyrmguard(botAI);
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
