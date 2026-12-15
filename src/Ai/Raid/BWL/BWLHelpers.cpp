/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BWLHelpers.h"
#include "AiObjectContext.h"
#include "Group.h"
#include "GroupReference.h"
#include "Playerbots.h"
#include <array>
#include <iterator>
#include <mutex>
#include <unordered_map>

namespace BlackwingLairHelpers
{
    static constexpr uint8 WYRMGUARD_PACK_SIZE = 3;
    static constexpr float WYRMGUARD_HOME_TOLERANCE = 5.0f;
    static constexpr uint32 WYRMGUARD_HOLD_LIMIT_MS = 20 * IN_MILLISECONDS;
    static constexpr uint32 WYRMGUARD_PACK_GAP_MS = 30 * IN_MILLISECONDS;
    static constexpr float DRAKE_SEARCH_RANGE = 55.0f;
    // A step that ends inside this is a step towards pulling the drake too.
    static constexpr float DRAKE_SAFE_DISTANCE = 35.0f;

    namespace
    {
        // Each Wyrmguard belongs to the slot of its spawn point, so the rest keep their tank when one of them dies.
        struct WyrmguardPack
        {
            std::array<Position, WYRMGUARD_PACK_SIZE> homes;
        };

        std::array<WyrmguardPack, 2> const WYRMGUARD_PACKS = {{
            // Before Ebonroc.
            { {{ Position(-7400.41f, -961.01f, 465.14f), Position(-7394.61f, -956.29f, 465.15f),
                 Position(-7389.70f, -951.74f, 465.15f) }} },
            // Before Chromaggus.
            { {{ Position(-7450.65f, -1035.77f, 477.00f), Position(-7443.51f, -1045.13f, 477.02f),
                 Position(-7437.04f, -1053.58f, 477.04f) }} },
        }};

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
            for (WyrmguardPack const& pack : WYRMGUARD_PACKS)
            {
                for (uint8 i = 0; i < WYRMGUARD_PACK_SIZE; ++i)
                {
                    if (home.GetExactDist(&pack.homes[i]) < WYRMGUARD_HOME_TOLERANCE)
                    {
                        slot = i;
                        return true;
                    }
                }
            }
            return false;
        }

        // Every tank on the map, the flagged main tank first. Dead ones keep their place, so a death moves nobody else.
        std::vector<Player*> GetWyrmguardTanks(Player* bot)
        {
            std::vector<Player*> tanks;
            Group* group = bot->GetGroup();
            if (!group)
                return tanks;

            ObjectGuid mainTank;
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
            {
                if (slot.flags & MEMBER_FLAG_MAINTANK)
                    mainTank = slot.guid;
            }

            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (!member || member->GetMapId() != bot->GetMapId() || !PlayerbotAI::IsTank(member))
                    continue;

                tanks.insert(member->GetGUID() == mainTank ? tanks.begin() : tanks.end(), member);
            }
            return tanks;
        }

        // A dead tank's Wyrmguard goes to the next living tank. Returns the number of tanks if none is left.
        size_t GetOwnerIndex(std::vector<Player*> const& tanks, uint8 slot)
        {
            for (size_t i = 0; i < tanks.size(); ++i)
            {
                size_t const owner = (slot + i) % tanks.size();
                if (tanks[owner]->IsAlive())
                    return owner;
            }
            return tanks.size();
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

    // The lone Wyrmguard with the Overseers spawns on no pack slot, so it is not a pack Wyrmguard.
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

    // The tank's Wyrmguard, the one it does not hold yet if it has several.
    Unit* GetAssignedWyrmguard(PlayerbotAI* botAI)
    {
        std::vector<Unit*> const wyrmguards = GetWyrmguardAttackers(botAI);
        if (wyrmguards.empty())
            return nullptr;

        Player* bot = botAI->GetBot();
        std::vector<Player*> const tanks = GetWyrmguardTanks(bot);
        Unit* assigned = nullptr;
        for (Unit* wyrmguard : wyrmguards)
        {
            uint8 slot = 0;
            if (!FindWyrmguardSlot(wyrmguard, slot))
                continue;

            size_t const owner = GetOwnerIndex(tanks, slot);
            if (owner == tanks.size() || tanks[owner] != bot)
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

    bool IsAssignedToOtherTank(Player* bot, Unit const* wyrmguard)
    {
        uint8 slot = 0;
        if (!FindWyrmguardSlot(wyrmguard, slot))
            return false;

        std::vector<Player*> const tanks = GetWyrmguardTanks(bot);
        size_t const owner = GetOwnerIndex(tanks, slot);
        return owner != tanks.size() && tanks[owner] != bot;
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
            float const distance = wyrmguard->GetExactDist(other);
            if (other != wyrmguard && distance < nearestDistance)
            {
                nearest = other;
                nearestDistance = distance;
            }
        }
        return nearest;
    }

    bool AreWyrmguardsHeldAndSpread(std::vector<Unit*> const& wyrmguards)
    {
        for (size_t i = 0; i < wyrmguards.size(); ++i)
        {
            Unit* victim = wyrmguards[i]->GetVictim();
            Player* tank = victim ? victim->ToPlayer() : nullptr;
            if (!tank || !PlayerbotAI::IsTank(tank))
                return false;

            for (size_t j = i + 1; j < wyrmguards.size(); ++j)
            {
                if (wyrmguards[i]->GetExactDist(wyrmguards[j]) < WYRMGUARD_SPREAD_DISTANCE)
                    return false;
            }
        }
        return true;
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
