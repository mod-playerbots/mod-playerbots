/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HyjalHelpers.h"
#include "EncounterHelpers.h"
#include "HyjalActions.h"
#include "Playerbots.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatHelpers.h"
#include "Timer.h"
#include <algorithm>
#include <iterator>
#include <limits>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <utility>

using namespace EncounterHelpers;

namespace HyjalHelpers
{

// Shared

namespace
{

std::mutex hyjalStateMutex;
std::unordered_map<uint32, HyjalInstanceState> hyjalStates;

std::vector<Position> const& GetCachedHazardPositions(PlayerbotAI* botAI, char const* value)
{
    return botAI->GetAiObjectContext()->GetValue<std::vector<Position>>(value)->RefGet();
}

// The span of a ring that a circular ground hazard covers.
bool GetHazardBlockedArc(
    Position const& ringCenter, float ringRadius, Position const& hazard, float hazardRadius,
    BlockedArc& arc)
{
    float const centerToHazard =
        hazard.GetExactDist2d(ringCenter.GetPositionX(), ringCenter.GetPositionY());

    if (centerToHazard <= 0.0f)
    {
        arc = { 0.0f, static_cast<float>(M_PI) };
        return ringRadius < hazardRadius;
    }

    float const cosHalfWidth =
        (centerToHazard * centerToHazard + ringRadius * ringRadius - hazardRadius * hazardRadius) /
        (2.0f * centerToHazard * ringRadius);

    if (cosHalfWidth >= 1.0f)
        return false;

    arc.center = std::atan2(
        hazard.GetPositionY() - ringCenter.GetPositionY(),
        hazard.GetPositionX() - ringCenter.GetPositionX());
    arc.halfWidth = (cosHalfWidth <= -1.0f) ? static_cast<float>(M_PI) : std::acos(cosHalfWidth);

    return true;
}

// The angle nearest to the preferred one that clears every blocked arc.
bool FindNearestUnblockedAngle(
    std::vector<BlockedArc> const& blocked, float preferred, float& unblocked)
{
    auto offsetFrom = [](float angle, float from)
    {
        float offset = Position::NormalizeOrientation(angle - from);
        if (offset > M_PI)
            offset -= 2.0f * M_PI;

        return offset;
    };

    auto isUnblocked = [&blocked, &offsetFrom](float angle)
    {
        for (BlockedArc const& arc : blocked)
        {
            if (std::fabs(offsetFrom(angle, arc.center)) < arc.halfWidth)
                return false;
        }

        return true;
    };

    if (isUnblocked(preferred))
    {
        unblocked = preferred;
        return true;
    }

    constexpr float edgeNudge = 0.01f;
    bool found = false;
    float bestOffset = std::numeric_limits<float>::max();

    for (BlockedArc const& arc : blocked)
    {
        for (int8 side = -1; side <= 1; side += 2)
        {
            float const edge = arc.center + side * (arc.halfWidth + edgeNudge);
            if (!isUnblocked(edge))
                continue;

            float const offset = offsetFrom(edge, preferred);
            if (std::fabs(offset) < std::fabs(bestOffset))
            {
                bestOffset = offset;
                unblocked = edge;
                found = true;
            }
        }
    }

    return found;
}

// A step toward a point on a circle, at the angle nearest to preferred that the bot can reach.
bool FindStepToCircle(
    Player* bot, Position const& center, float radius, float preferredAngle, float moveDist,
    float& stepX, float& stepY, float& stepZ, std::function<bool(float, float)> const& isAcceptable)
{
    float const centerX = center.GetPositionX();
    float const centerY = center.GetPositionY();

    constexpr uint8 fanSteps = 8;
    constexpr float fanStep = static_cast<float>(M_PI) / fanSteps;

    for (uint8 step = 0; step <= fanSteps; ++step)
    {
        float const delta = fanStep * step;
        uint8 const candidates = (step == 0) ? 1 : 2;
        for (uint8 i = 0; i < candidates; ++i)
        {
            float const angle = preferredAngle + (i == 0 ? delta : -delta);
            float const targetX = centerX + std::cos(angle) * radius;
            float const targetY = centerY + std::sin(angle) * radius;

            if (isAcceptable && !isAcceptable(targetX, targetY))
                continue;

            if (!CanTakeStepTowards(bot, targetX, targetY, moveDist, stepX, stepY, stepZ))
                continue;

            if (isAcceptable && !isAcceptable(stepX, stepY))
                continue;

            return true;
        }
    }

    return false;
}

// A step out of a hazard, at the heading nearest to straight out that the bot can reach.
bool GetHazardEscapeStep(
    Player* bot, Position const& hazard, float escapeRadius, float moveDist, float& stepX,
    float& stepY, float& stepZ, std::function<bool(float, float)> const& isAcceptable)
{
    float const centerX = hazard.GetPositionX();
    float const centerY = hazard.GetPositionY();
    float escapeAngle =
        std::atan2(bot->GetPositionY() - centerY, bot->GetPositionX() - centerX);

    if (bot->GetExactDist2d(centerX, centerY) <= 0.1f)
        escapeAngle = bot->GetOrientation();

    return FindStepToCircle(
        bot, hazard, escapeRadius, escapeAngle, moveDist, stepX, stepY, stepZ, isAcceptable);
}

struct RangedGroups
{
    std::vector<Player*> healers;
    std::vector<Player*> rangedDps;
};

RangedGroups GetRangedGroups(Player* bot)
{
    RangedGroups result;
    for (Player* member : GetRangedMembers(bot))
    {
        if (PlayerbotAI::IsHeal(member))
            result.healers.push_back(member);
        else
            result.rangedDps.push_back(member);
    }

    return result;
}

std::pair<size_t, size_t> GetBotCircleIndexAndCount(Player* bot, RangedGroups const& groups)
{
    std::vector<Player*> const& vec = PlayerbotAI::IsHeal(bot) ? groups.healers : groups.rangedDps;
    auto it = std::find(vec.begin(), vec.end(), bot);
    size_t index = (it != vec.end()) ? std::distance(vec.begin(), it) : 0;

    return {index, vec.size()};
}

constexpr std::string_view BossName(HyjalBosses boss)
{
    switch (boss)
    {
        case HyjalBosses::DATA_RAGE_WINTERCHILL:
            return "rage winterchill";
        case HyjalBosses::DATA_ANETHERON:
            return "anetheron";
        case HyjalBosses::DATA_KAZROGAL:
            return "kaz'rogal";
        case HyjalBosses::DATA_AZGALOR:
            return "azgalor";
        case HyjalBosses::DATA_ARCHIMONDE:
            return "archimonde";
        default:
            return {};
    }
}

} // end anonymous namespace (Shared)

Unit* GetHyjalBoss(Player* bot, HyjalBosses boss)
{
    if (!IsBossInProgress(bot, HYJAL_MAP_ID, Id(boss)))
        return nullptr;

    return FindThreatTarget(bot, BossName(boss));
}

bool GetMeleeHazardManeuverStep(
    Player* bot, Unit* boss, std::vector<Position> const& hazards, float hazardRadius,
    std::vector<BlockedArc> const& extraBlocked, float& stepX, float& stepY, float& stepZ,
    std::function<bool(float, float)> const& isAcceptable)
{
    constexpr float moveDist = 10.0f;
    float const meleeRadius = bot->GetMeleeRange(boss) - MELEE_RANGE_INSET;

    std::vector<BlockedArc> blocked;
    blocked.reserve(hazards.size() + extraBlocked.size());
    for (Position const& hazard : hazards)
    {
        BlockedArc hazardArc;
        if (GetHazardBlockedArc(boss->GetPosition(), meleeRadius, hazard, hazardRadius, hazardArc))
            blocked.push_back(hazardArc);
    }

    blocked.insert(blocked.end(), extraBlocked.begin(), extraBlocked.end());

    float const bossX = boss->GetPositionX();
    float const bossY = boss->GetPositionY();
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();

    float standAngle;
    if (FindNearestUnblockedAngle(blocked, std::atan2(botY - bossY, botX - bossX), standAngle))
    {
        float const targetX = bossX + std::cos(standAngle) * meleeRadius;
        float const targetY = bossY + std::sin(standAngle) * meleeRadius;
        float const distToTarget = bot->GetExactDist2d(targetX, targetY);

        constexpr float minStepDistance = 0.5f;
        if (distToTarget < minStepDistance)
            return false;

        float const stepDist = std::min(moveDist, distToTarget);
        stepX = botX + ((targetX - botX) / distToTarget) * stepDist;
        stepY = botY + ((targetY - botY) / distToTarget) * stepDist;
        stepZ = bot->GetPositionZ();
        return true;
    }

    Position const* nearest = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    for (Position const& hazard : hazards)
    {
        float const distance = bot->GetExactDist2d(hazard);
        if (distance < nearestDistance)
        {
            nearest = &hazard;
            nearestDistance = distance;
        }
    }

    if (!nearest || nearestDistance >= hazardRadius)
        return false;

    constexpr float escapeMargin = 2.0f;
    return GetHazardEscapeStep(
        bot, *nearest, hazardRadius + escapeMargin, moveDist, stepX, stepY, stepZ, isAcceptable);
}

std::vector<Player*> GetRangedMembers(Player* bot)
{
    std::vector<Player*> members;
    Group* group = bot->GetGroup();
    if (!group)
        return members;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsRanged(member))
        {
            members.push_back(member);
        }
    }

    return members;
}

// Moves a healer or ranged DPS to its position on its ring in straight steps. Each bot's position
// is set once per pull. A position can be inside a hole in the navmesh, such as one under a
// ballista, so a bot whose step is blocked stops there and counts as arrived.
bool GetRangedRingStep(
    Player* bot, Position const& center, float healerRadius, float dpsRadius,
    std::optional<Position>& ringPoint, float& stepX, float& stepY, float& stepZ, bool& reached)
{
    if (!ringPoint)
    {
        RangedGroups const groups = GetRangedGroups(bot);
        auto const [botIndex, count] = GetBotCircleIndexAndCount(bot, groups);
        if (count == 0)
            return false;

        constexpr float arcSpan = 2.0f * static_cast<float>(M_PI);
        constexpr float arcCenter = 0.0f;
        constexpr float arcStart = arcCenter - arcSpan / 2.0f;
        float const angle = (count == 1) ? arcCenter :
            (arcStart + arcSpan * static_cast<float>(botIndex) / static_cast<float>(count));

        float const radius = PlayerbotAI::IsHeal(bot) ? healerRadius : dpsRadius;
        ringPoint = Position(
            center.GetPositionX() + std::cos(angle) * radius,
            center.GetPositionY() + std::sin(angle) * radius, center.GetPositionZ());
    }

    constexpr float moveDist = 3.5f;
    if (bot->GetExactDist2d(*ringPoint) <= HYJAL_ARRIVAL_DISTANCE ||
        !CanTakeStepTowards(
            bot, ringPoint->GetPositionX(), ringPoint->GetPositionY(), moveDist, stepX, stepY,
            stepZ))
    {
        reached = true;
        return false;
    }

    return true;
}

// A mage, paladin, or rogue can clear a debuff with Ice Block, Divine Shield, or Cloak of Shadows
// now. The global cooldown is left out, because a bot held only by it can cast a moment later.
bool CanCastSelfImmunity(Player* bot)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || !bot->HasSpell(spellId) || bot->GetSpellHistory()->HasCooldown(spellId))
        return false;

    // Forbearance blocks Divine Shield, and Hypothermia Ice Block.
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    return spellInfo &&
        !(spellInfo->ExcludeCasterAuraSpell && bot->HasAura(spellInfo->ExcludeCasterAuraSpell));
}

// Rage Winterchill

bool GetDeathAndDecayPosition(PlayerbotAI* botAI, Position& deathAndDecay)
{
    std::vector<Position> const& positions =
        GetCachedHazardPositions(botAI, "hyjal death and decay");
    if (positions.empty())
        return false;

    deathAndDecay = positions.front();
    return true;
}

bool IsNearDeathAndDecay(PlayerbotAI* botAI, float radius)
{
    Position deathAndDecay;
    return GetDeathAndDecayPosition(botAI, deathAndDecay) &&
        botAI->GetBot()->GetExactDist2d(deathAndDecay) < radius;
}

bool IsInDeathAndDecay(PlayerbotAI* botAI)
{
    return IsNearDeathAndDecay(botAI, DEATH_AND_DECAY_HAZARD_RADIUS);
}

// Anetheron

Player* GetInfernoTarget(Unit* anetheron)
{
    if (!anetheron)
        return nullptr;

    Spell* inferno = anetheron->FindCurrentSpellBySpellId(Id(HyjalSpells::SPELL_INFERNO));
    if (!inferno)
        return nullptr;

    Unit* target = inferno->m_targets.GetUnitTarget();
    return target ? target->ToPlayer() : nullptr;
}

// Every living Towering Infernal, oldest first.
GuidVector FindInfernalGuids(Player* bot)
{
    GuidVector guids = FindCreatureGuidsAround(
        bot, ANETHERON_TANK_POSITION, INFERNAL_SEARCH_RADIUS,
        { Id(HyjalNpcs::NPC_TOWERING_INFERNAL) });

    std::sort(guids.begin(), guids.end(), [](ObjectGuid const& first, ObjectGuid const& second)
    {
        return first.GetCounter() < second.GetCounter();
    });

    return guids;
}

GuidVector const& GetInfernalGuids(Player* bot)
{
    return GetInstanceObjectList(
        HyjalState(bot->GetInstanceId()).anetheronInfernals, INFERNAL_CACHE_INTERVAL_MS, bot,
        FindInfernalGuids);
}

// The first Infernal that the Infernal tank does not have aggro on.
Unit* GetLooseInfernal(PlayerbotAI* botAI)
{
    Player* infernalTank = GetInfernalTank(botAI->GetBot());
    if (!infernalTank)
        return nullptr;

    for (ObjectGuid const guid : GetInfernalGuids(botAI->GetBot()))
    {
        Unit* infernal = botAI->GetUnit(guid);
        if (infernal && infernal->IsAlive() && infernal->GetVictim() != infernalTank)
            return infernal;
    }

    return nullptr;
}

Unit* GetNearestInfernal(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* nearest = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    for (ObjectGuid const guid : GetInfernalGuids(bot))
    {
        Unit* infernal = botAI->GetUnit(guid);
        if (!infernal || !infernal->IsAlive())
            continue;

        float const distance = bot->GetExactDist2d(infernal);
        if (distance < nearestDistance)
        {
            nearest = infernal;
            nearestDistance = distance;
        }
    }

    return nearest;
}

// The Infernal a ranged bot should attack instead of the boss, if any. It is the oldest Infernal
// alive within engage range, but in practice, a raid should have only one up at a time.
Unit* GetInfernalToAttack(PlayerbotAI* botAI, Unit* anetheron)
{
    if (!anetheron || anetheron->GetHealthPct() <= BOSS_BURN_HEALTH_PCT)
        return nullptr;

    Player* bot = botAI->GetBot();
    for (ObjectGuid const guid : GetInfernalGuids(bot))
    {
        Unit* infernal = botAI->GetUnit(guid);
        if (!infernal || !infernal->IsAlive())
            continue;

        if (bot->GetExactDist2d(infernal) < INFERNAL_RANGED_ENGAGE_DISTANCE)
            return infernal;
    }

    return nullptr;
}

Unit* GetInfernalTargetingBot(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const guid : GetInfernalGuids(bot))
    {
        Unit* infernal = botAI->GetUnit(guid);
        if (infernal && infernal->GetVictim() == bot)
            return infernal;
    }

    return nullptr;
}

// This and GetInfernalTank both pick the first living assist tank, so keep them in step.
bool IsInfernalTank(Player* bot)
{
    return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true);
}

Player* GetInfernalTank(Player* bot)
{
    return GetGroupAssistTank(bot, 0);
}

// Whichever of the two positions the Infernal tank stands nearer.
Position const& GetInfernalTankPosition(Player* bot)
{
    Player* infernalTank = GetInfernalTank(bot);
    Player* from = infernalTank ? infernalTank : bot;

    Position const& east = ANETHERON_E_INFERNAL_POSITION;
    Position const& west = ANETHERON_W_INFERNAL_POSITION;
    return from->GetExactDist2d(east.GetPositionX(), east.GetPositionY()) <=
        from->GetExactDist2d(west.GetPositionX(), west.GetPositionY()) ? east : west;
}

// Kaz'rogal

float GetKazrogalRangedArcRadius(Unit* kazrogal)
{
    return (kazrogal && kazrogal->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
        ? KAZROGAL_RANGED_ARC_APPROACH_RADIUS : KAZROGAL_RANGED_ARC_RADIUS;
}

float GetKazrogalRangedArcSpan(float radius)
{
    float const ratio = KAZROGAL_RANGED_ARC_HALF_WIDTH / radius;
    return 2.0f * std::asin(ratio < 1.0f ? ratio : 1.0f);
}

// This bot's slot, with the ranged spread evenly along the arc in group order.
bool GetKazrogalRangedArcSlot(Player* bot, Unit* kazrogal, float& x, float& y)
{
    std::vector<Player*> const rangedMembers = GetRangedMembers(bot);
    auto const findIt = std::find(rangedMembers.begin(), rangedMembers.end(), bot);
    if (findIt == rangedMembers.end())
        return false;

    size_t const count = rangedMembers.size();
    size_t const botIndex = std::distance(rangedMembers.begin(), findIt);

    float const arcRadius = GetKazrogalRangedArcRadius(kazrogal);
    float const arcSpan = GetKazrogalRangedArcSpan(arcRadius);
    float const arcStart = KAZROGAL_RANGED_ARC_CENTER - arcSpan / 2.0f;

    float const angle = (count == 1) ? KAZROGAL_RANGED_ARC_CENTER :
        (arcStart + arcSpan * static_cast<float>(botIndex) / static_cast<float>(count - 1));

    x = kazrogal->GetPositionX() + arcRadius * std::cos(angle);
    y = kazrogal->GetPositionY() + arcRadius * std::sin(angle);
    return true;
}

bool IsKazrogalManaUser(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_DEATH_KNIGHT:
            return false;
        case CLASS_DRUID:
            return PlayerbotAI::IsRanged(bot);
        default:
            return true;
    }
}

bool HasMarkOfKazrogal(Player* bot)
{
    return bot->HasAura(Id(HyjalSpells::SPELL_MARK_OF_KAZROGAL));
}

// Whether a healer on the arc may leave its slot to reach its heal target. The reach walks from
// where the healer stands toward the target and stops just in heal range. That point has to be
// within KAZROGAL_HEALER_LEASH_DISTANCE of the slot and clear of War Stomp and of bots running from
// the group.
bool IsKazrogalHealerReachAllowed(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* kazrogal = GetHyjalBoss(bot, HyjalBosses::DATA_KAZROGAL);
    float slotX;
    float slotY;
    if (!kazrogal || !GetKazrogalRangedArcSlot(bot, kazrogal, slotX, slotY))
        return false;

    if (bot->GetExactDist2d(slotX, slotY) > KAZROGAL_HEALER_LEASH_DISTANCE + HYJAL_ARRIVAL_DISTANCE)
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("party member to heal")->Get();
    if (!target)
        return false;

    float const toTarget = bot->GetExactDist2d(target);
    float const shortfall = toTarget - bot->GetCombatReach() - target->GetCombatReach() -
        botAI->GetRange("heal");
    if (shortfall <= 0.0f)
        return false;

    // Where the reach stops: on the line from the healer to the target, just in heal range.
    float const stopX =
        bot->GetPositionX() + (target->GetPositionX() - bot->GetPositionX()) * shortfall / toTarget;
    float const stopY =
        bot->GetPositionY() + (target->GetPositionY() - bot->GetPositionY()) * shortfall / toTarget;
    Position const stop(stopX, stopY, bot->GetPositionZ());
    if (stop.GetExactDist2d(slotX, slotY) > KAZROGAL_HEALER_LEASH_DISTANCE)
        return false;

    if (kazrogal->GetExactDist2d(stopX, stopY) < GetKazrogalRangedArcRadius(kazrogal))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return true;

    // A bot running from the group moves away from anybody this close, so the healer would push it
    // farther out.
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member))
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI ||
            !KazrogalMoveAwayFromGroupAction::IsBelowManaThreshold(memberAI->GetAiObjectContext()))
        {
            continue;
        }

        if (member->GetExactDist2d(stopX, stopY) < MARK_EXPLOSION_CLEARANCE)
            return false;
    }

    return true;
}

// Azgalor

bool IsSafeFromAzgalorCleave(Unit* azgalor, float x, float y, float radius)
{
    Unit* victim = azgalor->GetVictim();
    if (!victim)
        return true;

    if (victim->GetExactDist2d(x, y) > radius)
        return true;

    Position const candidate(x, y, azgalor->GetPositionZ());
    return !azgalor->HasInArc(CLEAVE_ARC_CLEARANCE, &candidate);
}

std::vector<Position> const& GetRainOfFirePositions(PlayerbotAI* botAI)
{
    return GetCachedHazardPositions(botAI, "hyjal rain of fire");
}

bool IsNearRainOfFire(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();
    for (Position const& position : GetRainOfFirePositions(botAI))
    {
        if (bot->GetExactDist2d(position) < radius)
            return true;
    }

    return false;
}

bool IsInRainOfFire(PlayerbotAI* botAI)
{
    return IsNearRainOfFire(botAI, RAIN_OF_FIRE_HAZARD_RADIUS);
}

bool IsDoomed(Player* bot)
{
    return bot->HasAura(Id(HyjalSpells::SPELL_DOOM));
}

// The first assist tank picks up Doomguards, unless it has Doom, in which case the second assist
// tank takes over.
bool IsDoomguardTank(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Player* firstAssistTank = GetGroupAssistTank(bot, 0);
    if (!firstAssistTank)
        return false;

    if (firstAssistTank == bot)
        return true;

    return IsDoomed(firstAssistTank) && GetGroupAssistTank(bot, 1) == bot;
}

bool AnyGroupMemberHasDoom(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && IsDoomed(member))
            return true;
    }

    return false;
}

GuidVector FindLesserDoomguardGuids(Player* bot)
{
    GuidVector guids = FindCreatureGuidsAround(
        bot, AZGALOR_TANK_POSITION, DOOMGUARD_SEARCH_RADIUS,
        { Id(HyjalNpcs::NPC_LESSER_DOOMGUARD) });

    std::sort(guids.begin(), guids.end(), [](ObjectGuid const& first, ObjectGuid const& second)
    {
        return first.GetCounter() < second.GetCounter();
    });

    return guids;
}

// The oldest living Lesser Doomguard, so every bot picks the same one.
Unit* GetLesserDoomguard(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    GuidVector const& guids = GetInstanceObjectList(
        HyjalState(bot->GetInstanceId()).azgalorDoomguards, DOOMGUARD_CACHE_INTERVAL_MS, bot,
        FindLesserDoomguardGuids);
    for (ObjectGuid const& guid : guids)
    {
        Unit* doomguard = botAI->GetUnit(guid);
        if (doomguard && doomguard->IsAlive() && doomguard->IsInWorld())
            return doomguard;
    }

    return nullptr;
}

Unit* GetAzgalorRangedTarget(PlayerbotAI* botAI, Unit* azgalor)
{
    if (!azgalor || azgalor->GetHealthPct() <= BOSS_BURN_HEALTH_PCT)
        return azgalor;

    Unit* doomguard = GetLesserDoomguard(botAI);
    if (doomguard &&
        botAI->GetBot()->GetExactDist2d(doomguard) < DOOMGUARD_RANGED_ENGAGE_DISTANCE)
    {
        return doomguard;
    }

    return azgalor;
}

// Every pet follows the ranged priority, including the pets of melee.
Unit* GetAzgalorPetTarget(PlayerbotAI* botAI, Creature* pet)
{
    if (!pet)
        return nullptr;

    Unit* azgalor = GetHyjalBoss(botAI->GetBot(), HyjalBosses::DATA_AZGALOR);
    Unit* target = GetAzgalorRangedTarget(botAI, azgalor);
    return target && pet->IsValidAttackTarget(target) ? target : nullptr;
}

// Archimonde

// When Archimonde reaches 10% health, Tyrande gives everybody Protection of Elune (38528), which
// makes them immune to all damage for 60s while Ancient Wisps finish him off. The fight is over at
// that point, so the boss strategies stop.
bool HasProtectionOfElune(Player* bot)
{
    return bot->HasAura(Id(HyjalSpells::SPELL_PROTECTION_OF_ELUNE));
}

std::vector<Position> const& GetDoomfirePositions(PlayerbotAI* botAI)
{
    return GetCachedHazardPositions(botAI, "hyjal doomfire trail");
}

bool IsNearDoomfire(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();
    for (Position const& position : GetDoomfirePositions(botAI))
    {
        if (bot->GetExactDist2d(position) < radius)
            return true;
    }

    return false;
}

bool IsPositionNearDoomfire(PlayerbotAI* botAI, float x, float y, float radius)
{
    for (Position const& position : GetDoomfirePositions(botAI))
    {
        if (position.GetExactDist2d(x, y) < radius)
            return true;
    }

    return false;
}

// The player Archimonde aims Air Burst at, for the 1.7s he casts it.
Player* GetAirBurstTarget(Unit* archimonde)
{
    if (!archimonde)
        return nullptr;

    Spell* airBurst = archimonde->FindCurrentSpellBySpellId(Id(HyjalSpells::SPELL_AIR_BURST));
    if (!airBurst)
        return nullptr;

    Unit* target = airBurst->m_targets.GetUnitTarget();
    return target ? target->ToPlayer() : nullptr;
}

// A bot moves from Air Burst when it or Archimonde's tank is the target and it stands within
// AIR_BURST_CLEARANCE of the tank. The tank itself stays put.
bool ShouldMoveFromAirBurst(Player* bot, Unit* archimonde, Unit* target)
{
    if (!archimonde || !target)
        return false;

    Unit* tank = archimonde->GetVictim();
    if (!tank || tank == bot)
        return false;

    if (target != bot && target != tank)
        return false;

    return bot->GetExactDist2d(tank) < AIR_BURST_CLEARANCE;
}

// Shared encounter state

HyjalInstanceState& HyjalState(uint32 instanceId)
{
    std::lock_guard lock(hyjalStateMutex);
    return hyjalStates[instanceId];
}

HyjalInstanceState const* FindHyjalState(uint32 instanceId)
{
    std::lock_guard lock(hyjalStateMutex);
    auto const it = hyjalStates.find(instanceId);
    return it != hyjalStates.end() ? &it->second : nullptr;
}

bool IsAssistTankPullHoldActive(Player* bot)
{
    if (!PlayerbotAI::IsAssistTank(bot))
        return false;

    HyjalInstanceState const* state = FindHyjalState(bot->GetInstanceId());
    return !state || !state->bossPullMs ||
        getMSTimeDiff(*state->bossPullMs, getMSTime()) < ASSIST_TANK_PULL_HOLD_MS;
}

bool HyjalResetInstance(uint32 instanceId)
{
    std::lock_guard lock(hyjalStateMutex);
    auto const it = hyjalStates.find(instanceId);
    if (it == hyjalStates.end())
        return false;

    // The creature lists are cleared but not counted. See ResetInstanceObjectList.
    bool const wasSet = it->second.bossPullMs.has_value();
    hyjalStates.erase(it);
    return wasSet;
}

}
