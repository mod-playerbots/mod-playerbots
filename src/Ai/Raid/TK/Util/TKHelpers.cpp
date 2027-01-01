/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TKHelpers.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "StatsWeightCalculator.h"
#include "TKKaelthasBossAI.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <mutex>
#include <string_view>
#include <unordered_map>

using namespace EncounterHelpers;

namespace TkHelpers
{

// Shared

namespace
{

std::mutex tkStateMutex;
std::unordered_map<uint32, TkInstanceState> tkStates;

constexpr std::string_view BossName(TkBosses boss)
{
    switch (boss)
    {
        case TkBosses::DATA_ALAR:
            return "al'ar";
        case TkBosses::DATA_VOID_REAVER:
            return "void reaver";
        case TkBosses::DATA_HIGH_ASTROMANCER_SOLARIAN:
            return "high astromancer solarian";
        case TkBosses::DATA_KAELTHAS_SUNSTRIDER:
            return "kael'thas sunstrider";
        default:
            return {};
    }
}

GuidVector SortOldestFirst(GuidVector guids)
{
    std::ranges::sort(guids, [](ObjectGuid const& first, ObjectGuid const& second)
    {
        return first.GetCounter() < second.GetCounter();
    });

    return guids;
}

// The nearest living creature in the list within radius of the center.
Creature* GetNearestInList(Unit* center, GuidVector const& guids, float radius)
{
    Creature* nearest = nullptr;
    float nearestDistance = radius;
    for (ObjectGuid const& guid : guids)
    {
        Creature* creature = ObjectAccessor::GetCreature(*center, guid);
        if (!creature || !creature->IsAlive())
            continue;

        float const distance = center->GetExactDist2d(creature);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = creature;
        }
    }

    return nearest;
}

} // end anonymous namespace (Shared)

Unit* GetTkBoss(Player* bot, TkBosses boss)
{
    if (!IsBossInProgress(bot, MAP_TEMPEST_KEEP, Id(boss)))
        return nullptr;

    return FindThreatTarget(bot, BossName(boss));
}

// Living adds of one entry: Al'ar's Embers or Flame Patches, Solarium Priests, Phoenixes, or Nether
// Vapors. All but the Flame Patches and Nether Vapors come oldest first.
std::vector<Unit*> GetTkAdds(PlayerbotAI* botAI, TkNpcs npc)
{
    Player* bot = botAI->GetBot();
    TkInstanceState& state = TkState(bot->GetInstanceId());
    GuidVector const* guids = nullptr;
    switch (npc)
    {
        case TkNpcs::NPC_EMBER_OF_ALAR:
        {
            guids = &GetInstanceObjectList(
                state.alarEmbers, TK_CACHE_INTERVAL_MS, bot, FindAlarEmberGuids);
            break;
        }
        case TkNpcs::NPC_FLAME_PATCH:
        {
            guids = &GetInstanceObjectList(
                state.alarFlamePatches, TK_CACHE_INTERVAL_MS, bot, FindFlamePatchGuids);
            break;
        }
        case TkNpcs::NPC_SOLARIUM_PRIEST:
        {
            guids = &GetInstanceObjectList(
                state.solariumPriests, TK_CACHE_INTERVAL_MS, bot, FindSolariumPriestGuids);
            break;
        }
        case TkNpcs::NPC_PHOENIX:
        {
            guids = &GetInstanceObjectList(
                state.kaelthasPhoenixes, TK_CACHE_INTERVAL_MS, bot, FindPhoenixGuids);
            break;
        }
        case TkNpcs::NPC_NETHER_VAPOR:
        {
            guids = &GetInstanceObjectList(
                state.kaelthasNetherVapors, TK_CACHE_INTERVAL_MS, bot, FindNetherVaporGuids);
            break;
        }
        default:
            return {};
    }

    std::vector<Unit*> adds;
    for (ObjectGuid const& guid : *guids)
    {
        Unit* add = botAI->GetUnit(guid);
        if (add && add->IsAlive() && add->IsInWorld())
            adds.push_back(add);
    }

    return adds;
}

// The oldest and newest living adds of one entry (the same unit if only one is up).
std::pair<Unit*, Unit*> GetTargetUnitPair(PlayerbotAI* botAI, TkNpcs npc)
{
    std::vector<Unit*> const adds = GetTkAdds(botAI, npc);
    if (adds.empty())
        return {nullptr, nullptr};

    return {adds.front(), adds.back()};
}

// A creature chasing the bot stops this far from it, center to center: both combat reaches plus
// 0.5 yd (CONTACT_DISTANCE).
float GetChaseStopDistance(Player* bot, Unit* chaser)
{
    return chaser ? CONTACT_DISTANCE + chaser->GetCombatReach() + bot->GetCombatReach() : 0.0f;
}

Player* GetNearestNonTankPlayerInRadius(Player* bot, float radius)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* nearestPlayer = nullptr;
    float nearestDistance = radius;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member) ||
            PlayerbotAI::IsTank(member))
        {
            continue;
        }

        float const distance = bot->GetExactDist2d(member);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestPlayer = member;
        }
    }

    return nearestPlayer;
}

// Shamans drop Tremor Totem while Solarian is in her voidwalker form, in which she casts Psychic
// Scream, or while they are within range of Sanguinar's Bellowing Roar. Early in phase 3, most of
// the raid is far from him, so shamans out there keep their usual earth totem.
bool IsTkFearCasterActive(Player* bot)
{
    if (Unit* astromancer = GetTkBoss(bot, TkBosses::DATA_HIGH_ASTROMANCER_SOLARIAN))
        return IsInVoidwalkerForm(astromancer);

    Unit* sanguinar = GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR);
    return IsAdvisorActive(sanguinar) &&
        bot->GetExactDist2d(sanguinar) <= BELLOWING_ROAR_HAZARD_RADIUS;
}

// Trash

// Polymorph stops Arcane Flurry, so the aura check already skips a polymorphed Centurion.
Unit* GetCenturionCastingArcaneFlurry(PlayerbotAI* botAI)
{
    Unit* target = nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid const attackerGuid : AI_VALUE_REF(GuidVector, "attackers"))
    {
        Unit* attacker = botAI->GetUnit(attackerGuid);
        if (!attacker || attacker->GetEntry() != Id(TkNpcs::NPC_CRIMSON_HAND_CENTURION) ||
            !attacker->HasAura(Id(TkSpells::SPELL_ARCANE_FLURRY)))
        {
            continue;
        }

        if (!target || attacker->GetGUID() < target->GetGUID())
            target = attacker;
    }

    return target;
}

// A trash pack never has more than one Bloodwarder Marshal, and packs containing them are far apart
// enough that pulling more than one is very unlikely.
Unit* GetMarshalCastingWhirlwind(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid const attackerGuid : AI_VALUE_REF(GuidVector, "attackers"))
    {
        Unit* attacker = botAI->GetUnit(attackerGuid);
        if (attacker && attacker->GetEntry() == Id(TkNpcs::NPC_BLOODWARDER_MARSHAL) &&
            attacker->HasAura(Id(TkSpells::SPELL_MARSHAL_WHIRLWIND)))
        {
            return attacker;
        }
    }

    return nullptr;
}

// Al'ar <Phoenix God>

namespace
{

int8 GetAlarLocationIndex(Position const& position)
{
    // In the order of AlarLocationIndex.
    static std::array const locations = {
        ALAR_LANDING_PLATFORM_0,
        ALAR_LANDING_PLATFORM_1,
        ALAR_LANDING_PLATFORM_2,
        ALAR_LANDING_PLATFORM_3,
        ALAR_POINT_QUILL_OR_DIVE,
        ALAR_POINT_MIDDLE,
    };

    constexpr float maxDistance = 0.1f;
    for (size_t i = 0; i < locations.size(); ++i)
    {
        if (position.GetExactDist2d(locations[i]) <= maxDistance)
            return static_cast<int8>(i);
    }

    return LOCATION_NONE;
}

} // end anonymous namespace (Al'ar)

// Entry into phase 2 is measured as the moment that Rebirth (34342) finishes casting.
bool IsAlarInPhase2(uint32 instanceId)
{
    TkInstanceState const* state = FindTkState(instanceId);
    return state && state->isAlarInPhase2;
}

int8 GetAlarCurrentLocationIndex(Unit* alar)
{
    if (!alar)
        return LOCATION_NONE;

    return GetAlarLocationIndex(alar->GetPosition());
}

int8 GetAlarDestinationLocationIndex(Unit* alar)
{
    if (!alar)
        return LOCATION_NONE;

    float x, y, z;
    if (!alar->GetMotionMaster()->GetDestination(x, y, z))
        return LOCATION_NONE;

    return GetAlarLocationIndex(Position(x, y, z));
}

bool IsAlarAtOrFlyingTo(Unit* alar, AlarLocationIndex location)
{
    return GetAlarCurrentLocationIndex(alar) == location ||
        GetAlarDestinationLocationIndex(alar) == location;
}

int8 GetAlarPlatformIndex(Unit* alar)
{
    int8 locationIndex = GetAlarCurrentLocationIndex(alar);
    if (locationIndex == LOCATION_NONE)
        locationIndex = GetAlarDestinationLocationIndex(alar);

    if (locationIndex < PLATFORM_0_IDX || locationIndex > PLATFORM_3_IDX)
        return LOCATION_NONE;

    return locationIndex;
}

Position const& GetClosestGroundPosition(Position const& botPos)
{
    // The ground positions are in platform order.
    static_assert(ALAR_GROUND_POSITIONS.size() == ALAR_LANDING_PLATFORM_POSITIONS.size());

    size_t closestPlatform = 0;
    float minDistSq = botPos.GetExactDist2dSq(ALAR_LANDING_PLATFORM_POSITIONS[0]);

    for (size_t i = 1; i < ALAR_LANDING_PLATFORM_POSITIONS.size(); ++i)
    {
        float const distSq = botPos.GetExactDist2dSq(ALAR_LANDING_PLATFORM_POSITIONS[i]);
        if (distSq < minDistSq)
        {
            minDistSq = distSq;
            closestPlatform = i;
        }
    }

    return ALAR_GROUND_POSITIONS[closestPlatform];
}

// The main tank rotates between the west (where Al'ar initially lands) and northeast platforms in
// phase 1 and starts on Al'ar in phase 2.
bool IsFirstAlarTank(Player* bot)
{
    return PlayerbotAI::IsTank(bot) && PlayerbotAI::IsMainTank(bot);
}

// The first assist tank rotates between the northwest and east platforms in phase 1.
bool IsSecondAlarTank(Player* bot)
{
    return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

// The second assist tank is the primary ember tank.
bool IsPrimaryEmberTank(Player* bot)
{
    return PlayerbotAI::IsAssistTankOfIndex(bot, 1, true);
}

// The secondary ember tank is needed only during phase 2, and it is initially the first assist
// tank (i.e., the second Al'ar tank). When Al'ar melts the armor of the main tank, then the main
// tank becomes the secondary ember tank. The two tanks swap from then on.
Player* GetSecondaryEmberTank(Player* bot)
{
    Player* mainTank = GetGroupMainTank(bot);
    Player* assistTank = GetGroupAssistTank(bot, 0);

    if (!mainTank || !assistTank)
        return nullptr;

    if (mainTank->HasAura(Id(TkSpells::SPELL_MELT_ARMOR)))
        return mainTank;

    return assistTank;
}

// In phase 2, each ember tank keeps the Ember it picked up until that Ember dies, and then takes
// one the other tank doesn't have, so a last Ember stays with the tank that had it.
Unit* GetAlarEmberForTank(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    size_t slot = 0;
    if (!IsPrimaryEmberTank(bot))
    {
        if (GetSecondaryEmberTank(bot) != bot)
            return nullptr;

        slot = 1;
    }

    std::vector<Unit*> const embers = GetTkAdds(botAI, TkNpcs::NPC_EMBER_OF_ALAR);
    std::array<ObjectGuid, 2>& claims = TkState(bot->GetInstanceId()).alarPhase2EmberClaims;
    for (Unit* ember : embers)
    {
        if (ember->GetGUID() == claims[slot])
            return ember;
    }

    claims[slot].Clear();

    // If the other ember tank is dead, this tank picks up the dead tank's Ember once its own
    // Ember dies.
    Player* otherTank = slot == 0 ? GetSecondaryEmberTank(bot) : GetGroupAssistTank(bot, 1);
    if (!otherTank)
        claims[1 - slot].Clear();

    for (Unit* ember : embers)
    {
        if (std::ranges::find(claims, ember->GetGUID()) == claims.end())
        {
            claims[slot] = ember->GetGUID();
            return ember;
        }
    }

    return nullptr;
}

GuidVector FindAlarEmberGuids(Player* bot)
{
    return SortOldestFirst(FindCreatureGuidsAround(
        bot, ALAR_ROOM_CENTER, ALAR_ROOM_SEARCH_RADIUS, { Id(TkNpcs::NPC_EMBER_OF_ALAR) }));
}

GuidVector FindFlamePatchGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, ALAR_ROOM_CENTER, ALAR_ROOM_SEARCH_RADIUS, { Id(TkNpcs::NPC_FLAME_PATCH) });
}

// Void Reaver

std::vector<Position> GetActiveArcaneOrbs(uint32 instanceId)
{
    std::vector<Position> activeOrbs;

    TkInstanceState const* state = FindTkState(instanceId);
    if (!state)
        return activeOrbs;

    uint32 const now = getMSTime();
    for (ArcaneOrbData const& orb : state->voidReaverArcaneOrbs)
    {
        if (getMSTimeDiff(orb.castMs, now) <= ARCANE_ORB_DURATION_MS)
            activeOrbs.push_back(orb.destination);
    }

    return activeOrbs;
}

bool IsNearArcaneOrb(Position const& position, std::vector<Position> const& orbs, float radius)
{
    return std::ranges::any_of(orbs, [&position, radius](Position const& orb)
    {
        return position.GetExactDist2d(orb) < radius;
    });
}

bool IsNearActiveArcaneOrb(Player* bot, float radius)
{
    return IsNearArcaneOrb(*bot, GetActiveArcaneOrbs(bot->GetInstanceId()), radius);
}

// Healers who have to move in to heal somebody on the other side of Void Reaver stay in until they
// are done. If they backed off first, they would go out of range again before finishing a cast.
// This doesn't draw orbs onto melee, because orbs go to players who are farther out.
bool MustHealInsideVoidReaverRangedDistance(PlayerbotAI* botAI, Unit* voidReaver)
{
    Player* bot = botAI->GetBot();
    if (!voidReaver || !PlayerbotAI::IsHeal(bot))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target)
        return false;

    float const rangedDistance =
        VOID_REAVER_RANGED_MIN_DISTANCE + voidReaver->GetCombatReach() + bot->GetCombatReach();
    float const angle = voidReaver->GetAbsoluteAngle(bot);
    float const backOffX = voidReaver->GetPositionX() + rangedDistance * std::cos(angle);
    float const backOffY = voidReaver->GetPositionY() + rangedDistance * std::sin(angle);
    float const healDistance =
        botAI->GetRange("heal") + bot->GetCombatReach() + target->GetCombatReach();

    return target->GetExactDist2d(backOffX, backOffY) > healDistance;
}

// High Astromancer Solarian

bool IsSolarianTank(Player* player)
{
    return player && PlayerbotAI::IsTank(player) && PlayerbotAI::IsMainTank(player);
}

bool HasWrathOfTheAstromancer(Player* bot)
{
    return bot->HasAura(Id(TkSpells::SPELL_WRATH_OF_THE_ASTROMANCER));
}

GuidVector FindSolariumPriestGuids(Player* bot)
{
    return SortOldestFirst(FindCreatureGuidsAround(
        bot, SOLARIAN_SPAWN_POSITION, SOLARIAN_ROOM_SEARCH_RADIUS,
        { Id(TkNpcs::NPC_SOLARIUM_PRIEST) }));
}

// Solarian is passive from when she teleports away to vanish until she reappears with two Solarium
// Priests 23s later. While she is gone, she summons Solarium Agents.
bool IsSolarianVanished(Unit* astromancer)
{
    Creature* astromancerCreature = astromancer ? astromancer->ToCreature() : nullptr;
    return astromancerCreature && astromancerCreature->GetReactState() == REACT_PASSIVE;
}

bool IsInVoidwalkerForm(Unit* astromancer)
{
    return astromancer && astromancer->HasAura(Id(TkSpells::SPELL_SOLARIAN_TRANSFORM));
}

// Kael'thas Sunstrider <Lord of the Blood Elves>

namespace
{

constexpr std::string_view AdvisorName(TkNpcs advisor)
{
    switch (advisor)
    {
        case TkNpcs::NPC_THALADRED_THE_DARKENER:
            return "thaladred the darkener";
        case TkNpcs::NPC_LORD_SANGUINAR:
            return "lord sanguinar";
        case TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN:
            return "grand astromancer capernian";
        case TkNpcs::NPC_MASTER_ENGINEER_TELONICUS:
            return "master engineer telonicus";
        default:
            return {};
    }
}

// Whether the waiting position in this direction from Thaladred is on the floor, out of the
// doorways, in his line of sight, and not behind a wall.
bool IsThaladredRevivalWaitClear(Unit* thaladred, float angle)
{
    float x = thaladred->GetPositionX() + THALADRED_REVIVAL_WAIT_DISTANCE * std::cos(angle);
    float y = thaladred->GetPositionY() + THALADRED_REVIVAL_WAIT_DISTANCE * std::sin(angle);
    float z = thaladred->GetPositionZ();
    if (GetKaelthasDoorDepth(x, y) > 0.0f)
        return false;

    // With failOnCollision off, a line that hits a wall is cut short there and still returns true.
    // False means a bad point (no ground).
    if (!thaladred->GetMap()->CanReachPositionAndGetValidCoords(
            thaladred, thaladred->GetPositionX(), thaladred->GetPositionY(),
            thaladred->GetPositionZ(), x, y, z, false, false))
    {
        return false;
    }

    // A line stops more than 1 yd short of the waiting position only when it hits a wall. The 1 yd
    // allows for rounding, which can make even a clear line measure slightly short.
    return thaladred->GetExactDist2d(x, y) >= THALADRED_REVIVAL_WAIT_DISTANCE - 1.0f &&
        thaladred->IsWithinLOS(x, y, z);
}

// The raid waits south of Thaladred, on the side away from Kael, so that his first targets run away
// from the other advisors. If he lies so far south that this would put the raid past the south end
// of the kite loop, where the room narrows, the raid waits north of him instead, toward the middle
// of the room. If the position isn't clear, the direction turns in 22.5° steps either way.
std::optional<float> FindThaladredRevivalWaitAngle(Unit* thaladred)
{
    float const awayAngle = KAELTHAS_SPAWN_POSITION.GetAngle(thaladred);
    float const loopSouthEndX =
        THALADRED_KITE_LOOP_CENTER.GetPositionX() - THALADRED_KITE_LOOP_RADIUS;
    bool const isWaitSouthOfLoop = thaladred->GetPositionX() +
        THALADRED_REVIVAL_WAIT_DISTANCE * std::cos(awayAngle) < loopSouthEndX;
    float const preferredAngle = isWaitSouthOfLoop ?
        thaladred->GetAngle(&THALADRED_APPROACH_WAIT_POSITION) : awayAngle;

    constexpr float angleStep = static_cast<float>(M_PI) / 8.0f; // 22.5°
    for (uint8 step = 0; step <= 8; ++step)
    {
        for (float const turn : { -angleStep * step, angleStep * step })
        {
            if (IsThaladredRevivalWaitClear(thaladred, preferredAngle + turn))
                return preferredAngle + turn;
        }
    }

    return std::nullopt;
}

// Numbers the raid's living healer bots from 0, assistants first, and returns this bot's number.
// Unlike IsAssistHealOfIndex, this skips human healers.
std::optional<uint8> GetHealerBotIndex(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !PlayerbotAI::IsHeal(bot))
        return std::nullopt;

    std::vector<Player*> healers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsHeal(member))
        {
            healers.push_back(member);
        }
    }

    std::ranges::stable_partition(healers, [group](Player* healer)
    {
        return group->IsAssistant(healer->GetGUID());
    });

    auto const findIt = std::ranges::find(healers, bot);
    if (findIt == healers.end())
        return std::nullopt;

    return static_cast<uint8>(std::distance(healers.begin(), findIt));
}

GuidVector const& GetLegendaryWeaponGuids(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return GetInstanceObjectList(
        TkState(bot->GetInstanceId()).kaelthasLegendaryWeapons, TK_CACHE_INTERVAL_MS, bot,
        FindLegendaryWeaponGuids);
}

Creature* GetLegendaryWeaponByState(PlayerbotAI* botAI, uint32 weaponEntry, bool alive)
{
    for (ObjectGuid const guid : GetLegendaryWeaponGuids(botAI))
    {
        Creature* weapon = botAI->GetCreature(guid);
        if (weapon && weapon->GetEntry() == weaponEntry && weapon->IsAlive() == alive)
            return weapon;
    }

    return nullptr;
}

bool HasLegendaryWeaponByState(PlayerbotAI* botAI, bool alive)
{
    return std::ranges::any_of(GetLegendaryWeaponGuids(botAI), [botAI, alive](ObjectGuid guid)
    {
        Creature* weapon = botAI->GetCreature(guid);
        return weapon && weapon->IsAlive() == alive;
    });
}

// Of the items in the bot's bags that fit the slot, the one that scores highest for its spec. Null
// if the slot isn't free or the bot has no use for anything that fits it.
Item* GetBestItemForEmptySlot(Player* bot, uint8 slot)
{
    if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot) ||
        (slot == EQUIPMENT_SLOT_OFFHAND && bot->IsTwoHandUsed()))
    {
        return nullptr;
    }

    StatsWeightCalculator calculator(bot);
    calculator.SetItemSetBonus(false);
    calculator.SetOverflowPenalty(false);

    Item* bestItem = nullptr;
    float bestScore = 0.0f;
    auto const scanSlots = [&](uint8 bag, uint8 startSlot, uint8 endSlot)
    {
        for (uint8 bagSlot = startSlot; bagSlot < endSlot; ++bagSlot)
        {
            Item* item = bot->GetItemByPos(bag, bagSlot);
            uint16 dest = 0;
            if (!item || !item->GetTemplate() ||
                bot->CanEquipItem(slot, dest, item, false) != EQUIP_ERR_OK)
            {
                continue;
            }

            float const score =
                calculator.CalculateItem(item->GetEntry(), item->GetItemRandomPropertyId());
            if (score > bestScore)
            {
                bestScore = score;
                bestItem = item;
            }
        }
    };

    scanSlots(INVENTORY_SLOT_BAG_0, INVENTORY_SLOT_ITEM_START, INVENTORY_SLOT_ITEM_END);
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
    {
        if (Bag const* container = bot->GetBagByPos(bag))
            scanSlots(bag, 0, container->GetBagSize());
    }

    return bestItem;
}

} // end anonymous namespace (Kael'thas Sunstrider)

uint32 GetKaelthasTkPhase(Unit* kaelthas)
{
    if (!kaelthas)
        return PHASE_NONE;

    boss_kaelthas* kaelAI = dynamic_cast<boss_kaelthas*>(kaelthas->GetAI());
    return kaelAI ? kaelAI->GetPhase() : Id(PHASE_NONE);
}

Unit* GetKaelthasAdvisor(Player* bot, TkNpcs advisor)
{
    return FindThreatTarget(bot, AdvisorName(advisor));
}

// In phase 1, an advisor is non-attackable until it activates. When it "dies," it gets the
// ironically named Permanent Feign Death aura until Kael resurrects it in phase 3. From then on it
// counts as active here, but it stays unselectable for another 6s, so nobody can attack it yet.
bool IsAdvisorActive(Unit* advisor)
{
    return advisor && !advisor->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) &&
        !advisor->HasAura(Id(TkSpells::SPELL_PERMANENT_FEIGN_DEATH));
}

// Kael joins the fight 192s after phase 3 begins, whether or not every advisor is dead.
bool IsAnyAdvisorAlive(Player* bot)
{
    static constexpr std::array advisors = {
        TkNpcs::NPC_THALADRED_THE_DARKENER, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN,
        TkNpcs::NPC_LORD_SANGUINAR, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS, };

    return std::ranges::any_of(advisors, [bot](TkNpcs advisorEntry)
    {
        Unit* advisor = GetKaelthasAdvisor(bot, advisorEntry);
        return advisor && advisor->IsAlive();
    });
}

// From the start of the phase 3 transition until the advisors can be attacked, 6s after Kael
// resurrects them. All four revive together, so Thaladred stands for every one of them.
bool AreAdvisorsReviving(Player* bot, Unit* kaelthas)
{
    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase != PHASE_TRANSITION && phase != PHASE_ALL_ADVISORS)
        return false;

    Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
    return thaladred && thaladred->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
}

// How far a point is past the inside edge of either doorway to Kael's room, or 0 if it's still in
// the room. Bots use this to keep from running out into the halls.
float GetKaelthasDoorDepth(float x, float y)
{
    constexpr float doorwayMargin = 3.0f;
    constexpr float hallLength = 50.0f;
    constexpr float hallHalfWidth = 12.0f;
    for (Position const& door : KAELTHAS_DOOR_POSITIONS)
    {
        float const dx = x - door.GetPositionX();
        float const dy = y - door.GetPositionY();
        float const outX = std::cos(door.GetOrientation());
        float const outY = std::sin(door.GetOrientation());
        float const outward = dx * outX + dy * outY;
        float const sideways = dy * outX - dx * outY;
        if (outward > -doorwayMargin && outward < hallLength &&
            std::abs(sideways) < hallHalfWidth)
        {
            return outward + doorwayMargin;
        }
    }

    return 0.0f;
}

// As usual, check the strategy because checking the spec is very expensive.
bool IsBearTank(PlayerbotAI* botAI)
{
    return botAI->GetBot()->getClass() == CLASS_DRUID &&
        botAI->HasStrategy("bear", BOT_STATE_COMBAT);
}

// Which advisor, if any, the raid is holding DPS for in phase 1. This is the same for every bot,
// the advisor's own tank included.
KaelthasAdvisorDpsHold GetKaelthasAdvisorDpsHold(PlayerbotAI* botAI, Unit* kaelthas)
{
    if (GetKaelthasTkPhase(kaelthas) != PHASE_SINGLE_ADVISOR)
        return KaelthasAdvisorDpsHold::None;

    TkInstanceState const* state = FindTkState(kaelthas->GetInstanceId());
    uint32 const elapsedMs = state && state->advisorDpsHoldStartMs ?
        getMSTimeDiff(*state->advisorDpsHoldStartMs, getMSTime()) : 0;
    if (elapsedMs >= std::max(SANGUINAR_DPS_HOLD_MS, CAPERNIAN_TELONICUS_DPS_HOLD_MS))
        return KaelthasAdvisorDpsHold::None;

    Player* bot = botAI->GetBot();
    if (IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR)))
    {
        return elapsedMs < SANGUINAR_DPS_HOLD_MS ? KaelthasAdvisorDpsHold::Sanguinar :
            KaelthasAdvisorDpsHold::None;
    }

    if (elapsedMs >= CAPERNIAN_TELONICUS_DPS_HOLD_MS)
        return KaelthasAdvisorDpsHold::None;

    if (IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN)))
    {
        // The hold's timer starts when Capernian first takes damage, so without a warlock tank to
        // attack her, the hold would never end. If the tank dies, its GUID stays set until another
        // warlock takes over, so the hold doesn't drop in between.
        bool const hasTank = state && !GetClassRolePlayerGuid(state->capernianTank).IsEmpty();
        return hasTank ? KaelthasAdvisorDpsHold::Capernian : KaelthasAdvisorDpsHold::None;
    }

    if (IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS)))
        return KaelthasAdvisorDpsHold::Telonicus;

    return KaelthasAdvisorDpsHold::None;
}

bool IsKaelthasAdvisorDpsHoldActive(PlayerbotAI* botAI, Unit* kaelthas)
{
    Player* bot = botAI->GetBot();
    switch (GetKaelthasAdvisorDpsHold(botAI, kaelthas))
    {
        case KaelthasAdvisorDpsHold::Sanguinar:
            return !IsKaelthasTank(bot);
        case KaelthasAdvisorDpsHold::Capernian:
            return !IsCapernianTank(bot);
        case KaelthasAdvisorDpsHold::Telonicus:
            return !IsTelonicusTank(bot);
        case KaelthasAdvisorDpsHold::None:
            break;
    }

    return false;
}

// Every pet is held while an advisor's opening hold runs, the Capernian tank's included.
bool IsKaelthasAdvisorPetHoldActive(PlayerbotAI* botAI, Unit* kaelthas)
{
    return GetKaelthasAdvisorDpsHold(botAI, kaelthas) != KaelthasAdvisorDpsHold::None;
}

bool UpdateTkClassRoles(PlayerbotAI* botAI)
{
    TkInstanceState& state = TkState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAssignments(botAI, MAP_TEMPEST_KEEP, {
        { CAPERNIAN_TANK_ROLE, state.capernianTank },
        { SANGUINAR_DEBUFF_HUNTER_ROLE, state.sanguinarDebuffHunter },
    });
}

bool UpdateKaelthasClassRoleAnnouncement(PlayerbotAI* botAI)
{
    TkInstanceState& state = TkState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAnnouncement(
        botAI, Id(TkNpcs::NPC_KAELTHAS_SUNSTRIDER), KAELTHAS_SPAWN_POSITION,
        KAELTHAS_CLASS_ROLE_ANNOUNCE_DISTANCE, KAELTHAS_CLASS_ROLE_REARM_DISTANCE, {
            { CAPERNIAN_TANK_ROLE, state.capernianTank },
            { SANGUINAR_DEBUFF_HUNTER_ROLE, state.sanguinarDebuffHunter },
        });
}

// A warlock tank holds Capernian. The job goes to an assistant warlock first, then to a demonology
// bot, and then to any other warlock bot.
Player* GetCapernianTank(Player* bot)
{
    TkInstanceState const* state = FindTkState(bot->GetInstanceId());
    return state ? GetClassRolePlayer(bot, state->capernianTank) : nullptr;
}

bool IsCapernianTank(Player* bot)
{
    if (bot->getClass() != CLASS_WARLOCK)
        return false;

    TkInstanceState const* state = FindTkState(bot->GetInstanceId());
    return state && IsClassRolePlayer(bot, state->capernianTank);
}

// In phase 3, once Thaladred is dead, the debuff hunter attacks melee's targets, Sanguinar and
// then Telonicus, for the Netherstrand Longbow's Armor Disruption. Other ranged attack Capernian.
bool IsSanguinarDebuffHunter(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER)
        return false;

    TkInstanceState const* state = FindTkState(bot->GetInstanceId());
    return state && IsClassRolePlayer(bot, state->sanguinarDebuffHunter);
}

// The main tank, which tanks Sanguinar in phases 1 and 3 and Devastation in the weapons phase
// before it tanks Kael.
bool IsKaelthasTank(Player* bot)
{
    return PlayerbotAI::IsTank(bot) && PlayerbotAI::IsMainTank(bot);
}

bool IsTelonicusTank(Player* bot)
{
    return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

// True if no Phoenixes or Phoenix Eggs are left to kill during Kael's roleplay scene. Advisors are
// not checked because it is implausible for Kael to reach 50% with any advisors still up.
bool IsOnlyKaelthasLeftDuringScene(PlayerbotAI* botAI, Unit* kaelthas)
{
    if (!kaelthas || !kaelthas->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        return false;

    return !GetPhoenixEgg(botAI->GetBot()) && GetActivePhoenixes(botAI).empty();
}

KaelthasNextEnemy GetKaelthasNextEnemy(PlayerbotAI* botAI, Unit* kaelthas)
{
    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase == PHASE_FINAL)
    {
        return IsOnlyKaelthasLeftDuringScene(botAI, kaelthas) ? KaelthasNextEnemy::Kaelthas :
            KaelthasNextEnemy::None;
    }

    if (phase != PHASE_SINGLE_ADVISOR)
        return KaelthasNextEnemy::None;

    Player* bot = botAI->GetBot();
    auto const hasFallen = [](Unit* advisor)
    {
        return advisor && advisor->HasAura(Id(TkSpells::SPELL_PERMANENT_FEIGN_DEATH));
    };

    Unit* telonicus = GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS);
    if (hasFallen(telonicus))
        return KaelthasNextEnemy::LegendaryWeapons;

    Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
    if (hasFallen(capernian))
        return IsAdvisorActive(telonicus) ? KaelthasNextEnemy::None : KaelthasNextEnemy::Telonicus;

    Unit* sanguinar = GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR);
    if (hasFallen(sanguinar))
        return IsAdvisorActive(capernian) ? KaelthasNextEnemy::None : KaelthasNextEnemy::Capernian;

    if (hasFallen(GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER)))
        return IsAdvisorActive(sanguinar) ? KaelthasNextEnemy::None : KaelthasNextEnemy::Sanguinar;

    return KaelthasNextEnemy::None;
}

Position GetPositionAround(Player* bot, Position const& center, float angle, float distance)
{
    float const x = center.GetPositionX() + distance * std::cos(angle);
    float const y = center.GetPositionY() + distance * std::sin(angle);
    float const z = bot->GetMapWaterOrGroundLevel(x, y, center.GetPositionZ());
    return Position(x, y, z > INVALID_HEIGHT ? z : bot->GetPositionZ());
}

// Gives each bot its own position in a waiting area so that the raid doesn't stack. It comes from
// the bot's GUID, so it stays the same on every tick and looks random across the raid.
Position GetScatteredWaitingPosition(Player* bot, Position const& center, float radius)
{
    // The two factors have to be unrelated, or the positions would line up along a curve. The
    // square root keeps the bots from bunching up in the middle.
    double const guid = bot->GetGUID().GetCounter();
    double const angleFraction = std::fmod(guid * 0.6180339887, 1.0);
    double const distanceFraction = std::fmod(guid * 0.4142135624, 1.0);
    return GetPositionAround(
        bot, center, static_cast<float>(angleFraction * 2.0 * M_PI),
        radius * static_cast<float>(std::sqrt(distanceFraction)));
}

// Where Sanguinar's or Telonicus's tank waits for him to activate in phase 1 or revive in phase 3.
// It stands on the side of him toward the middle of the south half of the room.
Position GetAdvisorTankWaitingPosition(Player* bot, Position const& advisor)
{
    return GetPositionAround(
        bot, advisor, advisor.GetAngle(&THALADRED_KITE_LOOP_CENTER), ADVISOR_TANK_WAIT_DISTANCE);
}

// Where the bot waits for the next enemy after an advisor falls in phase 1, and during Kael's scene
// at 50% health once only he is left. Sanguinar's and Telonicus's tanks wait right in front of
// them. Healers and ranged DPS, Capernian's tank included, form their arcs before she activates,
// so that she stays near her starting position.
std::optional<NextEnemyWaitingPosition> GetNextEnemyWaitingPosition(
    PlayerbotAI* botAI, Unit* kaelthas)
{
    Player* bot = botAI->GetBot();
    switch (GetKaelthasNextEnemy(botAI, kaelthas))
    {
        case KaelthasNextEnemy::Sanguinar:
        {
            if (IsKaelthasTank(bot))
            {
                return NextEnemyWaitingPosition{
                    GetAdvisorTankWaitingPosition(bot, SANGUINAR_SPAWN_POSITION),
                    TK_ARRIVAL_DISTANCE };
            }
            break;
        }
        case KaelthasNextEnemy::Capernian:
        {
            if (PlayerbotAI::IsRanged(bot))
            {
                if (std::optional<Position> const position =
                        GetCapernianArcPosition(bot, CAPERNIAN_SPAWN_POSITION))
                {
                    return NextEnemyWaitingPosition{ *position, CAPERNIAN_ARC_ARRIVAL_DISTANCE };
                }
            }
            break;
        }
        case KaelthasNextEnemy::Telonicus:
        {
            if (IsTelonicusTank(bot))
            {
                return NextEnemyWaitingPosition{
                    GetAdvisorTankWaitingPosition(bot, TELONICUS_SPAWN_POSITION),
                    TK_ARRIVAL_DISTANCE };
            }
            break;
        }
        case KaelthasNextEnemy::LegendaryWeapons:
        {
            return NextEnemyWaitingPosition{
                GetScatteredWaitingPosition(bot, WEAPONS_WAIT_POSITION, WEAPONS_WAIT_RADIUS),
                WAITING_POSITION_ARRIVAL_DISTANCE };
        }
        case KaelthasNextEnemy::Kaelthas:
        {
            if (IsKaelthasTank(bot))
                return NextEnemyWaitingPosition{ KAELTHAS_TANK_POSITION, TK_ARRIVAL_DISTANCE };

            return NextEnemyWaitingPosition{
                GetScatteredWaitingPosition(
                    bot, KAELTHAS_SCENE_WAIT_POSITION, KAELTHAS_SCENE_WAIT_RADIUS),
                WAITING_POSITION_ARRIVAL_DISTANCE };
        }
        case KaelthasNextEnemy::None:
            return std::nullopt;
    }

    return NextEnemyWaitingPosition{
        GetScatteredWaitingPosition(bot, ADVISOR_WAIT_POSITION, ADVISOR_WAIT_RADIUS),
        WAITING_POSITION_ARRIVAL_DISTANCE };
}

// From the start of the encounter until just after Thaladred picks his second gaze target, about
// 10s after he engages.
bool ShouldWaitForThaladredToApproach(Unit* kaelthas)
{
    if (GetKaelthasTkPhase(kaelthas) != PHASE_SINGLE_ADVISOR)
        return false;

    TkInstanceState const* state = FindTkState(kaelthas->GetInstanceId());
    return !state || !state->thaladredEngagedMs ||
        getMSTimeDiff(*state->thaladredEngagedMs, getMSTime()) < THALADRED_APPROACH_WAIT_MS;
}

// From the start of the phase 3 transition until Thaladred can be attacked. This leaves out the
// bots with advisor jobs, which go to their own positions even if a legendary weapon is still up.
// All other bots go to their waiting positions only once every weapon is dead.
bool ShouldWaitForThaladredToRevive(PlayerbotAI* botAI, Unit* kaelthas)
{
    Player* bot = botAI->GetBot();
    return AreAdvisorsReviving(bot, kaelthas) && !HasLivingLegendaryWeapon(botAI) &&
        !HasPhase3AdvisorJob(bot);
}

// Where the bot waits in phase 3 while Kael resurrects Thaladred. The whole raid waits on the same
// side of Thaladred.
std::optional<Position> GetThaladredRevivalWaitPosition(Player* bot, Unit* thaladred)
{
    if (!thaladred)
        return std::nullopt;

    TkInstanceState& state = TkState(bot->GetInstanceId());
    if (!state.isThaladredRevivalWaitChecked)
    {
        state.thaladredRevivalWaitAngle = FindThaladredRevivalWaitAngle(thaladred);
        state.isThaladredRevivalWaitChecked = true;
    }

    if (!state.thaladredRevivalWaitAngle)
        return std::nullopt;

    float const angle = *state.thaladredRevivalWaitAngle;
    Position const center(
        thaladred->GetPositionX() + THALADRED_REVIVAL_WAIT_DISTANCE * std::cos(angle),
        thaladred->GetPositionY() + THALADRED_REVIVAL_WAIT_DISTANCE * std::sin(angle),
        thaladred->GetPositionZ());
    return GetScatteredWaitingPosition(bot, center, THALADRED_REVIVAL_WAIT_RADIUS);
}

// Every bot Thaladred is chasing kites him, except Sanguinar's and Telonicus's tanks in phase 3,
// which stay with their advisors.
bool ShouldKiteThaladred(Player* bot, Unit* kaelthas)
{
    Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
    if (!thaladred || thaladred->GetVictim() != bot)
        return false;

    uint32 const phase = GetKaelthasTkPhase(kaelthas);
    if (phase == PHASE_NONE)
        return false;

    return phase != PHASE_ALL_ADVISORS || (!IsKaelthasTank(bot) && !IsTelonicusTank(bot));
}

// How far the bot can run in a straight line before it hits a wall or gets into a doorway or
// hazard. If it's already in a doorway or hazard, it can still run out of it.
float GetClearRunDistance(
    Player* bot, float angle, float maxDistance, std::vector<AdvisorHazard> const& hazards)
{
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);

    float endX = botX + maxDistance * dx;
    float endY = botY + maxDistance * dy;
    float endZ = bot->GetMapWaterOrGroundLevel(endX, endY, bot->GetPositionZ());
    if (endZ <= INVALID_HEIGHT)
        endZ = bot->GetPositionZ();

    // With failOnCollision off, a run that hits something is cut short there and still returns
    // true. False means a bad point (no navmesh path or no ground).
    if (!bot->GetMap()->CanReachPositionAndGetValidCoords(bot, endX, endY, endZ, false, false))
        return 0.0f;

    float const wallDistance = bot->GetExactDist2d(endX, endY);
    float const startDoorDepth = GetKaelthasDoorDepth(botX, botY);
    constexpr float sampleDistance = 1.0f;
    uint8 const numSamples = static_cast<uint8>(wallDistance / sampleDistance);
    for (uint8 i = 1; i <= numSamples; ++i)
    {
        float const distance = i * sampleDistance;
        float const x = botX + distance * dx;
        float const y = botY + distance * dy;
        bool const isBlocked = GetKaelthasDoorDepth(x, y) > startDoorDepth ||
            std::ranges::any_of(hazards, [&](AdvisorHazard const& hazard)
        {
            float const hazardDistance = hazard.position.GetExactDist2d(x, y);
            return hazardDistance < hazard.radius &&
                hazardDistance < hazard.position.GetExactDist2d(botX, botY);
        });

        if (isBlocked)
            return distance - sampleDistance;
    }

    return wallDistance;
}

// Healers form a 90° arc in front of Capernian, and ranged DPS form two 100° arcs closer to her.
// The warlock tank gets the middle of the outer one, where every healer can reach it.
std::optional<Position> GetCapernianArcPosition(Player* bot, Position const& capernian)
{
    Group* group = bot->GetGroup();
    if (!group)
        return std::nullopt;

    bool const isHeal = PlayerbotAI::IsHeal(bot);
    std::vector<Player*> arc;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsRanged(member) && PlayerbotAI::IsHeal(member) == isHeal)
        {
            arc.push_back(member);
        }
    }

    size_t const outerCount =
        isHeal ? arc.size() : std::min(arc.size(), CAPERNIAN_OUTER_ROW_SIZE);
    if (!isHeal)
    {
        auto const tankIt = std::ranges::find(arc, GetCapernianTank(bot));
        if (tankIt != arc.end())
            std::iter_swap(tankIt, arc.begin() + outerCount / 2);
    }

    auto const findIt = std::ranges::find(arc, bot);
    if (findIt == arc.end())
        return std::nullopt;

    size_t botIndex = std::distance(arc.begin(), findIt);
    size_t count = outerCount;
    float distance = isHeal ? CAPERNIAN_HEALER_DISTANCE : CAPERNIAN_RANGED_DPS_DISTANCE;
    if (botIndex >= outerCount)
    {
        botIndex -= outerCount;
        count = arc.size() - outerCount;
        distance = CAPERNIAN_RANGED_DPS_INNER_DISTANCE;
    }

    float const arcSpan = isHeal ? CAPERNIAN_HEALER_ARC_SPAN : CAPERNIAN_RANGED_DPS_ARC_SPAN;
    float const angle = count == 1 ? CAPERNIAN_ARC_CENTER_ANGLE :
        CAPERNIAN_ARC_CENTER_ANGLE - arcSpan / 2.0f +
            arcSpan * static_cast<float>(botIndex) / static_cast<float>(count - 1);

    return GetPositionAround(bot, capernian, angle, distance);
}

std::optional<AdvisorHazard> GetBellowingRoarHazard(Player* bot)
{
    Unit* sanguinar = GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR);
    if (!IsAdvisorActive(sanguinar))
        return std::nullopt;

    return AdvisorHazard{ sanguinar->GetPosition(), BELLOWING_ROAR_CLEARANCE };
}

// Capernian's Conflagration range and Sanguinar's fear, each while that advisor is active.
std::vector<AdvisorHazard> GetAdvisorHazards(Player* bot)
{
    std::vector<AdvisorHazard> hazards;
    Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
    if (IsAdvisorActive(capernian))
        hazards.push_back({ capernian->GetPosition(), CONFLAGRATION_TARGET_CLEARANCE });

    if (std::optional<AdvisorHazard> const bellowingRoar = GetBellowingRoarHazard(bot))
        hazards.push_back(*bellowingRoar);

    return hazards;
}

bool HasPhase3AdvisorJob(Player* bot)
{
    if (PlayerbotAI::IsHeal(bot))
        return GetHealerAssignedTank(bot);

    return IsCapernianTank(bot) || IsKaelthasTank(bot) || IsTelonicusTank(bot);
}

// In phase 3, the tank healers stay in reach of their tanks while the rest of the raid kites and
// kills Thaladred. The three advisor tanks wait at their positions until the advisors revive.
bool ShouldHoldPhase3Position(Player* bot, Unit* kaelthas)
{
    if (GetKaelthasTkPhase(kaelthas) != PHASE_ALL_ADVISORS)
        return false;

    if (!PlayerbotAI::IsHeal(bot) && !AreAdvisorsReviving(bot, kaelthas))
        return false;

    return HasPhase3AdvisorJob(bot);
}

// In phase 3, the first healer bot heals Sanguinar's tank, the second Telonicus's, and the third
// Capernian's. For Sanguinar and Telonicus, that is whichever tank has him, human or bot, or the
// assigned tank if none does. Null if the bot has no such job, or its advisor or tank is dead.
Player* GetHealerAssignedTank(Player* bot)
{
    std::optional<uint8> const healerIndex = GetHealerBotIndex(bot);
    if (!healerIndex)
        return nullptr;

    auto const getMeleeAdvisorTank = [](Unit* advisor, Player* assignedTank) -> Player*
    {
        if (!advisor || !advisor->IsAlive())
            return nullptr;

        Unit* victim = advisor->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        return tank && PlayerbotAI::IsTank(tank) ? tank : assignedTank;
    };

    switch (*healerIndex)
    {
        case 0:
            return getMeleeAdvisorTank(
                GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR), GetGroupMainTank(bot));
        case 1:
            return getMeleeAdvisorTank(
                GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS),
                GetGroupAssistTank(bot, 0));
        case 2:
        {
            Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
            return capernian && capernian->IsAlive() ? GetCapernianTank(bot) : nullptr;
        }
        default:
            return nullptr;
    }
}

// Dead weapons included, for looting.
GuidVector FindLegendaryWeaponGuids(Player* bot)
{
    static std::vector<uint32> const weaponEntries = []
    {
        std::vector<uint32> entries;
        for (LegendaryWeapon const& weapon : LEGENDARY_WEAPONS)
            entries.push_back(Id(weapon.npc));

        return entries;
    }();

    constexpr bool includeDead = true;
    return FindCreatureGuidsAround(
        bot, KAELTHAS_SPAWN_POSITION, KAELTHAS_ROOM_SEARCH_RADIUS, weaponEntries, includeDead);
}

Unit* GetLegendaryWeapon(PlayerbotAI* botAI, uint32 weaponEntry)
{
    return GetLegendaryWeaponByState(botAI, weaponEntry, true);
}

Creature* GetDeadLegendaryWeapon(PlayerbotAI* botAI, uint32 weaponEntry)
{
    return GetLegendaryWeaponByState(botAI, weaponEntry, false);
}

bool HasDeadLegendaryWeapon(PlayerbotAI* botAI)
{
    return HasLegendaryWeaponByState(botAI, false);
}

bool HasLivingLegendaryWeapon(PlayerbotAI* botAI)
{
    return HasLegendaryWeaponByState(botAI, true);
}

bool IsLegendaryWeaponItem(uint32 itemId)
{
    return std::ranges::any_of(LEGENDARY_WEAPONS, [itemId](LegendaryWeapon const& weapon)
    {
        return Id(weapon.item) == itemId;
    });
}

bool CanFillEmptyWeaponSlot(Player* bot)
{
    return std::ranges::any_of(WEAPON_SLOTS, [bot](uint8 slot)
    {
        return GetBestItemForEmptySlot(bot, slot);
    });
}

bool FillEmptySlotFromBags(Player* bot, uint8 slot)
{
    Item* item = GetBestItemForEmptySlot(bot, slot);
    if (!item)
        return false;

    bot->SwapItem(item->GetPos(), (INVENTORY_SLOT_BAG_0 << 8) | slot);
    return bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
}

Item* GetEquippedItemInSlot(Player* bot, uint8 slot, uint32 itemId)
{
    Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
    return item && item->GetEntry() == itemId ? item : nullptr;
}

// Which legendary weapons the bot loots and equips.
bool IsLegendaryWeaponForBot(PlayerbotAI* botAI, TkNpcs weaponEntry)
{
    Player* bot = botAI->GetBot();
    uint8 const botClass = bot->getClass();
    bool const isDk = botClass == CLASS_DEATH_KNIGHT;
    bool const isDruid = botClass == CLASS_DRUID;
    bool const isHunter = botClass == CLASS_HUNTER;
    bool const isPaladin = botClass == CLASS_PALADIN;
    bool const isRogue = botClass == CLASS_ROGUE;
    bool const isShaman = botClass == CLASS_SHAMAN;
    bool const isWarrior = botClass == CLASS_WARRIOR;

    bool const isFrostDk = isDk && botAI->HasStrategy("frost", BOT_STATE_COMBAT);
    bool const isArmsWarrior = isWarrior && botAI->HasStrategy("arms", BOT_STATE_COMBAT);

    switch (weaponEntry)
    {
        // Bow: hunters. Legendary arrows are created by the bow.
        case TkNpcs::NPC_NETHERSTRAND_LONGBOW:
            return isHunter;
        // 1H mace: healers.
        case TkNpcs::NPC_COSMIC_INFUSER:
            return PlayerbotAI::IsHeal(bot);
        // 2H axe: arms warriors, blood and unholy death knights, and retribution paladins. Fury
        // warriors could use the axe, but their DPS is terrible at 70, so they loot the dagger to
        // break Mind Control (and 15/46/0 with two one-handers beats Titan's Grip at 70 anyway).
        case TkNpcs::NPC_DEVASTATION:
            return isArmsWarrior || (isDk && !isFrostDk) || (isPaladin && PlayerbotAI::IsDps(bot));
        // Dagger: rogues, hunters, fury and protection warriors, frost death knights, and
        // enhancement shamans.
        case TkNpcs::NPC_INFINITY_BLADES:
        {
            return isRogue || isHunter || (isWarrior && !isArmsWarrior) || isFrostDk ||
                (isShaman && botAI->HasStrategy("enh", BOT_STATE_COMBAT));
        }
        // 1H sword: protection paladins, frost death knights, and combat rogues. Subtlety rogues
        // would probably want the sword also, but the spec is currently unimplemented and at this
        // time they use assassination's strategies.
        case TkNpcs::NPC_WARP_SLICER:
        {
            return (isPaladin && PlayerbotAI::IsTank(bot)) || isFrostDk ||
                (isRogue && botAI->HasStrategy("combat", BOT_STATE_COMBAT));
        }
        // Staff: all caster DPS and feral druids.
        case TkNpcs::NPC_STAFF_OF_DISINTEGRATION:
        {
            return (!isHunter && PlayerbotAI::IsRangedDps(bot)) ||
                (isDruid &&
                 (botAI->HasStrategy("bear", BOT_STATE_COMBAT) ||
                  botAI->HasStrategy("cat", BOT_STATE_COMBAT)));
        }
        // Shield: protection paladins and protection warriors.
        case TkNpcs::NPC_PHASESHIFT_BULWARK:
            return (isWarrior || isPaladin) && PlayerbotAI::IsTank(bot);
        default:
            return false;
    }
}

uint8 GetLegendaryWeaponSlot(Player* bot, TkItems weaponItem)
{
    switch (weaponItem)
    {
        case TkItems::ITEM_NETHERSTRAND_LONGBOW:
            return EQUIPMENT_SLOT_RANGED;
        case TkItems::ITEM_PHASESHIFT_BULWARK:
            return EQUIPMENT_SLOT_OFFHAND;
        // Rogues and shamans hold the Infinity Blade in the off hand, because Shiv and Lava Lash,
        // which they use to break Mind Control, hit with the off hand. So do frost death knights
        // once they have the Warp Slicer in the main hand.
        case TkItems::ITEM_INFINITY_BLADE:
        {
            Item* mainHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
            if (!mainHand || mainHand->GetEntry() == Id(weaponItem) || !bot->CanDualWield())
                return EQUIPMENT_SLOT_MAINHAND;

            uint8 const botClass = bot->getClass();
            bool const breaksWithOffHand = botClass == CLASS_ROGUE || botClass == CLASS_SHAMAN;
            return breaksWithOffHand || IsLegendaryWeaponItem(mainHand->GetEntry()) ?
                EQUIPMENT_SLOT_OFFHAND : EQUIPMENT_SLOT_MAINHAND;
        }
        default:
            return EQUIPMENT_SLOT_MAINHAND;
    }
}

// The item, if the bot still has to equip it because it is in the bot's bags or the wrong hand.
// Null if the weapon isn't for this bot, or the bot doesn't have it or can't use it (e.g., without
// the weapon skill).
Item* GetLegendaryWeaponToEquip(PlayerbotAI* botAI, LegendaryWeapon const& weapon)
{
    if (!IsLegendaryWeaponForBot(botAI, weapon.npc))
        return nullptr;

    Player* bot = botAI->GetBot();
    uint32 const itemId = Id(weapon.item);
    if (GetEquippedItemInSlot(bot, GetLegendaryWeaponSlot(bot, weapon.item), itemId))
        return nullptr;

    Item* item = bot->GetItemByEntry(itemId);
    return item && bot->CanUseItem(item) == EQUIP_ERR_OK ? item : nullptr;
}

// Advisors who outlive phase 3 are still up when Kael joins, and assist tanks deal with them first.
bool IsKaelthasAssistTankPullHoldActive(Player* bot, Unit* kaelthas)
{
    if (!PlayerbotAI::IsAssistTank(bot) || GetKaelthasTkPhase(kaelthas) != PHASE_FINAL)
        return false;

    TkInstanceState const* state = FindTkState(bot->GetInstanceId());
    if (state && state->kaelthasPullMs &&
        getMSTimeDiff(*state->kaelthasPullMs, getMSTime()) >= ASSIST_TANK_PULL_HOLD_MS)
    {
        return false;
    }

    return !IsAnyAdvisorAlive(bot);
}

GuidVector FindFlameStrikeGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, KAELTHAS_SPAWN_POSITION, KAELTHAS_ROOM_SEARCH_RADIUS,
        { Id(TkNpcs::NPC_FLAME_STRIKE_TRIGGER) });
}

// Measured from the bot unless a center is given.
Creature* GetNearestFlameStrikeInRadius(Player* bot, float radius, Unit* center)
{
    GuidVector const& guids = GetInstanceObjectList(
        TkState(bot->GetInstanceId()).kaelthasFlameStrikes, TK_CACHE_INTERVAL_MS, bot,
        FindFlameStrikeGuids);
    return GetNearestInList(center ? center : bot, guids, radius);
}

// Whether a charge or Killing Spree could leave the bot too close to a Flame Strike. Warriors and
// bears land in front of the target, but cats land behind it, so this covers every side.
bool CouldLandInFlameStrike(Player* bot, Unit* target)
{
    if (!target)
        return false;

    float const landingDistance = target->GetCombatReach() + bot->GetCombatReach();
    return GetNearestFlameStrikeInRadius(bot, landingDistance + FLAME_STRIKE_CLEARANCE, target);
}

GuidVector FindPhoenixGuids(Player* bot)
{
    return SortOldestFirst(FindCreatureGuidsAround(
        bot, KAELTHAS_SPAWN_POSITION, KAELTHAS_ROOM_SEARCH_RADIUS, { Id(TkNpcs::NPC_PHOENIX) }));
}

// When it "dies" and reverts to an egg, the Phoenix becomes invisible but remains alive on top of
// the egg with 1 HP. The aura check is the most consistent, because its flags (like
// NON_ATTACKABLE) aren't removed until 2s after it revives.
std::vector<Unit*> GetActivePhoenixes(PlayerbotAI* botAI)
{
    std::vector<Unit*> phoenixes = GetTkAdds(botAI, TkNpcs::NPC_PHOENIX);
    std::erase_if(phoenixes, [](Unit* phoenix)
    {
        return phoenix->HasAura(Id(TkSpells::SPELL_EMBER_BLAST));
    });

    return phoenixes;
}

GuidVector FindPhoenixEggGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, KAELTHAS_SPAWN_POSITION, KAELTHAS_ROOM_SEARCH_RADIUS,
        { Id(TkNpcs::NPC_PHOENIX_EGG) });
}

Creature* GetPhoenixEgg(Player* bot)
{
    GuidVector const& guids = GetInstanceObjectList(
        TkState(bot->GetInstanceId()).kaelthasPhoenixEggs, TK_CACHE_INTERVAL_MS, bot,
        FindPhoenixEggGuids);
    return GetNearestInList(bot, guids, PHOENIX_EGG_SEARCH_DISTANCE);
}

Player* GetNearestMindControlledPlayer(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* nearestPlayer = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot ||
            !member->HasAura(Id(TkSpells::SPELL_KAELTHAS_MIND_CONTROL)))
        {
            continue;
        }

        float const distance = bot->GetExactDist2d(member);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestPlayer = member;
        }
    }

    return nearestPlayer;
}

GuidVector FindNetherVaporGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, KAELTHAS_SPAWN_POSITION, KAELTHAS_ROOM_SEARCH_RADIUS,
        { Id(TkNpcs::NPC_NETHER_VAPOR) });
}

// Kael doesn't drop threat during Gravity Lapse, so his tank can wait out of melee range with the
// other melee bots until the vapors near them are gone.
bool ShouldHoldMeleeForNetherVapor(PlayerbotAI* botAI, Unit* kaelthas)
{
    if (!kaelthas || kaelthas->GetHealthPct() > KAELTHAS_GRAVITY_LAPSE_PHASE_HEALTH_PCT)
        return false;

    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    std::vector<Unit*> const vapors = GetTkAdds(botAI, TkNpcs::NPC_NETHER_VAPOR);
    return std::ranges::any_of(vapors, [bot](Unit* vapor)
    {
        return bot->GetExactDist2d(vapor) < NETHER_VAPOR_MELEE_HOLD_DISTANCE;
    });
}

// Kael can't be attacked during his scene at 50%, and he casts the first Gravity Lapse about 5s
// after he lands, so a cooldown used right after the scene is largely wasted.
bool ShouldHoldCooldownsForGravityLapse(Unit* kaelthas)
{
    if (!kaelthas || kaelthas->GetHealthPct() > KAELTHAS_GRAVITY_LAPSE_PHASE_HEALTH_PCT)
        return false;

    TkInstanceState const* state = FindTkState(kaelthas->GetInstanceId());
    return !state || !state->kaelthasGravityLapseMs ||
        getMSTimeDiff(*state->kaelthasGravityLapseMs, getMSTime()) < GRAVITY_LAPSE_DURATION_MS;
}

// Shared encounter state

TkInstanceState& TkState(uint32 instanceId)
{
    std::lock_guard lock(tkStateMutex);
    return tkStates[instanceId];
}

TkInstanceState* FindTkState(uint32 instanceId)
{
    std::lock_guard lock(tkStateMutex);
    auto it = tkStates.find(instanceId);
    return it != tkStates.end() ? &it->second : nullptr;
}

bool TkResetInstance(uint32 instanceId)
{
    std::lock_guard lock(tkStateMutex);
    auto it = tkStates.find(instanceId);
    if (it == tkStates.end())
        return false;

    TkInstanceState& state = it->second;
    // The creature lists are cleared but not counted. See ResetInstanceObjectList.
    bool const wasSet = state.wasAlarCastingRebirth || state.wasAlarPassive ||
        state.isAlarInPhase2 || !state.alarFlameQuillsEmbers.empty() ||
        !state.alarPhase2EmberClaims[0].IsEmpty() || !state.alarPhase2EmberClaims[1].IsEmpty() ||
        !state.voidReaverArcaneOrbs.empty() || state.advisorDpsHoldStartMs ||
        !state.thaladredTarget.IsEmpty() || state.thaladredEngagedMs ||
        state.isThaladredRevivalWaitChecked || state.kaelthasPullMs ||
        state.kaelthasGravityLapseMs;

    // Not erased because the class roles outlive encounters. See ClassRoleAssignment.
    TkInstanceState kept;
    kept.capernianTank = state.capernianTank;
    kept.sanguinarDebuffHunter = state.sanguinarDebuffHunter;
    state = std::move(kept);
    return wasSet;
}

}
