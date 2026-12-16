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
    static constexpr uint8 WYRMGUARD_PACK_SIZE = 3;
    static constexpr float WYRMGUARD_HOME_TOLERANCE = 5.0f;
    static constexpr float WYRMGUARD_MARK_RANGE = 80.0f;
    static constexpr float WYRMGUARD_PACK_RADIUS = 20.0f;
    static constexpr uint32 WYRMGUARD_HOLD_LIMIT_MS = 20 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_PACK_GAP_MS = 30 * IN_MILLISECONDS;
    static constexpr float DRAKE_SEARCH_RANGE = 55.0f;
    // A step that ends inside this distance can pull the drake.
    static constexpr float DRAKE_SAFE_DISTANCE = 35.0f;

    namespace
    {
        // The pack before Ebonroc. Each Wyrmguard belongs to the slot of its spawn point, so the others keep their tank
        // when one of them dies.
        std::array<Position, WYRMGUARD_PACK_SIZE> const WYRMGUARD_HOMES = {
            Position(-7400.41f, -961.01f, 465.14f), Position(-7394.61f, -956.29f, 465.15f),
            Position(-7389.70f, -951.74f, 465.15f)};

        struct WyrmguardHold
        {
            uint32 startedMs = 0;
            uint32 lastSeenMs = 0;
        };

        std::mutex wyrmguardHoldMutex;
        std::unordered_map<uint32, WyrmguardHold> wyrmguardHolds;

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

        // Star, Circle and Diamond: a player moves one onto a tank to give that tank the slot, as at Twin Emperors.
        constexpr std::array<uint8, WYRMGUARD_PACK_SIZE> WYRMGUARD_SLOT_ICONS = {
            RtiTargetValue::starIndex, RtiTargetValue::circleIndex, RtiTargetValue::diamondIndex};

        // The bot tanks in the instance, the flagged main tank first. Dead ones keep their place, so a death moves
        // nobody else.
        std::vector<Player*> GetWyrmguardBotTanks(Group* group, Player* bot)
        {
            ObjectGuid mainTank;
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                if (slot.flags & MEMBER_FLAG_MAINTANK)
                    mainTank = slot.guid;
            }

            std::vector<Player*> tanks;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || !GET_PLAYERBOT_AI(member) || !bot->IsInMap(member) || !PlayerbotAI::IsTank(member))
                    continue;

                tanks.insert(member->GetGUID() == mainTank ? tanks.begin() : tanks.end(), member);
            }
            return tanks;
        }

        Player* GetMarkedHumanTank(Group* group, Player* bot, uint8 slot)
        {
            ObjectGuid const guid = group->GetTargetIcon(WYRMGUARD_SLOT_ICONS[slot]);
            Player* player = guid.IsPlayer() && group->IsMember(guid) ? ObjectAccessor::GetPlayer(bot->GetMap(), guid)
                                                                      : nullptr;
            return player && !GET_PLAYERBOT_AI(player) && bot->IsInMap(player) && PlayerbotAI::IsTank(player)
                       ? player
                       : nullptr;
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

    // A marked human tank or else the next bot tank in order owns slot i, so one death moves no other slot. If the
    // owner is dead, a living bot tank that holds none takes it, and a tank holds two only if every living bot tank
    // already holds one.
    std::vector<WyrmguardOwnerGuids> CalculateWyrmguardOwners(PlayerbotAI* botAI)
    {
        std::vector<WyrmguardOwnerGuids> owners;
        Player* bot = botAI->GetBot();
        Group* group = bot->GetGroup();
        std::vector<Unit*> const wyrmguards = GetWyrmguardAttackers(botAI);
        if (wyrmguards.empty() || !group)
            return owners;

        std::vector<Player*> const tanks = GetWyrmguardBotTanks(group, bot);
        std::array<Player*, WYRMGUARD_PACK_SIZE> slotOwners = {};
        size_t next = 0;
        for (uint8 slot = 0; slot < WYRMGUARD_PACK_SIZE; ++slot)
        {
            slotOwners[slot] = GetMarkedHumanTank(group, bot, slot);
            if (!slotOwners[slot] && next < tanks.size())
                slotOwners[slot] = tanks[next++];
        }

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
                if (tank->IsAlive() && (!standIn || holds < standInHolds))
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

    // The owners of the Wyrmguards in combat, from the cached value. A Wyrmguard that is gone, dead or out of combat is
    // left out. An owner that is dead or gone resets the value, so that the next read has the stand-in.
    WyrmguardOwners GetWyrmguardOwners(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        auto* cached = botAI->GetAiObjectContext()->GetValue<std::vector<WyrmguardOwnerGuids>>("bwl wyrmguard owners");
        WyrmguardOwners owners;
        bool stale = false;
        for (WyrmguardOwnerGuids const& entry : cached->Get())
        {
            Unit* wyrmguard = botAI->GetUnit(entry.wyrmguard);
            if (!wyrmguard || !wyrmguard->IsAlive() || !wyrmguard->IsInCombat())
                continue;

            Player* owner = entry.owner.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(bot->GetMap(), entry.owner);
            stale |= !entry.owner.IsEmpty() && (!owner || !owner->IsAlive());
            owners.emplace_back(wyrmguard, owner);
        }

        if (stale)
            cached->Reset();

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
        WyrmguardHold& hold = wyrmguardHolds[bot->GetInstanceId()];
        bool const started = !hold.lastSeenMs || getMSTimeDiff(hold.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS;
        if (started)
        {
            hold.startedMs = now;
            for (auto it = wyrmguardHolds.begin(); it != wyrmguardHolds.end();)
            {
                bool const stale = getMSTimeDiff(it->second.lastSeenMs, now) >= WYRMGUARD_PACK_GAP_MS;
                it = stale && &it->second != &hold ? wyrmguardHolds.erase(it) : std::next(it);
            }
        }

        hold.lastSeenMs = now;
        return started;
    }

    bool IsWyrmguardHoldRunning(Player* bot)
    {
        std::lock_guard<std::mutex> lock(wyrmguardHoldMutex);
        auto const it = wyrmguardHolds.find(bot->GetInstanceId());
        return it != wyrmguardHolds.end() && getMSTimeDiff(it->second.startedMs, getMSTime()) < WYRMGUARD_HOLD_LIMIT_MS;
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
            if (distance < closestDistance)
            {
                closest = wyrmguard;
                closestDistance = distance;
            }
        }
        return closest && closest->GetVictim() != bot ? closest : nullptr;
    }

    // The nearest other Wyrmguard that is inside the War Stomp spacing of this one.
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

    // Before the pull the pack shows the icon of its slot on each Wyrmguard, if the bot is near it. In the fight the
    // Wyrmguard that dies next has Skull. Returns true when it changes an icon.
    bool MarkWyrmguards(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        Group* group = bot->GetGroup();
        if (!group || !EncounterHelpers::IsMechanicTrackerBot(bot, BWL_MAP_ID))
            return false;

        std::vector<Unit*> const wyrmguards = GetWyrmguardAttackers(botAI);
        if (!wyrmguards.empty())
        {
            return IsIconFree(bot, group, RtiTargetValue::skullIndex) &&
                   EncounterHelpers::MarkTargetWithSkull(bot, GetWyrmguardKillTarget(wyrmguards));
        }

        if (EncounterHelpers::ClearStrategyTargetIcon(
                bot, RtiTargetValue::skullIndex, {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)}))
            return true;

        if (!IsNearWyrmguardPack(bot))
            return false;

        for (ObjectGuid const guid : EncounterHelpers::FindCreatureGuidsAround(
                 bot, WYRMGUARD_HOMES[1], WYRMGUARD_PACK_RADIUS,
                 {static_cast<uint32>(BlackwingLairNPCs::NPC_DEATH_TALON_WYRMGUARD)}))
        {
            Creature* wyrmguard = ObjectAccessor::GetCreature(*bot, guid);
            uint8 slot = 0;
            if (wyrmguard && FindWyrmguardSlot(wyrmguard, slot) && IsIconFree(bot, group, WYRMGUARD_SLOT_ICONS[slot]) &&
                EncounterHelpers::MarkTargetWithIcon(bot, wyrmguard, WYRMGUARD_SLOT_ICONS[slot]))
                return true;
        }
        return false;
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
