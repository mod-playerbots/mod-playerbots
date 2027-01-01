/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EncounterHelpers.h"
#include "AiFactory.h"
#include "AttackAction.h"
#include "AttackersValue.h"
#include "CellImpl.h"
#include "CharmInfo.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DBCStructure.h"
#include "DKActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "GameObject.h"
#include "GenericSpellActions.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "HunterActions.h"
#include "InstanceScript.h"
#include "LastMovementValue.h"
#include "MageActions.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PaladinActions.h"
#include "PathGenerator.h"
#include "Pet.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RogueActions.h"
#include "RtiTargetValue.h"
#include "ShamanActions.h"
#include "Spell.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UseItemAction.h"
#include "WarlockActions.h"
#include "WarriorActions.h"
#include <algorithm>
#include <cmath>
#include <list>
#include <map>
#include <string>
#include <tuple>
#include <unordered_set>

namespace EncounterHelpers
{

// Instance Script Callers

bool IsEncounterInProgress(Player* bot, uint32 mapId)
{
    if (bot->GetMapId() != mapId)
        return false;

    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->IsEncounterInProgress();
}

bool IsBossInProgress(WorldObject* object, uint32 mapId, uint32 bossId)
{
    if (!object || object->GetMapId() != mapId)
        return false;

    InstanceScript* instance = object->GetInstanceScript();
    return instance && instance->GetBossState(bossId) == IN_PROGRESS;
}

std::optional<uint32> GetBossInProgress(Player* bot, uint32 mapId)
{
    if (bot->GetMapId() != mapId)
        return std::nullopt;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return std::nullopt;

    for (uint32 bossId = 0; bossId < instance->GetEncounterCount(); ++bossId)
    {
        if (instance->GetBossState(bossId) == IN_PROGRESS)
            return bossId;
    }

    return std::nullopt;
}

// Class Roles
// A job given to one raid member of a class, such as a mage tank.

namespace
{

constexpr ClassRoleText CLASS_ROLE_ASSISTANT_TEXT = {
    "class_role_assistant",
    "%name is the best-geared %class with the assistant flag and is the %role.",
};
constexpr ClassRoleText CLASS_ROLE_PREFERRED_SPEC_BOT_TEXT = {
    "class_role_preferred_spec_bot",
    "%name is the best-geared %specclass bot and is the %role. Give a %class the assistant flag "
    "to choose someone else.",
};
constexpr ClassRoleText CLASS_ROLE_BOT_TEXT = {
    "class_role_bot",
    "%name is the best-geared %class bot and is the %role. Give a %class the assistant flag to "
    "choose someone else.",
};
constexpr ClassRoleText CLASS_ROLE_NONE_TEXT = {
    "class_role_none",
    "No %class is present to be the %role.",
};
constexpr ClassRoleText CLASS_ROLE_HANDOVER_TEXT = {
    "class_role_handover",
    "%name takes over as the %role.",
};

std::string GetClassRoleText(
    ClassRoleText const& text, std::map<std::string, std::string> const& placeholders = {})
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(
        text.name, text.defaultText, placeholders);
}

ClassRoleText const& GetClassRoleChoiceText(ClassRoleChoiceReason reason)
{
    switch (reason)
    {
        case ClassRoleChoiceReason::Assistant:
            return CLASS_ROLE_ASSISTANT_TEXT;
        case ClassRoleChoiceReason::PreferredSpecBot:
            return CLASS_ROLE_PREFERRED_SPEC_BOT_TEXT;
        case ClassRoleChoiceReason::Bot:
            return CLASS_ROLE_BOT_TEXT;
        default:
            return CLASS_ROLE_NONE_TEXT;
    }
}

bool SayClassRoleChoice(
    PlayerbotAI* botAI, ClassRole const& role, ClassRoleChoice const& choice, bool isHandover)
{
    std::map<std::string, std::string> placeholders = {
        { "%role", GetClassRoleText(role.role) },
        { "%class", GetClassRoleText(role.candidate) },
    };

    if (role.preferredSpec)
        placeholders["%specclass"] = GetClassRoleText(role.preferredCandidate);

    if (!choice.guid.IsEmpty())
    {
        Player* player = ObjectAccessor::GetPlayer(*botAI->GetBot(), choice.guid);
        if (!player)
            return false;

        placeholders["%name"] = player->GetName();
    }

    ClassRoleText const& text =
        isHandover ? CLASS_ROLE_HANDOVER_TEXT : GetClassRoleChoiceText(choice.reason);
    return botAI->SayToRaid(GetClassRoleText(text, placeholders));
}

} // end anonymous namespace (Class Roles)

ClassRoleChoice FindClassRoleChoice(PlayerbotAI* botAI, uint32 mapId, ClassRole const& role)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || bot->GetMapId() != mapId)
        return {};

    ClassRoleChoice best;
    uint32 bestGearScore = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            member->getClass() != role.playerClass)
        {
            continue;
        }

        ObjectGuid const guid = member->GetGUID();
        bool const isAssistant = group->IsAssistant(guid);
        if (!isAssistant && !GET_PLAYERBOT_AI(member))
            continue;

        std::optional<uint8> spec;
        if (role.requiredSpec || role.preferredSpec)
            spec = AiFactory::GetPlayerSpecTab(member);

        if (role.requiredSpec && spec != role.requiredSpec)
            continue;

        ClassRoleChoiceReason reason = ClassRoleChoiceReason::Bot;
        if (isAssistant)
            reason = ClassRoleChoiceReason::Assistant;
        else if (role.preferredSpec && spec == role.preferredSpec)
            reason = ClassRoleChoiceReason::PreferredSpecBot;

        auto const rank = std::tuple(reason, botAI->GetEquipGearScore(member));
        auto const bestRank = std::tuple(best.reason, bestGearScore);
        if (rank > bestRank || (rank == bestRank && guid < best.guid))
        {
            best = { guid, reason };
            bestGearScore = std::get<1>(rank);
        }
    }

    return best;
}

bool UpdateClassRoleAssignments(
    PlayerbotAI* botAI, uint32 mapId, std::initializer_list<ClassRoleSlot> slots)
{
    Player* bot = botAI->GetBot();
    bool const isInEncounter = IsEncounterInProgress(bot, mapId);
    bool changed = false;
    for (ClassRoleSlot const& slot : slots)
    {
        std::optional<ClassRoleChoice>& choice = slot.assignment.choice;
        if (isInEncounter && GetClassRolePlayer(bot, slot.assignment))
            continue;

        ClassRoleChoice const next = FindClassRoleChoice(botAI, mapId, slot.role);
        if (choice == next)
            continue;

        bool const isHandover = isInEncounter && choice && !next.guid.IsEmpty();
        choice = next;
        changed = true;

        if (isHandover && SayClassRoleChoice(botAI, slot.role, next, true))
            slot.assignment.announcedChoice = next;
    }

    return changed;
}

bool UpdateClassRoleAnnouncement(
    PlayerbotAI* botAI, uint32 bossEntry, Position const& bossSpawn, float announceDistance,
    float rearmDistance, std::initializer_list<ClassRoleSlot> slots,
    std::optional<float> minAnnounceZ)
{
    Player* bot = botAI->GetBot();
    float const distance = bot->GetExactDist2d(bossSpawn);
    if (distance > rearmDistance)
    {
        bool reset = false;
        for (ClassRoleSlot const& slot : slots)
            reset |= ResetIfSet(slot.assignment.announcedChoice);

        return reset;
    }

    if (distance > announceDistance || (minAnnounceZ && bot->GetPositionZ() < *minAnnounceZ))
        return false;

    auto const isUnannounced = [](ClassRoleSlot const& slot)
    {
        return slot.assignment.choice &&
            slot.assignment.choice != slot.assignment.announcedChoice;
    };

    if (std::ranges::none_of(slots, isUnannounced))
        return false;

    // The checks above keep this grid search to the rare tick with something to announce.
    if (!bot->FindNearestCreature(bossEntry, rearmDistance))
        return false;

    for (ClassRoleSlot const& slot : slots)
    {
        if (!isUnannounced(slot))
            continue;

        slot.assignment.announcedChoice = slot.assignment.choice;
        SayClassRoleChoice(botAI, slot.role, *slot.assignment.choice, false);
    }

    return true;
}

Player* GetClassRolePlayer(Player* bot, ClassRoleAssignment const& assignment)
{
    ObjectGuid const guid = GetClassRolePlayerGuid(assignment);
    if (guid.IsEmpty())
        return nullptr;

    Player* player = ObjectAccessor::GetPlayer(*bot, guid);
    return player && player->IsAlive() ? player : nullptr;
}

ObjectGuid GetClassRolePlayerGuid(ClassRoleAssignment const& assignment)
{
    return assignment.choice ? assignment.choice->guid : ObjectGuid::Empty;
}

bool IsClassRolePlayer(Player* bot, ClassRoleAssignment const& assignment)
{
    ObjectGuid const guid = GetClassRolePlayerGuid(assignment);
    return !guid.IsEmpty() && guid == bot->GetGUID();
}

// Instance Object Lists

GuidVector const& GetInstanceObjectList(
    InstanceObjectList& list, uint32 intervalMs, Player* bot, GuidVector (*search)(Player*))
{
    uint32 const now = getMSTime();
    if (!list.refreshedAt || getMSTimeDiff(*list.refreshedAt, now) >= intervalMs)
    {
        list.guids = search(bot);
        list.refreshedAt = now;
    }

    return list.guids;
}

void ResetInstanceObjectList(InstanceObjectList& list)
{
    list.guids.clear();
    list.refreshedAt.reset();
}

namespace
{

class CreatureEntriesAroundCheck
{
public:
    CreatureEntriesAroundCheck(
        Position const& center, float radius, std::vector<uint32> const& entries, bool includeDead)
        : _center(center), _radius(radius), _entries(entries), _includeDead(includeDead) {}

    bool operator()(Creature* creature) const
    {
        return std::find(_entries.begin(), _entries.end(), creature->GetEntry()) !=
            _entries.end() && (_includeDead || creature->IsAlive()) &&
            creature->GetExactDist2d(_center) <= _radius;
    }

private:
    Position const& _center;
    float const _radius;
    std::vector<uint32> const& _entries;
    bool const _includeDead;
};

class GameObjectEntriesAroundCheck
{
public:
    GameObjectEntriesAroundCheck(
        Position const& center, float radius, std::vector<uint32> const& entries)
        : _center(center), _radius(radius), _entries(entries) {}

    bool operator()(GameObject* gameObject) const
    {
        return std::find(_entries.begin(), _entries.end(), gameObject->GetEntry()) !=
            _entries.end() && gameObject->GetExactDist2d(_center) <= _radius;
    }

private:
    Position const& _center;
    float const _radius;
    std::vector<uint32> const& _entries;
};

} // end anonymous namespace (Instance Object Lists)

GuidVector FindCreatureGuidsAround(
    Player* bot, Position const& center, float radius, std::vector<uint32> const& entries,
    bool includeDead)
{
    std::list<Creature*> creatures;
    CreatureEntriesAroundCheck check(center, radius, entries, includeDead);
    Acore::CreatureListSearcher<CreatureEntriesAroundCheck> searcher(bot, creatures, check);
    Cell::VisitObjects(
        center.GetPositionX(), center.GetPositionY(), bot->GetMap(), searcher, radius);

    GuidVector guids;
    guids.reserve(creatures.size());
    for (Creature* creature : creatures)
        guids.push_back(creature->GetGUID());

    return guids;
}

GuidVector FindGameObjectGuidsAround(
    Player* bot, Position const& center, float radius, std::vector<uint32> const& entries)
{
    std::list<GameObject*> gameObjects;
    GameObjectEntriesAroundCheck check(center, radius, entries);
    Acore::GameObjectListSearcher<GameObjectEntriesAroundCheck> searcher(bot, gameObjects, check);
    Cell::VisitObjects(
        center.GetPositionX(), center.GetPositionY(), bot->GetMap(), searcher, radius);

    GuidVector guids;
    guids.reserve(gameObjects.size());
    for (GameObject* gameObject : gameObjects)
        guids.push_back(gameObject->GetGUID());

    return guids;
}

// Raid Target Icons (RTI)

bool MarkTargetWithIcon(Player* bot, Unit* target, uint8 iconId)
{
    if (!target)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    ObjectGuid currentGuid = group->GetTargetIcon(iconId);
    if (currentGuid != target->GetGUID())
    {
        group->SetTargetIcon(iconId, bot->GetGUID(), target->GetGUID());
        return true;
    }

    return false;
}

bool MarkTargetWithSkull(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::skullIndex);
}

bool MarkTargetWithSquare(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::squareIndex);
}

bool MarkTargetWithStar(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::starIndex);
}

bool MarkTargetWithCircle(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::circleIndex);
}

bool MarkTargetWithDiamond(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::diamondIndex);
}

bool MarkTargetWithTriangle(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::triangleIndex);
}

bool MarkTargetWithCross(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::crossIndex);
}

bool MarkTargetWithMoon(Player* bot, Unit* target)
{
    return MarkTargetWithIcon(bot, target, RtiTargetValue::moonIndex);
}

void SetRtiTarget(PlayerbotAI* botAI, std::string const& rtiName)
{
    Value<std::string>* rtiValue =
        botAI->GetAiObjectContext()->GetValue<std::string>("rti");

    if (rtiValue->Get() != rtiName)
        rtiValue->Set(rtiName);
}

bool ClearTargetIcon(Player* bot, uint8 iconId)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    ObjectGuid currentGuid = group->GetTargetIcon(iconId);
    if (currentGuid != ObjectGuid::Empty)
    {
        group->SetTargetIcon(iconId, bot->GetGUID(), ObjectGuid::Empty);
        return true;
    }

    return false;
}

bool ClearStrategyTargetIcon(Player* bot, uint8 iconId, std::initializer_list<uint32> entries)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    uint32 const entry = group->GetTargetIcon(iconId).GetEntry();
    if (std::find(entries.begin(), entries.end(), entry) == entries.end())
        return false;

    return ClearTargetIcon(bot, iconId);
}

// Movement

bool CanTakeStepTowards(
    Player* bot, float destinationX, float destinationY, float moveDist,
    float& stepX, float& stepY, float& stepZ)
{
    constexpr float minMoveDistance = 0.5f;

    float const distance = bot->GetExactDist2d(destinationX, destinationY);
    if (distance < minMoveDistance)
        return false;

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();

    float const ratio = std::min(moveDist, distance) / distance;
    float candidateX = botX + (destinationX - botX) * ratio;
    float candidateY = botY + (destinationY - botY) * ratio;
    float candidateZ = bot->GetMapWaterOrGroundLevel(candidateX, candidateY, botZ);

    if (candidateZ <= INVALID_HEIGHT)
        candidateZ = botZ;

    // The ninth parameter of CanReachPositionAndGetValidCoords(), failOnSlopes, returns false for a
    // non-walkable slope, but in my experience, walking downhill is always possible, and thus the
    // check needlessly rejects descents. This variable gets around that problem.
    bool const failOnSlopes = candidateZ > botZ;

    // This helper will return false on collision rather than clamping to the contact point so that
    // the caller can try a different path. Clamping is useless for avoidance since the bot will die
    // just the same if it is in the middle of a hazard vs. halfway out and stuck returning true.
    float const requestedX = candidateX;
    float const requestedY = candidateY;

    if (!bot->GetMap()->CanReachPositionAndGetValidCoords(
            bot, botX, botY, botZ, candidateX, candidateY, candidateZ, true, failOnSlopes))
    {
        return false;
    }

    constexpr float truncationTolerance = 1.0f;
    if (std::hypot(candidateX - requestedX, candidateY - requestedY) > truncationTolerance)
        return false;

    stepX = candidateX;
    stepY = candidateY;
    stepZ = candidateZ;
    return true;
}

bool GetStepToPosition(
    Player* bot, Position const& position, float arrivalDist, Unit* facing, float& stepX,
    float& stepY, bool& backwards)
{
    float const distToPosition = bot->GetExactDist2d(position);
    if (distToPosition <= arrivalDist)
        return false;

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const toPosX = position.GetPositionX() - botX;
    float const toPosY = position.GetPositionY() - botY;

    // "facing" is optional and is for tanks. Pass the mob being tanked to allow the step to be
    // walked backwards when (1) the bot has aggro on the mob it is tanking, (2) the bot is in
    // melee range of the mob, and (3) the destination is on the opposite side of the bot from the
    // mob. Generally, the entire movement would be gated on (1) and (2) anyway, but there are some
    // exceptions and thus the checks are made again here. Pass nullptr for a plain forward step.
    backwards = false;
    if (facing && facing->GetVictim() == bot && bot->IsWithinMeleeRange(facing))
    {
        float const toFacingX = facing->GetPositionX() - botX;
        float const toFacingY = facing->GetPositionY() - botY;
        backwards = (toPosX * toFacingX + toPosY * toFacingY) < 0.0f;
    }

    // Default time between AI ticks is 100ms, and base run speed for players is 7 yd/s forwards and
    // 4.5 yd/s backwards (i.e., 0.7/0.45 per tick). There is not really benefit to having the step
    // be farther than the distance that can be covered in a single tick. But this uses 5x tick
    // length to account for possible speed boosts, latency, and longer configured AI ticks.
    constexpr float backwardDistancePerStep = 2.25f;
    constexpr float forwardDistancePerStep = 3.5f;
    float const maxMoveDist = backwards ? backwardDistancePerStep : forwardDistancePerStep;
    float const ratio = std::min(maxMoveDist, distToPosition) / distToPosition;

    stepX = botX + toPosX * ratio;
    stepY = botY + toPosY * ratio;

    return true;
}

bool GetPathStepTowardPoint(
    Player* bot, Position const& destination, float stopDistance, float stepDistance,
    float& stepX, float& stepY)
{
    if (bot->GetExactDist(destination) < stopDistance)
        return false;

    // Steps end a little inside stopDistance. If a step ended exactly on it, float rounding would
    // decide a caller's arrival test at the same distance, and a bot that failed it would be stuck
    // due to having not arrived but having no step left to take it closer.
    constexpr float stopMargin = 0.1f;
    float const aimDistance = std::max(0.0f, stopDistance - stopMargin);

    PathGenerator path(bot);
    path.CalculatePath(
        destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ());
    if (!(path.GetPathType() & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT)))
        return false;

    Movement::PointsArray const& points = path.GetPath();
    if (points.size() < 2)
        return false;

    G3D::Vector3 const targetPos(
        destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ());

    float remaining = stepDistance;
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        G3D::Vector3 const& from = points[i - 1];
        G3D::Vector3 const& to = points[i];

        float const segment = (to - from).length();
        if (segment <= 0.0f)
            continue;

        float const toDist = (to - targetPos).length();
        float ratio = 1.0f;

        if (toDist < aimDistance)
        {
            float const fromDist = (from - targetPos).length();
            if (fromDist <= aimDistance)
                break;

            float const a = segment * segment;
            float const b = (from - targetPos).dot(to - from);
            float const c = fromDist * fromDist - aimDistance * aimDistance;
            ratio = (-b - std::sqrt(std::max(0.0f, b * b - a * c))) / a;
        }

        if (segment * ratio >= remaining)
            ratio = remaining / segment;

        remaining -= segment * ratio;

        G3D::Vector3 const step = from + (to - from) * ratio;
        stepX = step.x;
        stepY = step.y;

        if (remaining <= 0.0f || ratio < 1.0f)
            return true;
    }

    return remaining < stepDistance;
}

bool GetPathStepTowardUnit(
    Player* bot, Unit* target, float stopDistance, float stepDistance, float& stepX, float& stepY)
{
    if (!target)
        return false;

    return GetPathStepTowardPoint(
        bot, target->GetPosition(), stopDistance, stepDistance, stepX, stepY);
}

Position ValidateFloorPoint(Player* bot, Position const& point)
{
    float x = point.GetPositionX();
    float y = point.GetPositionY();

    float z = bot->GetMapWaterOrGroundLevel(x, y, point.GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = point.GetPositionZ();

    bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                   bot->GetPositionZ(), x, y, z, false);

    return Position(x, y, z);
}

Position ValidateStaticFloorPoint(Player* bot, Position const& point)
{
    float x = point.GetPositionX();
    float y = point.GetPositionY();

    float z = bot->GetMapWaterOrGroundLevel(x, y, point.GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = point.GetPositionZ();

    // the navmesh raycast and path type filter CheckCollisionAndGetValidCoords runs first, so an off-mesh
    // point still lands back on the floor
    PathGenerator path(bot);
    path.SetUseRaycast(true);
    if (path.CalculatePath(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z, false) &&
        !(path.GetPathType() & ~(PATHFIND_NORMAL | PATHFIND_SHORTCUT | PATHFIND_INCOMPLETE | PATHFIND_FARFROMPOLY_END)))
    {
        G3D::Vector3 const& end = path.GetPath().back();
        x = end.x;
        y = end.y;

        float const ground = bot->GetMapWaterOrGroundLevel(x, y, end.z);
        z = ground > INVALID_HEIGHT ? ground : end.z;
    }

    return Position(x, y, z);
}

bool SegmentCrossesCircle(Position const& from, Position const& to, HazardCircle const& circle)
{
    float const ax = from.GetPositionX();
    float const ay = from.GetPositionY();
    float const dx = to.GetPositionX() - ax;
    float const dy = to.GetPositionY() - ay;
    float const cx = circle.first.GetPositionX() - ax;
    float const cy = circle.first.GetPositionY() - ay;

    float const lengthSq = dx * dx + dy * dy;
    float t = 0.0f;
    if (lengthSq > 0.0f)
        t = std::clamp((cx * dx + cy * dy) / lengthSq, 0.0f, 1.0f);

    float const px = t * dx - cx;
    float const py = t * dy - cy;
    return px * px + py * py < circle.second * circle.second;
}

Position FindNearestPositionClearOfHazards(Player* bot, std::vector<HazardCircle> const& hazards, float maxRadius,
                                           float distanceStep, float angleStep, Position const* preferNear,
                                           std::function<bool(float, float)> const& accept, HazardSweepCache* cache)
{
    if (hazards.empty() || distanceStep <= 0.0f || angleStep <= 0.0f)
        return Position();

    // a cache filled from another spot or for another grid shape describes other points
    if (cache && (cache->distanceStep != distanceStep || cache->angleStep != angleStep ||
                  cache->originX != bot->GetPositionX() || cache->originY != bot->GetPositionY() ||
                  cache->originZ != bot->GetPositionZ()))
    {
        cache->tested.clear();
        cache->distanceStep = distanceStep;
        cache->angleStep = angleStep;
        cache->originX = bot->GetPositionX();
        cache->originY = bot->GetPositionY();
        cache->originZ = bot->GetPositionZ();
    }

    auto const clearOf = [&hazards](float x, float y)
    {
        for (HazardCircle const& hazard : hazards)
            if (hazard.first.GetExactDist2d(x, y) < hazard.second)
                return false;

        return true;
    };

    // Rings outward, so the first hit is the shortest walk. The path isn't checked: crossing a hazard to
    // get out of one still beats standing in it.
    uint32 const ringCount = static_cast<uint32>(std::max(maxRadius, 0.0f) / distanceStep);
    uint32 const angleCount = static_cast<uint32>(std::ceil(2.0f * static_cast<float>(M_PI) / angleStep));
    for (uint32 ringIndex = 0; ringIndex < ringCount; ++ringIndex)
    {
        float const distance = distanceStep * static_cast<float>(ringIndex + 1);
        Position best;
        float bestScore = 0.0f;
        bool found = false;

        for (uint32 angleIndex = 0; angleIndex < angleCount; ++angleIndex)
        {
            float const angle = angleStep * static_cast<float>(angleIndex);
            float x = bot->GetPositionX() + distance * std::cos(angle);
            float y = bot->GetPositionY() + distance * std::sin(angle);
            float z = bot->GetPositionZ();

            if (!clearOf(x, y))
                continue;

            // ring and angle name the point, the grid is the same for every call of a chain
            uint32 const key = (ringIndex << 16) | angleIndex;

            bool passable = false;
            bool remembered = false;
            if (cache)
            {
                auto const answer = cache->tested.find(key);
                if (answer != cache->tested.end())
                {
                    passable = answer->second.first;
                    x = answer->second.second.GetPositionX();
                    y = answer->second.second.GetPositionY();
                    z = answer->second.second.GetPositionZ();
                    remembered = true;
                }
            }

            if (!remembered)
            {
                passable = bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(),
                                                                         bot->GetPositionY(),
                                                                         bot->GetPositionZ(), x, y, z);
                if (cache)
                    cache->tested[key] = {passable, Position(x, y, z, 0.0f)};
            }

            if (!passable)
                continue;

            // the collision check can pull the spot back short of the hazard it was clearing
            if (!clearOf(x, y))
                continue;

            if (accept && !accept(x, y))
                continue;

            if (!preferNear)
                return Position(x, y, z, 0.0f);

            float const score = preferNear->GetExactDist2d(x, y);
            if (!found || score < bestScore)
            {
                best = Position(x, y, z, 0.0f);
                bestScore = score;
                found = true;
            }
        }

        // per ring, so preferNear never trades the bot into a longer walk
        if (found)
            return best;
    }

    return Position();
}

Position FindNearestPositionClearOfHazards(Player* bot, std::vector<Position> const& hazards, float clearRadius,
                                           float maxRadius, float distanceStep, float angleStep,
                                           HazardSweepCache* cache)
{
    std::vector<HazardCircle> circles;
    circles.reserve(hazards.size());
    for (Position const& hazard : hazards)
        circles.emplace_back(hazard, clearRadius);

    return FindNearestPositionClearOfHazards(bot, circles, maxRadius, distanceStep, angleStep, nullptr, {}, cache);
}

Position FindNearestPositionClearOfHazards(Player* bot, std::vector<Position> const& hazards, float clearRadius,
                                           float maxRadius, HazardSweepCache* cache)
{
    return FindNearestPositionClearOfHazards(bot, hazards, clearRadius, maxRadius, 2.0f,
                                             static_cast<float>(M_PI) / 8.0f, cache);
}

Position FindNearestPositionClearOfHazards(Player* bot, std::vector<HazardCircle> const& hazards, float maxRadius,
                                           HazardSweepCache* cache)
{
    return FindNearestPositionClearOfHazards(bot, hazards, maxRadius, 2.0f, static_cast<float>(M_PI) / 8.0f, nullptr,
                                             {}, cache);
}

Position GetPositionOutsideFrontalCone(Player* bot, Unit* source, float coneAngle, float margin)
{
    float const distance = std::max(5.0f, source->GetExactDist2d(bot));
    float const facing = source->GetOrientation();

    // the bot's bearing off the source's facing, in (-pi, pi]
    float diff = Position::NormalizeOrientation(source->GetAngle(bot) - facing);
    if (diff > M_PI)
        diff -= 2.0f * static_cast<float>(M_PI);

    // just past the cone edge on the side the bot already stands
    float const edge = coneAngle / 2.0f + margin;
    float const targetAngle = Position::NormalizeOrientation(facing + (diff >= 0.0f ? edge : -edge));

    float const x = source->GetPositionX() + std::cos(targetAngle) * distance;
    float const y = source->GetPositionY() + std::sin(targetAngle) * distance;
    return Position(x, y, bot->GetPositionZ(), 0.0f);
}

bool IsBotInFrontalCone(Player* bot, Unit* source, float coneAngle, float range)
{
    return bot && source && source->GetExactDist2d(bot) <= range && source->HasInArc(coneAngle, bot);
}

// Keep in step with CombatFormationMoveAction::GetTurnDistance, or the raid guards watch spots no bot walks to.
float GetSetBehindRadius(Player* bot, Unit* target)
{
    float const meleeRange = bot->GetMeleeRange(target);
    float radius = bot->GetExactDist2d(target);
    if (bot->isMoving())
    {
        LastMovement const& last =
            GET_PLAYERBOT_AI(bot)->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
        float const endRadius = target->GetExactDist2d(last.lastMoveShort);
        if (endRadius <= meleeRange)
            radius = std::max(radius, endRadius);
    }

    return std::max(radius, meleeRange / 2.0f);
}

// Spell Range

float GetStandardSpellRange(PlayerbotAI* botAI)
{
    return botAI->GetRange("spell") + CONTACT_DISTANCE;
}

// The test OutOfRangeTrigger::IsActive runs for "enemy out of spell range".
bool IsWithinStandardSpellRange(Player* bot, Unit* target, float standardSpellRange)
{
    return target && bot->IsWithinCombatRange(target, standardSpellRange);
}

bool IsWithinStandardSpellRange(PlayerbotAI* botAI, Unit* target)
{
    return IsWithinStandardSpellRange(botAI->GetBot(), target, GetStandardSpellRange(botAI));
}

// Classifies the spell the way PlayerbotAI::CastSpell aims it and Spell::CheckRange measures it.
SpellReach GetSpellReach(Unit* caster, uint32 spellId)
{
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo || !spellInfo->RangeEntry)
        return {};

    auto const getSelfReach = [&]()
    {
        float radius = 0.0f;
        for (SpellEffectInfo const& effect : spellInfo->Effects)
            radius = std::max(radius, effect.CalcRadius(caster));

        return SpellReach{ SpellReachType::Self, radius, radius };
    };

    // Range entry 1 is "Self Only", which CheckRange passes without measuring.
    SpellRangeEntry const* rangeEntry = spellInfo->RangeEntry;
    if (rangeEntry->ID == 1)
        return getSelfReach();

    float const hostileRange = spellInfo->GetMaxRange(false, caster);
    float const friendlyRange = rangeEntry->RangeMax[0] == rangeEntry->RangeMax[1] ?
        hostileRange : spellInfo->GetMaxRange(true, caster);

    // With no target unit, CheckRange takes the friendly range.
    if (spellInfo->Targets & TARGET_FLAG_DEST_LOCATION)
        return { SpellReachType::Point, friendlyRange, friendlyRange };

    // CastSpell aims these at the caster's own position.
    if (spellInfo->Targets & TARGET_FLAG_SOURCE_LOCATION)
        return getSelfReach();

    SpellReachType const type =
        rangeEntry->Flags & SPELL_RANGE_MELEE ? SpellReachType::Melee : SpellReachType::Target;
    return { type, hostileRange, friendlyRange };
}

bool IsInSpellReach(Unit* caster, Unit* target, SpellReach const& reach)
{
    if (!target)
        return false;

    float const range = reach.hostileRange == reach.friendlyRange || caster->IsHostileTo(target) ?
        reach.hostileRange : reach.friendlyRange;

    switch (reach.type)
    {
        case SpellReachType::Self:
        {
            // An area search adds a creature victim's combat reach for a player-controlled caster.
            float const victimReach =
                target->IsControlledByPlayer() ? 0.0f : target->GetCombatReach();
            return caster->GetExactDist(target) <= range + victimReach;
        }
        case SpellReachType::Point:
            return caster->GetExactDist(target) < range + caster->GetCombatReach();
        case SpellReachType::Melee:
            return caster->IsWithinMeleeRange(target, std::max(range - 2 * MIN_MELEE_REACH, 0.0f));
        case SpellReachType::Target:
            return caster->IsWithinCombatRange(target, range);
        default:
            return false;
    }
}

bool IsInSpellReach(Unit* caster, Unit* target, uint32 spellId)
{
    return IsInSpellReach(caster, target, GetSpellReach(caster, spellId));
}

// Player Getters

Player* GetGroupMainTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    ObjectGuid const mainTankGuid = PlayerbotAI::GetMainTankGuid(group);
    if (mainTankGuid.IsEmpty())
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->GetGUID() == mainTankGuid)
            return member;
    }

    return nullptr;
}

Player* GetGroupAssistTank(Player* bot, uint8 index)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    ObjectGuid const mainTankGuid = PlayerbotAI::GetMainTankGuid(group);
    if (mainTankGuid.IsEmpty())
        return nullptr;

    uint8 assistantCount = 0;
    std::vector<Player*> nonAssistantTanks;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !PlayerbotAI::IsTank(member) ||
            member->GetGUID() == mainTankGuid)
        {
            continue;
        }

        if (group->IsAssistant(member->GetGUID()))
        {
            if (assistantCount == index)
                return member;

            assistantCount++;
        }
        else
        {
            nonAssistantTanks.push_back(member);
        }
    }

    uint8 nonAssistantIndex = index - assistantCount;
    if (nonAssistantIndex < nonAssistantTanks.size())
        return nonAssistantTanks[nonAssistantIndex];

    return nullptr;
}

Player* GetNearestPlayerInRadius(Player* bot, float radius)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* nearestPlayer = nullptr;
    float nearestDistance = radius;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member == bot)
            continue;

        float distance = bot->GetExactDist2d(member);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestPlayer = member;
        }
    }

    return nearestPlayer;
}

bool IsDownOrFeigning(Unit const* unit)
{
    if (!unit || !unit->IsAlive())
        return true;

    return unit->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || unit->getStandState() == UNIT_STAND_STATE_DEAD;
}

// Action Class Checks for Multipliers

bool IsDpsCooldownAction(Player* bot, Action* action)
{
    uint8 const botClass = bot->getClass();
    if (botClass == CLASS_SHAMAN && // Before dps gate to capture Resto
        (dynamic_cast<CastBloodlustAction*>(action) || dynamic_cast<CastHeroismAction*>(action)))
    {
        return true;
    }

    if (botClass == CLASS_DEATH_KNIGHT && dynamic_cast<CastHysteriaAction*>(action)) // Same for Blood tanks
        return true;

    if (!PlayerbotAI::IsDps(bot))
        return false;

    if (dynamic_cast<UseTrinketAction*>(action) || dynamic_cast<UseOffensivePotion*>(action))
        return true;

    bool isClassCooldown = false;
    switch (botClass)
    {
        case CLASS_DEATH_KNIGHT:
        {
            isClassCooldown = dynamic_cast<CastSummonGargoyleAction*>(action) ||
                dynamic_cast<CastDeathchillAction*>(action) ||
                dynamic_cast<CastEmpowerRuneWeaponAction*>(action) ||
                dynamic_cast<CastArmyOfTheDeadAction*>(action);
            break;
        }
        case CLASS_DRUID:
        {
            isClassCooldown = dynamic_cast<CastStarfallAction*>(action) ||
                dynamic_cast<CastForceOfNatureAction*>(action) ||
                dynamic_cast<CastBerserkAction*>(action);
            break;
        }
        case CLASS_HUNTER:
        {
            isClassCooldown = dynamic_cast<CastKillCommandAction*>(action) ||
                dynamic_cast<CastRapidFireAction*>(action) ||
                dynamic_cast<CastReadinessAction*>(action) ||
                dynamic_cast<CastBestialWrathAction*>(action);
            break;
        }
        case CLASS_MAGE:
        {
            isClassCooldown = dynamic_cast<CastArcanePowerAction*>(action) ||
                dynamic_cast<CastCombustionAction*>(action) ||
                dynamic_cast<CastIcyVeinsAction*>(action) ||
                dynamic_cast<CastMirrorImageAction*>(action) ||
                dynamic_cast<CastColdSnapAction*>(action) ||
                dynamic_cast<CastPresenceOfMindAction*>(action);
            break;
        }
        case CLASS_SHAMAN:
        {
            isClassCooldown = dynamic_cast<CastElementalMasteryAction*>(action) ||
                dynamic_cast<CastFeralSpiritAction*>(action) ||
                dynamic_cast<CastFireElementalTotemAction*>(action) ||
                dynamic_cast<CastFireElementalTotemMeleeAction*>(action);
            break;
        }
        case CLASS_PALADIN:
        {
            isClassCooldown = dynamic_cast<CastAvengingWrathAction*>(action);
            break;
        }
        case CLASS_ROGUE:
        {
            isClassCooldown = dynamic_cast<CastKillingSpreeAction*>(action) ||
                dynamic_cast<CastBladeFlurryAction*>(action) ||
                dynamic_cast<CastAdrenalineRushAction*>(action) ||
                dynamic_cast<CastColdBloodAction*>(action);
            break;
        }
        case CLASS_WARLOCK:
        {
            isClassCooldown = dynamic_cast<CastMetamorphosisAction*>(action);
            break;
        }
        case CLASS_WARRIOR:
        {
            isClassCooldown = dynamic_cast<CastDeathWishAction*>(action) ||
                dynamic_cast<CastBladestormAction*>(action) ||
                dynamic_cast<CastRecklessnessAction*>(action);
            break;
        }
        default:
            break; // Priest =(
    }

    return isClassCooldown || dynamic_cast<CastArcaneTorrentAction*>(action) ||
        dynamic_cast<CastBloodFuryAction*>(action) || dynamic_cast<CastBerserkingAction*>(action);
}

bool TankHasHeldBoss(Player* bot, Unit* boss, BurstHoldState& state, uint32 dwellMs)
{
    if (!bot || !boss)
    {
        state.Reset();
        return false;
    }

    Group* group = bot->GetGroup();
    if (!group)
    {
        state.Reset();
        return false;
    }

    Unit* victim = boss->GetVictim();
    Player* holder = victim ? victim->ToPlayer() : nullptr;
    if (!holder || holder->GetGroup() != group || !PlayerbotAI::IsTank(holder))
    {
        state.Reset();
        return false;
    }

    uint32 now = getMSTime();
    if (state.boss != boss->GetGUID() || !state.sinceMs)
    {
        state.boss = boss->GetGUID();
        state.sinceMs = now;
    }

    return getMSTimeDiff(state.sinceMs, now) >= dwellMs;
}

bool IsBossCreature(Unit* unit)
{
    Creature* creature = unit ? unit->ToCreature() : nullptr;
    return creature && (creature->IsDungeonBoss() || creature->isWorldBoss());
}

bool NoTankCanHoldBoss(Unit const* boss)
{
    constexpr uint32 NPC_YOGG_SARON = 33288;
    constexpr uint32 NPC_VX_001 = 33651;
    constexpr uint32 NPC_BRAIN_OF_YOGG_SARON = 33890;
    static std::unordered_set<uint32> const factionChampions = {
        34441, 34444, 34445, 34447, 34448, 34449, 34450, 34451, 34453, 34454, 34455, 34456, 34458, 34459,
        34460, 34461, 34463, 34465, 34466, 34467, 34468, 34469, 34470, 34471, 34472, 34473, 34474, 34475,
    };

    if (!boss)
        return false;

    uint32 const entry = boss->GetEntry();
    return boss->GetVehicle() || entry == NPC_YOGG_SARON || entry == NPC_VX_001 ||
        entry == NPC_BRAIN_OF_YOGG_SARON || factionChampions.count(entry);
}

Unit* GetBurstTarget(PlayerbotAI* botAI, bool buffsOthers)
{
    Player* bot = botAI->GetBot();
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    Group* group = bot->GetGroup();
    if (!buffsOthers || !group || IsBossCreature(target))
        return target;

    Player* mainTank = ObjectAccessor::GetPlayer(*bot, PlayerbotAI::GetMainTankGuid(group));
    return mainTank ? mainTank->GetVictim() : target;
}

void TrackTankHold(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    BurstHoldState& state = botAI->GetAiObjectContext()->GetValue<BurstHoldState>("boss tank hold")->RefGet();
    if (!bot->IsInCombat() || !bot->GetGroup())
    {
        state.Reset();
        return;
    }

    bool const buffsOthers = bot->IsClass(CLASS_SHAMAN) || bot->IsClass(CLASS_DEATH_KNIGHT);
    Unit* boss = GetBurstTarget(botAI, buffsOthers);
    // On an add, the last boss stays tracked, or its wait starts over when the bot comes back to it.
    if (!IsBossCreature(boss))
        boss = ObjectAccessor::GetCreature(*bot, state.boss);

    TankHasHeldBoss(bot, boss, state, 0);
}

bool TankHoldReleasesBurst(PlayerbotAI* botAI, Unit* target, bool isLust, bool buffsOthers)
{
    Player* bot = botAI->GetBot();
    if (!IsBossCreature(target) || !bot->GetGroup() || NoTankCanHoldBoss(target))
        return true;

    BurstHoldState const& state =
        botAI->GetAiObjectContext()->GetValue<BurstHoldState>("boss tank hold")->RefGet();
    bool const held = state.boss == target->GetGUID() && state.sinceMs &&
                      GetMSTimeDiffToNow(state.sinceMs) >= (isLust ? LUST_TANK_HOLD_MS : BURST_TANK_HOLD_MS);
    return held || (!buffsOthers && PlayerbotAI::IsMainTank(bot));
}

bool IsBlinkOrDisengage(Player* bot, Action* action)
{
    uint8 const botClass = bot->getClass();
    return (botClass == CLASS_MAGE && dynamic_cast<CastBlinkBackAction*>(action)) ||
        (botClass == CLASS_HUNTER && dynamic_cast<CastDisengageAction*>(action));
}

bool IsKillingSpree(Player* bot, Action* action)
{
    return bot->getClass() == CLASS_ROGUE && dynamic_cast<CastKillingSpreeAction*>(action);
}

bool IsTauntAction(Player* bot, Action* action)
{
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
        {
            return dynamic_cast<CastDarkCommandAction*>(action) ||
                dynamic_cast<CastDeathGripAction*>(action);
        }
        case CLASS_DRUID:
        {
            return dynamic_cast<CastGrowlAction*>(action) ||
                dynamic_cast<CastChallengingRoarAction*>(action);
        }
        case CLASS_PALADIN:
        {
            return dynamic_cast<CastHandOfReckoningAction*>(action) ||
                dynamic_cast<CastRighteousDefenseAction*>(action);
        }
        case CLASS_WARRIOR:
        {
            return dynamic_cast<CastTauntAction*>(action) ||
                dynamic_cast<CastChallengingShoutAction*>(action) ||
                dynamic_cast<CastMockingBlowAction*>(action);
        }
        default:
            return false;
    }
}

bool IsAoeThreatAction(Player* bot, Action* action)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
        {
            return dynamic_cast<CastDeathAndDecayAction*>(action) ||
                dynamic_cast<CastPestilenceAction*>(action) ||
                dynamic_cast<CastBloodBoilAction*>(action) ||
                dynamic_cast<CastHeartStrikeAction*>(action);
        }
        case CLASS_DRUID:
        {
            return dynamic_cast<CastSwipeBearAction*>(action) ||
                dynamic_cast<CastMaulAction*>(action) || // Hits multiple targets with the Glyph
                dynamic_cast<CastDemoralizingRoarAction*>(action) ||
                dynamic_cast<CastBerserkAction*>(action); // Causes Mangle (Bear) to chain
        }
        case CLASS_PALADIN:
        {
            return dynamic_cast<CastAvengersShieldAction*>(action) ||
                dynamic_cast<CastConsecrationAction*>(action) ||
                dynamic_cast<CastHammerOfTheRighteousAction*>(action);
        }
        case CLASS_WARRIOR:
        {
            return dynamic_cast<CastThunderClapAction*>(action) ||
                dynamic_cast<CastShockwaveAction*>(action) ||
                dynamic_cast<CastCleaveAction*>(action) ||
                dynamic_cast<CastDemoralizingShoutAction*>(action) ||
                dynamic_cast<CastDemoralizingShoutWithoutLifeTimeCheckAction*>(action);
        }
        default:
            return false;
    }
}

bool IsDpsHoldCandidate(Player* bot, Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return false;

    return PlayerbotAI::IsTank(bot) || !dynamic_cast<CastHealingSpellAction*>(action);
}

float GetDpsHoldValue(Player* bot, Action* action)
{
    if (bot->getClass() == CLASS_SHAMAN && dynamic_cast<CastTotemAction*>(action) &&
        !dynamic_cast<CastTremorTotemAction*>(action))
        return 0.0f;

    bool const castOnRaidSpell = dynamic_cast<CastBuffSpellAction*>(action) ||
        dynamic_cast<CastCureSpellAction*>(action) ||
        dynamic_cast<CurePartyMemberAction*>(action) ||
        dynamic_cast<ResurrectPartyMemberAction*>(action) ||
        dynamic_cast<CastProtectSpellAction*>(action);

    return castOnRaidSpell ? 1.0f : 0.0f;
}

// Stopping Attacks and Offensive Channels

namespace
{

// Blizzard, Hurricane, Rain of Fire, and Volley have no unit target. TARGET_DEST_DYNOBJ_ENEMY
// excludes friendly channeled AoEs.
bool IsGroundChannelOnEnemies(Spell const* channel)
{
    return channel && std::ranges::any_of(
        channel->GetSpellInfo()->Effects, [](SpellEffectInfo const& effect)
        { return effect.TargetA.GetTarget() == TARGET_DEST_DYNOBJ_ENEMY; });
}

bool IsAutoRepeatAimedAt(Player* bot, Unit* target)
{
    if (!target)
        return false;

    Spell* shot = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    return shot && shot->m_targets.GetUnitTargetGUID() == target->GetGUID();
}

// True if the channel is on this unit, or on the ground at enemies (which counts as on every
// enemy). Excludes a self-channel (e.g., Evocation).
bool IsChannelAimedAt(Player* bot, Unit* target)
{
    if (!target)
        return false;

    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && (channel->m_targets.GetUnitTargetGUID() == target->GetGUID() ||
        IsGroundChannelOnEnemies(channel));
}

// True if the channel is on a hostile unit, whichever one, or on the ground at enemies. Excludes a
// self-channel or channeled heal (Tranquility, Divine Hymn, Penance on an ally).
bool IsOffensiveChannel(Player* bot, Spell const* channel)
{
    if (!channel)
        return false;

    if (Unit* unitTarget = channel->m_targets.GetUnitTarget())
        return bot->IsHostileTo(unitTarget);

    return IsGroundChannelOnEnemies(channel);
}

} // end anonymous namespace (Stopping Attacks and Offensive Channels)

bool IsAttackingTarget(Player* bot, Unit* target)
{
    if (!target)
        return false;

    return bot->GetVictim() == target || IsAutoRepeatAimedAt(bot, target) ||
        IsChannelAimedAt(bot, target);
}

bool StopAttackingAndChanneling(Player* bot)
{
    bool isStopped = false;
    if (bot->GetVictim())
    {
        bot->AttackStop();
        isStopped = true;
    }

    if (bot->GetCurrentSpell(CURRENT_MELEE_SPELL))
    {
        // AttackStop returns early without a victim, which would leave a queued swing ability.
        bot->InterruptSpell(CURRENT_MELEE_SPELL);
        isStopped = true;
    }

    if (bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
    {
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
        isStopped = true;
    }

    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (channel && IsOffensiveChannel(bot, channel))
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        isStopped = true;
    }

    return isStopped;
}

bool StopAttackingTarget(Player* bot, Unit* target)
{
    if (!target)
        return false;

    bool isStopped = false;
    // Unlike StopAttackingAndChanneling, a queued swing ability is canceled only if the bot's swing
    // is on the target. Otherwise, it fires at the bot's actual victim, not the target.
    if (bot->GetVictim() == target)
    {
        bot->AttackStop();
        isStopped = true;
    }

    if (IsAutoRepeatAimedAt(bot, target))
    {
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
        isStopped = true;
    }

    if (IsChannelAimedAt(bot, target))
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        isStopped = true;
    }

    return isStopped;
}

void StandDown(PlayerbotAI* botAI)
{
    StopAttackingAndChanneling(botAI->GetBot());
    botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(nullptr);
}

bool SelectTarget(PlayerbotAI* botAI, Unit* target)
{
    if (!target)
        return false;

    auto* currentTarget = botAI->GetAiObjectContext()->GetValue<Unit*>("current target");
    Unit* oldTarget = currentTarget->Get();
    if (oldTarget == target && botAI->GetState() == BOT_STATE_COMBAT)
        return false;

    Player* bot = botAI->GetBot();
    if (!AttackersValue::IsValidTarget(target, bot))
        return false;

    if (oldTarget && oldTarget != target)
        StopAttackingTarget(bot, oldTarget);

    // The swing and the current target can differ if the target changed without calling Attack.
    if (bot->GetVictim() && bot->GetVictim() != target)
        bot->AttackStop();

    currentTarget->Set(target);
    bot->SetSelection(target->GetGUID());
    botAI->ChangeEngine(BOT_STATE_COMBAT);
    return true;
}

// Commanding Pets

bool IsControllableMinion(Unit* unit)
{
    Creature* creature = unit ? unit->ToCreature() : nullptr;
    return creature && creature->IsAlive() && creature->GetCharmInfo();
}

void CallBackPets(Player* bot)
{
    for (Unit* controlled : bot->m_Controlled)
    {
        Creature* pet = controlled->ToCreature();
        CharmInfo* charmInfo = pet ? pet->GetCharmInfo() : nullptr;
        if (!charmInfo || !pet->IsAlive())
            continue;

        pet->AttackStop();
        pet->CastStop();
        pet->ClearInPetCombat();
        pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
        if (Pet* playerPet = pet->ToPet())
            playerPet->ClearCastWhenWillAvailable();

        charmInfo->SetCommandState(COMMAND_FOLLOW);
        charmInfo->SetIsCommandAttack(false);
        charmInfo->SetIsAtStay(false);
        charmInfo->SetIsReturning(true);
        charmInfo->SetIsCommandFollow(true);
        charmInfo->SetIsFollowing(false);
        charmInfo->RemoveStayPosition();
        charmInfo->SetForcedSpell(0);
        charmInfo->SetForcedTargetGUID();
    }
}

bool CommandPetAttack(Creature* pet, Unit* target)
{
    if (!pet || !pet->IsAlive() || !target)
        return false;

    if (Unit* owner = pet->GetCharmerOrOwner(); owner && !owner->IsValidAttackTarget(target))
        return false;

    if (!pet->IsCharmed() && !pet->CanCreatureAttack(target))
        return false;

    CharmInfo* charmInfo = pet->GetCharmInfo();
    if (pet->GetVictim() == target && (!charmInfo || charmInfo->IsCommandAttack()))
        return false;

    pet->ClearUnitState(UNIT_STATE_FOLLOW);
    pet->AttackStop();
    if (charmInfo)
    {
        charmInfo->SetIsCommandAttack(true);
        charmInfo->SetIsAtStay(false);
        charmInfo->SetIsFollowing(false);
        charmInfo->SetIsCommandFollow(false);
        charmInfo->SetIsReturning(false);
    }

    if (pet->IsAIEnabled)
        pet->AI()->AttackStart(target);
    else
        pet->Attack(target, true);

    return true;
}

bool CommandPetAttack(PlayerbotAI* botAI, Unit* target)
{
    Guardian* pet = botAI->GetBot()->GetGuardianPet();
    if (!pet || pet->GetReactState() == REACT_PASSIVE)
        return false;

    return CommandPetAttack(pet, target);
}

void StopPet(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return;

    pet->AttackStop();
    pet->SetTarget(ObjectGuid::Empty);
    pet->GetCharmInfo()->SetIsCommandAttack(false);
}

bool HasControllableMinion(Player* bot)
{
    return std::any_of(bot->m_Controlled.begin(), bot->m_Controlled.end(), IsControllableMinion);
}

bool IsMinionStanceWrongForHold(Player* bot, bool isHeld)
{
    return std::any_of(
        bot->m_Controlled.begin(), bot->m_Controlled.end(),
        [isHeld](Unit* unit)
        {
            return IsControllableMinion(unit) &&
                unit->ToCreature()->HasReactState(REACT_PASSIVE) != isHeld;
        });
}

bool SetMinionStancesForHold(Player* bot, bool isHeld, std::vector<SavedMinionStance>& savedStances)
{
    if (!isHeld)
    {
        Pet* pet = bot->GetPet();
        CharmInfo* petCharmInfo = pet ? pet->GetCharmInfo() : nullptr;
        uint32 const petNumber = petCharmInfo ? petCharmInfo->GetPetNumber() : 0;

        bool restored = false;
        std::vector<SavedMinionStance> petsAway;
        for (SavedMinionStance const& saved : savedStances)
        {
            Creature* minion = nullptr;
            if (!saved.petNumber)
                minion = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, saved.guid);
            else if (saved.petNumber == petNumber)
                minion = pet;

            if (minion)
            {
                minion->SetReactState(saved.reactState);
                restored = true;
            }
            // A missing guardian has expired, and a new one starts with its default stance, so
            // its entry is dropped. A missing pet keeps its entry: it comes back passive when it
            // is revived or summoned again.
            else if (saved.petNumber)
                petsAway.push_back(saved);
        }

        savedStances = std::move(petsAway);
        return restored;
    }

    std::vector<Creature*> minionsToHold;
    for (Unit* unit : bot->m_Controlled)
    {
        if (IsControllableMinion(unit) && !unit->ToCreature()->HasReactState(REACT_PASSIVE))
            minionsToHold.push_back(unit->ToCreature());
    }

    if (minionsToHold.empty())
        return false;

    CallBackPets(bot);
    for (Creature* minion : minionsToHold)
    {
        uint32 const petNumber = minion->IsPet() ? minion->GetCharmInfo()->GetPetNumber() : 0;
        savedStances.push_back({ minion->GetGUID(), petNumber, minion->GetReactState() });
        minion->SetReactState(REACT_PASSIVE);
    }

    return true;
}

// Misdirection

namespace
{

constexpr uint32 SPELL_MISDIRECTION = 34477;
constexpr uint32 SPELL_MISDIRECTION_PROC = 35079;

} // end anonymous namespace (Misdirection)

bool IsMisdirectionActive(Player* bot)
{
    return bot->HasAura(SPELL_MISDIRECTION) || bot->HasAura(SPELL_MISDIRECTION_PROC);
}

bool CanUseMisdirection(Player* bot)
{
    return IsMisdirectionActive(bot) || !bot->GetSpellHistory()->HasCooldown(SPELL_MISDIRECTION);
}

bool MisdirectToTank(PlayerbotAI* botAI, Unit* enemy, Player* tank)
{
    if (!enemy || !tank)
        return false;

    Player* bot = botAI->GetBot();
    if (IsInSpellReach(bot, tank, SPELL_MISDIRECTION) &&
        botAI->CanCastSpell(SPELL_MISDIRECTION, tank))
    {
        return botAI->CastSpell(SPELL_MISDIRECTION, tank);
    }

    if (!IsMisdirectionActive(bot))
        return false;

    uint32 const steadyShot =
        botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "steady shot")->Get();
    return IsInSpellReach(bot, enemy, steadyShot) && botAI->CanCastSpell(steadyShot, enemy) &&
        botAI->CastSpell(steadyShot, enemy);
}

// Miscellaneous

bool IsMechanicTrackerBot(Player* bot, uint32 mapId)
{
    Group* group = bot->GetGroup();
    if (!group || bot->GetMapId() != mapId)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            !GET_PLAYERBOT_AI(member))
        {
            continue;
        }

        return member == bot;
    }

    return false;
}

// Grid search for dynamic objects for methods to avoid dynobj-based AoE hazards.
std::vector<Position> GetDynamicObjectPositions(Player* bot, float searchRadius, uint32 spellId)
{
    return GetDynamicObjectPositions(bot, searchRadius, {spellId});
}

std::vector<Position> GetDynamicObjectPositions(Player* bot, float searchRadius,
                                                std::initializer_list<uint32> spellIds)
{
    std::list<WorldObject*> objs;
    Acore::AllWorldObjectsInRange check(bot, searchRadius);
    Acore::WorldObjectListSearcher<Acore::AllWorldObjectsInRange> searcher(
        bot, objs, check, GRID_MAP_TYPE_MASK_DYNAMICOBJECT);
    Cell::VisitObjects(bot, searcher, searchRadius);

    std::vector<Position> dynObjs;
    for (WorldObject* obj : objs)
    {
        if (obj->GetTypeId() != TYPEID_DYNAMICOBJECT)
            continue;

        DynamicObject* dynObj = static_cast<DynamicObject*>(obj);
        if (std::find(spellIds.begin(), spellIds.end(), dynObj->GetSpellId()) != spellIds.end())
        {
            dynObjs.emplace_back(
                dynObj->GetPositionX(), dynObj->GetPositionY(), dynObj->GetPositionZ());
        }
    }

    return dynObjs;
}

uint32 GetSelfImmunitySpell(Player* bot)
{
    constexpr uint32 SPELL_ICE_BLOCK = 45438;
    constexpr uint32 SPELL_DIVINE_SHIELD = 642;
    constexpr uint32 SPELL_CLOAK_OF_SHADOWS = 31224;

    switch (bot->getClass())
    {
        case CLASS_MAGE:
            return SPELL_ICE_BLOCK;
        case CLASS_PALADIN:
            return SPELL_DIVINE_SHIELD;
        case CLASS_ROGUE:
            return SPELL_CLOAK_OF_SHADOWS;
        default:
            return 0;
    }
}

namespace
{
char const* ClassTauntSpell(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return "taunt";
        case CLASS_PALADIN:
            return "hand of reckoning";
        case CLASS_DEATH_KNIGHT:
            return "dark command";
        case CLASS_DRUID:
            return "growl";
        default:
            return nullptr;
    }
}

constexpr uint32 SPELL_CHALLENGING_SHOUT = 1161;
constexpr uint32 SPELL_CHALLENGING_ROAR = 5209;
}  // namespace

bool CastClassTaunt(PlayerbotAI* botAI, Unit* target)
{
    char const* taunt = ClassTauntSpell(botAI->GetBot());
    return target && taunt && botAI->CastSpell(taunt, target);
}

bool ClassTauntReady(PlayerbotAI* botAI)
{
    char const* taunt = ClassTauntSpell(botAI->GetBot());
    uint32 const spellId = taunt ? botAI->GetAiObjectContext()->GetValue<uint32>("spell id", taunt)->Get() : 0;
    return spellId && !botAI->GetBot()->GetSpellHistory()->HasCooldown(spellId);
}

char const* TankFormSpell(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return nullptr;

    ShapeshiftForm const form = bot->GetShapeshiftForm();
    if (bot->getClass() == CLASS_WARRIOR)
    {
        bool const due = form != FORM_DEFENSIVESTANCE && botAI->CanCastSpell("defensive stance", bot);
        return due ? "defensive stance" : nullptr;
    }

    if (bot->getClass() != CLASS_DRUID || form == FORM_BEAR || form == FORM_DIREBEAR)
        return nullptr;

    for (char const* spell : {"dire bear form", "bear form"})
        if (botAI->CanCastSpell(spell, bot))
            return spell;

    return nullptr;
}

uint32 ReadyAreaShout(Player* bot)
{
    uint32 const spellId = bot->getClass() == CLASS_WARRIOR ? SPELL_CHALLENGING_SHOUT
                           : bot->getClass() == CLASS_DRUID ? SPELL_CHALLENGING_ROAR
                                                            : 0;
    if (!spellId || !bot->HasSpell(spellId) || bot->GetSpellHistory()->HasCooldown(spellId))
        return 0;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info && info->CheckShapeshift(bot->GetShapeshiftForm()) == SPELL_CAST_OK &&
                   info->CalcPowerCost(bot, info->GetSchoolMask()) <= static_cast<int32>(bot->GetPower(POWER_RAGE))
               ? spellId
               : 0;
}

bool CastAreaShout(PlayerbotAI* botAI)
{
    // don't ask CanCastSpell here, players are immune to taunts so it always refuses the shout
    return botAI->CastSpell(ReadyAreaShout(botAI->GetBot()), botAI->GetBot());
}

int32 SpellCooldownMs(Player* bot, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!bot || !info)
        return 0;

    int32 recovery = static_cast<int32>(info->RecoveryTime);
    int32 category = static_cast<int32>(info->CategoryRecoveryTime);
    if (recovery > 0)
        bot->ApplySpellMod(spellId, SPELLMOD_COOLDOWN, recovery);

    if (category > 0 && !info->HasAttribute(SPELL_ATTR6_NO_CATEGORY_COOLDOWN_MODS))
        bot->ApplySpellMod(spellId, SPELLMOD_COOLDOWN, category);

    return std::max(recovery, category);
}

Item* GetNitroBoostBoots(Player* bot)
{
    Item* boots = bot ? bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_FEET) : nullptr;
    return boots && boots->GetEnchantmentId(PERM_ENCHANTMENT_SLOT) == NITRO_BOOSTS_ENCHANT ? boots : nullptr;
}

bool NitroBoostsReady(Player* bot)
{
    Item* boots = GetNitroBoostBoots(bot);
    return boots && !bot->GetSpellHistory()->HasCooldown(NITRO_BOOSTS_USE_SPELL) &&
           bot->CanUseItem(boots) == EQUIP_ERR_OK;
}

bool UseNitroBoosts(Player* bot)
{
    if (!NitroBoostsReady(bot) || bot->IsNonMeleeSpellCast(false, true, true))
        return false;

    // the use spell comes with the enchant and isn't in the spellbook, so use the boots like a client would
    Item* boots = GetNitroBoostBoots(bot);
    WorldPacket packet(CMSG_USE_ITEM);
    packet << boots->GetBagSlot() << boots->GetSlot() << uint8(1) << uint32(NITRO_BOOSTS_USE_SPELL)
           << boots->GetGUID() << uint32(0) << uint8(0);
    packet << uint32(TARGET_FLAG_NONE) << bot->GetPackGUID();
    bot->GetSession()->HandleUseItemOpcode(packet);
    return true;
}

}
