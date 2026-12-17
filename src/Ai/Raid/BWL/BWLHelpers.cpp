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
#include <iterator>
#include <mutex>
#include <unordered_map>

namespace BlackwingLairHelpers
{
    static constexpr float WYRMGUARD_HOME_TOLERANCE = 5.0f;
    static constexpr float WYRMGUARD_MARK_RANGE = 80.0f;
    static constexpr uint32 WYRMGUARD_HOLD_LIMIT_MS = 20 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_PACK_GAP_MS = 30 * IN_MILLISECONDS;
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
    bool StartWyrmguardHold(Player* bot)
    {
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        uint32 const now = getMSTime();
        WyrmguardInstanceState& hold = wyrmguardHolds[bot->GetInstanceId()];
        bool const started = !hold.lastSeenMs || getMSTimeDiff(hold.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS;
        if (started)
        {
            hold.startedMs = now;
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
