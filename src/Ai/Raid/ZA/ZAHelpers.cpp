/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZAHelpers.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <mutex>
#include <string_view>
#include <unordered_map>

using namespace EncounterHelpers;

namespace ZaHelpers
{

// Shared

namespace
{

std::mutex zaStateMutex;
std::unordered_map<uint32, ZaInstanceState> zaStates;

constexpr std::string_view BossName(ZaBosses boss)
{
    switch (boss)
    {
        case ZaBosses::DATA_AKILZON:
            return "akil'zon";
        case ZaBosses::DATA_NALORAKK:
            return "nalorakk";
        case ZaBosses::DATA_JANALAI:
            return "jan'alai";
        case ZaBosses::DATA_HALAZZI:
            return "halazzi";
        case ZaBosses::DATA_HEX_LORD_MALACRASS:
            return "hex lord malacrass";
        case ZaBosses::DATA_ZULJIN:
            return "zul'jin";
        default:
            return {};
    }
}

} // end anonymous namespace (Shared)

Unit* GetZaBoss(Player* bot, ZaBosses boss)
{
    if (!IsBossInProgress(bot, MAP_ZUL_AMAN, Id(boss)))
        return nullptr;

    return FindThreatTarget(bot, BossName(boss));
}

GuidVector FindStrangeGongGuids(Player* bot)
{
    return FindGameObjectGuidsAround(
        bot, STRANGE_GONG_POSITION, STRANGE_GONG_OBJECT_SEARCH_RADIUS,
        { Id(ZaObjects::GO_STRANGE_GONG) });
}

GameObject* GetStrangeGong(Player* bot)
{
    GuidVector const& guids = GetInstanceObjectList(
        ZaState(bot->GetInstanceId()).strangeGong, STRANGE_GONG_CACHE_INTERVAL_MS, bot,
        FindStrangeGongGuids);

    for (ObjectGuid const& guid : guids)
    {
        GameObject* gong = ObjectAccessor::GetGameObject(*bot, guid);
        if (gong && gong->isSpawned())
            return gong;
    }

    return nullptr;
}

// Akil'zon <Eagle Avatar>

bool IsInStormWindow(uint32 startMs)
{
    uint32 const elapsedMs = GetMSTimeDiffToNow(startMs);
    if (elapsedMs < AKILZON_STORM_PERIOD_MS - AKILZON_STORM_LEAD_MS)
        return false;

    uint32 const phaseMs = (elapsedMs + AKILZON_STORM_LEAD_MS) % AKILZON_STORM_PERIOD_MS;
    return phaseMs < AKILZON_STORM_LEAD_MS + AKILZON_STORM_DURATION_MS;
}

Player* GetElectricalStormTarget(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->HasAura(Id(ZaSpells::SPELL_ELECTRICAL_STORM)))
            return member;
    }

    return nullptr;
}

// Nalorakk <Bear Avatar>

bool IsNalorakkInBearForm(Unit* nalorakk)
{
    return nalorakk && nalorakk->HasAura(Id(ZaSpells::SPELL_BEARFORM));
}

// Jan'alai <Dragonhawk Avatar>

namespace
{

bool IsInJanalaiSafeZone(float x, float y)
{
    // The safe zone's shape is pentagonal, sort of like a rectangle with one of the corners cut
    // out (to exclude a fenced-off broken corner of the stage).
    size_t const count = JANALAI_SAFE_ZONE.size();
    int8 insideSign = 0;
    for (size_t i = 0; i < count; ++i)
    {
        Position const& edgeStart = JANALAI_SAFE_ZONE[i];
        Position const& edgeEnd = JANALAI_SAFE_ZONE[(i + 1) % count];

        float const cross =
            (edgeEnd.GetPositionX() - edgeStart.GetPositionX()) * (y - edgeStart.GetPositionY()) -
            (edgeEnd.GetPositionY() - edgeStart.GetPositionY()) * (x - edgeStart.GetPositionX());

        if (cross == 0.0f)
            continue;

        int8 const sign = cross > 0.0f ? 1 : -1;
        if (insideSign == 0)
            insideSign = sign;
        else if (insideSign != sign)
            return false;
    }

    return true;
}

} // end anonymous namespace (Jan'alai)

GuidVector FindJanalaiAddGuids(Player* bot)
{
    std::vector<uint32> const entries = {
        Id(ZaNpcs::NPC_AMANISHI_HATCHER),
        Id(ZaNpcs::NPC_AMANI_DRAGONHAWK_HATCHLING),
    };

    return FindCreatureGuidsAround(bot, JANALAI_TANK_POSITION, JANALAI_ADD_SEARCH_RADIUS, entries);
}

std::vector<Unit*> GetJanalaiAdds(Player* bot, ZaNpcs npc)
{
    GuidVector const& guids = GetInstanceObjectList(
        ZaState(bot->GetInstanceId()).janalaiAdds, JANALAI_ADD_CACHE_INTERVAL_MS, bot,
        FindJanalaiAddGuids);

    std::vector<Unit*> adds;
    for (ObjectGuid const& guid : guids)
    {
        if (guid.GetEntry() != Id(npc))
            continue;

        Creature* add = ObjectAccessor::GetCreature(*bot, guid);
        if (add && add->IsAlive() && add->IsInWorld())
            adds.push_back(add);
    }

    return adds;
}

std::pair<Unit*, Unit*> GetAmanishiHatcherPair(Player* bot)
{
    Unit* lowest = nullptr;
    Unit* highest = nullptr;

    for (Unit* unit : GetJanalaiAdds(bot, ZaNpcs::NPC_AMANISHI_HATCHER))
    {
        if (!lowest || unit->GetGUID().GetCounter() < lowest->GetGUID().GetCounter())
            lowest = unit;

        if (!highest || unit->GetGUID().GetCounter() > highest->GetGUID().GetCounter())
            highest = unit;
    }

    return {lowest, highest};
}

uint32 CountJanalaiHatchlingsByEntry(Player* bot)
{
    return static_cast<uint32>(
        GetJanalaiAdds(bot, ZaNpcs::NPC_AMANI_DRAGONHAWK_HATCHLING).size());
}

// Jan'alai has this aura from the start of each Fire Bomb event until the bombs go off.
bool IsJanalaiBombing(Unit* janalai)
{
    return janalai && janalai->HasAura(Id(ZaSpells::SPELL_FIRE_BOMB_CHANNEL));
}

GuidVector FindFireBombGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, JANALAI_TANK_POSITION, JANALAI_FIRE_BOMB_SEARCH_RADIUS, { Id(ZaNpcs::NPC_FIRE_BOMB) });
}

std::vector<Unit*> GetFireBombs(Player* bot)
{
    GuidVector const& guids = GetInstanceObjectList(
        ZaState(bot->GetInstanceId()).janalaiFireBombs, JANALAI_FIRE_BOMB_CACHE_INTERVAL_MS, bot,
        FindFireBombGuids);

    std::vector<Unit*> bombs;
    bombs.reserve(guids.size());
    for (ObjectGuid const& guid : guids)
    {
        Creature* bomb = ObjectAccessor::GetCreature(*bot, guid);
        if (bomb && bomb->IsAlive())
            bombs.push_back(bomb);
    }

    return bombs;
}

bool IsClearOfFireBombs(std::vector<Unit*> const& bombs, float x, float y)
{
    for (Unit* bomb : bombs)
    {
        if (bomb->GetExactDist2d(x, y) < JANALAI_FIRE_BOMB_CLEARANCE)
            return false;
    }

    return true;
}

// Searches outward from the bot for the nearest position in the safe zone that is clear of Fire
// Bombs and returns one step towards it.
bool FindSafeStepInJanalaiZone(
    Player* bot, std::vector<Unit*> const& bombs, float& stepX, float& stepY, float& stepZ)
{
    constexpr float moveDist = 3.5f;
    constexpr uint8 angleCount = 16;
    constexpr float angleStep = 2.0f * M_PI / angleCount;
    constexpr float distanceStep = 1.0f;

    constexpr uint32 ringCount =
        static_cast<uint32>(JANALAI_FIRE_BOMB_SAFE_POSITION_SEARCH_RADIUS / distanceStep);

    for (uint32 ring = 1; ring <= ringCount; ++ring)
    {
        float const distance = ring * distanceStep;
        for (uint8 i = 0; i < angleCount; ++i)
        {
            float const angle = i * angleStep;
            float const x = bot->GetPositionX() + distance * std::cos(angle);
            float const y = bot->GetPositionY() + distance * std::sin(angle);

            if (!IsInJanalaiSafeZone(x, y))
                continue;

            if (!IsClearOfFireBombs(bombs, x, y))
                continue;

            if (!CanTakeStepTowards(bot, x, y, moveDist, stepX, stepY, stepZ))
                continue;

            return true;
        }
    }

    return false;
}

// Halazzi <Lynx Avatar>

GuidVector FindCorruptedLightningTotemGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, HALAZZI_TANK_POSITION, HALAZZI_TOTEM_SEARCH_RADIUS,
        { Id(ZaNpcs::NPC_CORRUPTED_LIGHTNING_TOTEM) });
}

Creature* GetNearestCorruptedLightningTotem(Player* bot)
{
    GuidVector const& guids = GetInstanceObjectList(
        ZaState(bot->GetInstanceId()).halazziTotems, HALAZZI_TOTEM_CACHE_INTERVAL_MS, bot,
        FindCorruptedLightningTotemGuids);

    Creature* nearest = nullptr;
    float nearestDistance = ZA_CREATURE_SEARCH_RADIUS;
    for (ObjectGuid const& guid : guids)
    {
        Creature* totem = ObjectAccessor::GetCreature(*bot, guid);
        if (!totem || !totem->IsAlive())
            continue;

        float const distance = bot->GetDistance(totem);
        if (distance <= nearestDistance)
        {
            nearestDistance = distance;
            nearest = totem;
        }
    }

    return nearest;
}

// Hex Lord Malacrass

ObjectGuid FindNearbyFreezingTrapGuid(Player* bot)
{
    if (bot->GetMapId() != MAP_ZUL_AMAN)
        return ObjectGuid::Empty;

    GameObject* trap = bot->FindNearestGameObject(
        Id(ZaObjects::GO_FREEZING_TRAP), HEX_LORD_FREEZING_TRAP_SEARCH_RADIUS, true);

    return trap ? trap->GetGUID() : ObjectGuid::Empty;
}

GameObject* GetNearbyFreezingTrap(PlayerbotAI* botAI)
{
    ObjectGuid const guid = botAI->GetAiObjectContext()
        ->GetValue<ObjectGuid>("hex lord malacrass freezing trap")->Get();

    return guid.IsEmpty() ? nullptr : botAI->GetGameObject(guid);
}

GuidVector FindHexLordAddGuids(Player* bot)
{
    return FindCreatureGuidsAround(
        bot, HEX_LORD_ROOM_CENTER, HEX_LORD_ADD_SEARCH_RADIUS, HEX_LORD_ADD_ENTRIES);
}

// Zul'jin

// After phase 1, Zul'jin drops into troll form only during transformation sequences.
bool IsZuljinTransforming(Unit* zuljin)
{
    return zuljin && zuljin->GetHealthPct() <= ZULJIN_PHASE_1_HEALTH_PCT &&
        !zuljin->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_BEAR)) &&
        !zuljin->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_EAGLE)) &&
        !zuljin->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_LYNX)) &&
        !zuljin->HasAura(Id(ZaSpells::SPELL_SHAPE_OF_THE_DRAGONHAWK));
}

bool GetZuljinSpreadSlotIndex(Player* bot, size_t slotCount, size_t& slotIndex)
{
    if (slotCount == 0)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> healers;
    std::vector<Player*> rangedDps;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !PlayerbotAI::IsRanged(member))
            continue;

        if (PlayerbotAI::IsHeal(member))
            healers.push_back(member);
        else
            rangedDps.push_back(member);
    }

    auto const healerIt = std::find(healers.begin(), healers.end(), bot);
    if (healerIt != healers.end())
    {
        slotIndex = static_cast<size_t>(std::distance(healers.begin(), healerIt)) % slotCount;
        return true;
    }

    auto const dpsIt = std::find(rangedDps.begin(), rangedDps.end(), bot);
    if (dpsIt == rangedDps.end())
        return false;

    size_t const ordinal =
        healers.size() + static_cast<size_t>(std::distance(rangedDps.begin(), dpsIt));
    slotIndex = ordinal % slotCount;
    return true;
}

// The healer's big single-target heal, at the bot's highest rank. 0 for other classes.
uint32 GetZuljinGrievousThrowHealSpellId(PlayerbotAI* botAI)
{
    char const* heal = nullptr;
    switch (botAI->GetBot()->getClass())
    {
        case CLASS_PRIEST:
            heal = "greater heal";
            break;
        case CLASS_PALADIN:
            heal = "holy light";
            break;
        case CLASS_SHAMAN:
            heal = "healing wave";
            break;
        case CLASS_DRUID:
            heal = "healing touch";
            break;
        default:
            return 0;
    }

    return botAI->GetAiObjectContext()->GetValue<uint32>("spell id", heal)->Get();
}

// Grievous Throw ticks every 2s and never expires. It drops only if its target is at full health
// when it ticks. Returns the first such member within reach of the heal. The heal is looked up only
// once somebody has Grievous Throw.
Player* GetZuljinGrievousThrowHealTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    std::optional<SpellReach> reach;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) || member->IsFullHealth() ||
            !member->HasAura(Id(ZaSpells::SPELL_GRIEVOUS_THROW)))
        {
            continue;
        }

        if (!reach)
        {
            uint32 const healSpellId = GetZuljinGrievousThrowHealSpellId(botAI);
            if (!healSpellId)
                return nullptr;

            reach = GetSpellReach(bot, healSpellId);
        }

        if (IsInSpellReach(bot, member, *reach))
            return member;
    }

    return nullptr;
}

Player* GetZuljinCreepingParalysisDispelTarget(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* closestTarget = nullptr;
    float closestDistance = std::numeric_limits<float>::max();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->HasAura(Id(ZaSpells::SPELL_CREEPING_PARALYSIS)))
            continue;

        float distance = bot->GetExactDist(member);
        if (distance < closestDistance)
        {
            closestTarget = member;
            closestDistance = distance;
        }
    }

    return closestTarget;
}

// Shared encounter state

ZaInstanceState& ZaState(uint32 instanceId)
{
    std::lock_guard lock(zaStateMutex);
    return zaStates[instanceId];
}

bool ZaResetInstance(uint32 instanceId)
{
    std::lock_guard lock(zaStateMutex);
    auto it = zaStates.find(instanceId);
    if (it == zaStates.end())
        return false;

    ZaInstanceState& state = it->second;
    bool const wasSet = state.akilzonStormCycleStartMs.has_value();

    // Not erased because the gong is rung outside encounters.
    ZaInstanceState kept;
    kept.strangeGong = std::move(state.strangeGong);
    state = std::move(kept);
    return wasSet;
}

}
