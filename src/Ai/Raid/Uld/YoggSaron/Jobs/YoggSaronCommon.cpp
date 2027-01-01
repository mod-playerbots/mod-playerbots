/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronCommon.h"
#include "Creature.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "LastMovementValue.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "UldEncounterGate.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <list>

namespace UldYoggSaron
{
namespace
{
constexpr float ROUTE_SLACK = 0.05f;
constexpr float LIST_RADIUS = 260.0f;

struct SharedList
{
    explicit SharedList(std::vector<uint32> const& listed)
        : entries(listed), creatures(ULDUAR_YOGG_SARON_MIDDLE, LIST_RADIUS, listed) {}

    std::vector<uint32> const entries;
    RaidCreatureList creatures;
};

SharedList sharedLists[] = {SharedList(YOGG_SARON_PLATFORM_TARGETS),
                            SharedList(YOGG_SARON_BRAIN_LEVEL_TARGETS),
                            SharedList({NPC_OMINOUS_CLOUD}),
                            SharedList({NPC_DEATH_RAY}),
                            SharedList({NPC_SANITY_WELL}),
                            SharedList({NPC_LAUGHING_SKULL}),
                            SharedList({NPC_DESCEND_INTO_MADNESS})};

thread_local YoggSaronPassReads yoggSaronPassReads;
thread_local YoggSaronPassReads* heldReads = nullptr;
RaidInstanceState<std::unordered_map<uint32, ObjectGuid>> knownDoors;

struct Room
{
    YoggSaronRoom room;
    Position middle;
    float radius;
};

Room const ROOMS[] = {
    {YOGG_SARON_ROOM_BRAIN, ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE, ULDUAR_YOGG_SARON_BRAIN_ROOM_RADIUS},
    {YOGG_SARON_ROOM_STORMWIND, ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE, ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS},
    {YOGG_SARON_ROOM_ICECROWN, ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE, ULDUAR_YOGG_SARON_ICECROWN_CITADEL_RADIUS},
    {YOGG_SARON_ROOM_CHAMBER, ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE,
     ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_RADIUS}};

uint32 BossDataOf(uint32 entry)
{
    switch (entry)
    {
        case NPC_YOGG_SARON:
            return ULD_BOSS_YOGGSARON;
        case NPC_SARA_PHASE_1:
            return ULD_DATA_SARA;
        case NPC_BRAIN:
            return ULD_DATA_BRAIN_OF_YOGG_SARON;
        default:
            return 0;
    }
}

RaidCreatureList* SharedListOf(uint32 entry)
{
    for (SharedList& list : sharedLists)
        if (std::ranges::find(list.entries, entry) != list.entries.end())
            return &list.creatures;

    return nullptr;
}

YoggSaronPassReads* WorldReadsFor(Player* bot)
{
    if (YoggSaronPassReads* reads = YoggSaronPassReadsFor(bot))
        return reads;

    return heldReads && heldReads->bot == bot ? heldReads : nullptr;
}

uint32 PhaseNow(Player* bot)
{
    if (!BossStateGateLive(AiOf(bot), ULD_BOSS_YOGGSARON))
        return 0;

    if (Creature* yogg = LivingYogg(bot))
    {
        if (yogg->HasAura(SPELL_SHADOW_BARRIER))
            return 2;

        if (YoggSaronNearestCreature(bot, NPC_BRAIN))
            return 3;
    }

    return YoggSaronNearestCreature(bot, NPC_SARA_PHASE_1) ? 1 : 0;
}

float ClosestApproach(Player* bot, float x, float y, Position const& to)
{
    return YoggSaronRayLeg::Gap({bot->GetPositionX(), bot->GetPositionY(), x, y}, to.GetPositionX(), to.GetPositionY());
}

bool KeepsOff(Player* bot, Position const& ray, float radius, float x, float y)
{
    return ClosestApproach(bot, x, y, ray) >= std::min(ray.GetExactDist2d(bot), radius) - ROUTE_SLACK;
}
}

YoggSaronPassReads* YoggSaronPassReadsFor(Player* bot)
{
    uint32 const passId = EncounterTriggerPassId(AiOf(bot));
    if (!passId)
        return nullptr;

    if (yoggSaronPassReads.bot != bot || yoggSaronPassReads.passId != passId)
    {
        yoggSaronPassReads = YoggSaronPassReads();
        yoggSaronPassReads.bot = bot;
        yoggSaronPassReads.passId = passId;
    }

    return &yoggSaronPassReads;
}

YoggSaronReadOnce::YoggSaronReadOnce(Player* bot) : _outer(heldReads)
{
    _reads.bot = bot;
    heldReads = &_reads;
}

YoggSaronReadOnce::~YoggSaronReadOnce() { heldReads = _outer; }

Creature* YoggSaronFindNearestCreature(Player* bot, uint32 entry)
{
    constexpr float range = ULDUAR_YOGG_SARON_SEARCH_RANGE;

    uint32 const data = BossDataOf(entry);
    InstanceScript* instance = data ? bot->GetInstanceScript() : nullptr;
    if (!instance)
        return NearestLiving(bot, entry, range);

    Creature* creature = instance->GetCreature(data);
    if (!creature)
        return nullptr;

    float const taxicab = std::abs(bot->GetPositionX() - creature->GetPositionX()) +
                          std::abs(bot->GetPositionY() - creature->GetPositionY());
    if (creature->GetEntry() != entry || taxicab >= range)
        return bot->FindNearestCreature(entry, range, true);

    return creature->IsAlive() && bot->IsWithinDist(creature, range) && bot->InSamePhase(creature) ? creature : nullptr;
}

Creature* YoggSaronNearestCreature(Player* bot, uint32 entry)
{
    YoggSaronPassReads* reads = WorldReadsFor(bot);
    if (!reads)
        return YoggSaronFindNearestCreature(bot, entry);

    if (auto const known = reads->creatures.find(entry); known != reads->creatures.end())
        return known->second ? ObjectAccessor::GetCreature(*bot, known->second) : nullptr;

    Creature* creature = YoggSaronFindNearestCreature(bot, entry);
    reads->creatures[entry] = creature ? creature->GetGUID() : ObjectGuid::Empty;
    return creature;
}

GameObject* YoggSaronNearestDoor(Player* bot, uint32 entry)
{
    ObjectGuid& known = knownDoors.For(bot->GetInstanceId())[entry];
    if (GameObject* door = known ? ObjectAccessor::GetGameObject(*bot, known) : nullptr)
        return bot->IsWithinDistInMap(door, ULDUAR_YOGG_SARON_SEARCH_RANGE) ? door : nullptr;

    GameObject* door = bot->FindNearestGameObject(entry, ULDUAR_YOGG_SARON_SEARCH_RANGE);
    known = door ? door->GetGUID() : ObjectGuid::Empty;
    return door;
}

Creature* LivingYogg(Player* bot)
{
    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    return yogg && yogg->IsAlive() ? yogg : nullptr;
}

Creature* LivingBrain(Player* bot)
{
    Creature* brain = YoggSaronNearestCreature(bot, NPC_BRAIN);
    return brain && brain->IsAlive() ? brain : nullptr;
}

std::vector<Creature*> LivingAround(Player* bot, std::vector<uint32> const& entries, float radius)
{
    return LivingAround(bot, bot, entries, radius);
}

std::vector<Creature*> LivingAround(Player* bot, WorldObject* center, std::vector<uint32> const& entries, float radius)
{
    RaidCreatureList* const list =
        center->GetPhaseMask() == bot->GetPhaseMask() ? SharedListOf(entries.front()) : nullptr;
    if (list)
    {
        std::vector<Creature*> living = list->All(bot, entries);
        std::erase_if(living, [&](Creature* creature) { return !center->IsWithinDist(creature, radius, false); });
        return living;
    }

    std::list<Creature*> found;
    center->GetCreatureListWithEntryInGrid(found, entries, radius);

    std::vector<Creature*> living(found.begin(), found.end());
    std::erase_if(living, [](Creature* creature) { return !creature->IsAlive(); });
    return living;
}

Creature* NearestLiving(Player* bot, uint32 entry, float radius)
{
    return Lowest(
        LivingAround(bot, {entry}, radius), [&](Creature* creature) { return bot->IsWithinDist(creature, radius); },
        [bot](Creature* creature) { return bot->GetDistance(creature); });
}

bool IsImmortalGuardian(Unit const* unit)
{
    return unit->GetEntry() == NPC_IMMORTAL_GUARDIAN || unit->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN;
}

uint32 YoggSaronPhase(Player* bot)
{
    YoggSaronPassReads* reads = WorldReadsFor(bot);
    return reads ? Once(reads->phase, [bot] { return PhaseNow(bot); }) : PhaseNow(bot);
}

bool YoggSaronEncounterActive(Player* bot) { return YoggSaronPhase(bot) != 0; }
bool YoggSaronInPhase1(Player* bot) { return YoggSaronPhase(bot) == 1; }
bool YoggSaronInPhase2(Player* bot) { return YoggSaronPhase(bot) == 2; }
bool YoggSaronInPhase3(Player* bot) { return YoggSaronPhase(bot) == 3; }

bool YoggSaronBeforePhase3(Player* bot)
{
    uint32 const phase = YoggSaronPhase(bot);
    return phase == 1 || phase == 2;
}

bool YoggSaronPastPhase1(Player* bot) { return YoggSaronPhase(bot) >= 2; }

bool OnPlatformLevel(WorldObject const* object)
{
    return object->GetPositionZ() >= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT;
}

bool YoggSaronOnBrainLevel(Player* player)
{
    return player && player->GetPositionZ() > ULDUAR_YOGG_SARON_BRAIN_LEVEL_MIN_Z &&
           player->GetPositionZ() < ULDUAR_YOGG_SARON_BRAIN_LEVEL_MAX_Z;
}

YoggSaronRoom YoggSaronRoomOf(Player* player)
{
    if (!player)
        return YOGG_SARON_ROOM_NONE;

    if (OnPlatformLevel(player))
        return YOGG_SARON_ROOM_ARENA;

    if (YoggSaronOnBrainLevel(player))
        for (Room const& room : ROOMS)
            if (player->GetDistance2d(room.middle.GetPositionX(), room.middle.GetPositionY()) < room.radius)
                return room.room;

    return YOGG_SARON_ROOM_NONE;
}

bool IsIllusionRoom(YoggSaronRoom room)
{
    return room >= YOGG_SARON_ROOM_STORMWIND && room <= YOGG_SARON_ROOM_CHAMBER;
}

Position const* YoggSaronRoomMiddle(Player* player)
{
    YoggSaronRoom const now = YoggSaronRoomOf(player);
    for (Room const& room : ROOMS)
        if (room.room == now && IsIllusionRoom(now))
            return &room.middle;

    return nullptr;
}

bool YoggSaronAbovePlatform(Unit* unit) { return unit->GetPositionZ() > ULDUAR_YOGG_SARON_PLATFORM_MAX_Z; }

float FromMiddle(WorldObject const* object) { return object->GetExactDist2d(ULDUAR_YOGG_SARON_MIDDLE); }

float EdgeFromMiddle(WorldObject const* object)
{
    return object->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionY());
}

bool YoggSaronGuardianCountsForSara(Unit* guardian)
{
    return guardian && FromMiddle(guardian) <= ULDUAR_YOGG_SARON_P1_SARA_NOVA_RADIUS;
}

bool YoggSaronGuardianOnTheStack(Unit* guardian)
{
    return guardian && FromMiddle(guardian) <= ULDUAR_YOGG_SARON_P1_LEASH;
}

bool YoggSaronInPhase1Room(Player* bot) { return EdgeFromMiddle(bot) <= ULDUAR_YOGG_SARON_P1_ROOM_RADIUS; }
bool YoggSaronInPhase1Approach(Player* bot) { return EdgeFromMiddle(bot) <= ULDUAR_YOGG_SARON_P1_DOOR_RADIUS; }

bool YoggSaronInBodyKnockback(Player* player)
{
    return player && OnPlatformLevel(player) && EdgeFromMiddle(player) < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_RADIUS;
}

bool YoggSaronRouteClearOfBody(Player* bot, float x, float y)
{
    return YoggSaronInBodyKnockback(bot) || ClosestApproach(bot, x, y, ULDUAR_YOGG_SARON_MIDDLE) >=
                                                ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS;
}

bool YoggSaronBodyDetour(Player* bot, Position const& destination, Position& waypoint)
{
    if (YoggSaronRouteClearOfBody(bot, destination.GetPositionX(), destination.GetPositionY()))
        return false;

    float const pi = static_cast<float>(M_PI);
    float const from = ULDUAR_YOGG_SARON_MIDDLE.GetAngle(bot);
    float turn = Position::NormalizeOrientation(ULDUAR_YOGG_SARON_MIDDLE.GetAngle(&destination) - from);
    if (turn > pi)
        turn -= 2.0f * pi;

    float const heading = from + turn / 2.0f;
    waypoint = Position(
        ULDUAR_YOGG_SARON_MIDDLE.GetPositionX() + std::cos(heading) * ULDUAR_YOGG_SARON_BODY_DETOUR_RADIUS,
        ULDUAR_YOGG_SARON_MIDDLE.GetPositionY() + std::sin(heading) * ULDUAR_YOGG_SARON_BODY_DETOUR_RADIUS,
        destination.GetPositionZ());
    return true;
}

Position YoggSaronBodyRoute(Player* bot, Position const& spot)
{
    Position waypoint;
    if (!YoggSaronBodyDetour(bot, spot, waypoint))
        return spot;

    return waypoint;
}

bool YoggSaronRouteClearOfDeathRays(Player* bot, std::vector<Position> const& rays, float x, float y)
{
    return std::ranges::all_of(
        rays, [&](Position const& ray) { return KeepsOff(bot, ray, ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS, x, y); });
}

bool YoggSaronWalkMeetsDeathRay(Player* bot, float x, float y)
{
    if (!OnPlatformLevel(bot))
        return false;

    constexpr float radius = ULDUAR_YOGG_SARON_DEATH_RAY_TRIGGER_RADIUS;
    return std::ranges::any_of(LivingAround(bot, {NPC_DEATH_RAY}, bot->GetExactDist2d(x, y) + radius),
                               [&](Creature* ray) { return !KeepsOff(bot, ray->GetPosition(), radius, x, y); });
}

bool YoggSaronHoldWalkForDeathRay(Player* bot)
{
    LastMovement& last = BookedWalk(bot);
    if (bot->isMoving() && last.msTime && last.lastMoveShort.GetMapId() == bot->GetMapId() &&
        YoggSaronWalkMeetsDeathRay(bot, last.lastMoveShort.GetPositionX(), last.lastMoveShort.GetPositionY()))
    {
        bot->StopMoving();
        last.clear();
    }

    return true;
}

bool YoggSaronDeathRayNear(Player* bot)
{
    return OnPlatformLevel(bot) && NearestLiving(bot, NPC_DEATH_RAY, ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);
}

std::vector<YoggSaronRayLeg::Leg> YoggSaronDeathRayLegs(Player* bot, float radius)
{
    std::vector<YoggSaronRayLeg::Leg> legs;
    if (!OnPlatformLevel(bot))
        return legs;

    for (Creature* ray : LivingAround(bot, {NPC_DEATH_RAY}, radius))
    {
        YoggSaronRayLeg::Leg leg{ray->GetPositionX(), ray->GetPositionY(), ray->GetPositionX(), ray->GetPositionY()};
        if (!ray->movespline->Finalized())
        {
            G3D::Vector3 const end = ray->movespline->FinalDestination();
            leg.toX = end.x;
            leg.toY = end.y;
        }

        legs.push_back(leg);
    }

    return legs;
}

bool YoggSaronDeathRayComing(Player* bot)
{
    return std::ranges::any_of(
        YoggSaronDeathRayLegs(bot, ULDUAR_YOGG_SARON_DEATH_RAY_LEG_LENGTH + ULDUAR_YOGG_SARON_DEATH_RAY_LEG_RADIUS),
        [bot](YoggSaronRayLeg::Leg const& leg)
        {
            return YoggSaronRayLeg::Threatens(leg, bot->GetPositionX(), bot->GetPositionY(),
                                              ULDUAR_YOGG_SARON_DEATH_RAY_DODGE_RADIUS,
                                              ULDUAR_YOGG_SARON_DEATH_RAY_LEG_RADIUS);
        });
}

std::vector<Position> YoggSaronEndingMaladies(Player* bot)
{
    std::vector<Position> holders;
    if (!OnPlatformLevel(bot) || !YoggSaronInPhase2(bot))
        return holders;

    auto const ends = [](Player* member, uint32 spellId)
    {
        Aura const* fear = member->GetAura(spellId);
        return fear && fear->GetDuration() <= ULDUAR_YOGG_SARON_MALADY_DODGE_MS;
    };

    for (Player* member : LivingRaiders(bot))
        if (member != bot && OnPlatformLevel(member) &&
            (ends(member, SPELL_MALADY_OF_THE_MIND) || ends(member, SPELL_MALADY_OF_THE_MIND_JUMP)))
            holders.push_back(member->GetPosition());

    return holders;
}

bool IsYoggSaronBot(Player* player) { return player && player->GetSession() && player->GetSession()->IsHeadless(); }

bool YoggSaronHelpless(Player* member)
{
    return member->HasUnitState(UNIT_STATE_CONTROLLED) || member->IsCharmed() ||
           member->HasUnitFlag(UNIT_FLAG_SILENCED);
}

bool YoggSaronHealerTargetless(Player* bot)
{
    return bot->IsInCombat() && !CurrentTargetOf(bot) && YoggSaronEncounterActive(bot);
}

bool YoggSaronPlatformIdle(Player* bot)
{
    return std::ranges::none_of(
        std::array{NPC_GUARDIAN_OF_YS, NPC_CRUSHER_TENTACLE, NPC_CONSTRICTOR_TENTACLE, NPC_CORRUPTOR_TENTACLE},
        [bot](uint32 entry) { return YoggSaronNearestCreature(bot, entry) != nullptr; });
}

void YoggSaronCancelAbilityLock(Player* bot)
{
    std::vector<uint32> locks;
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_ALLOW_ONLY_ABILITY))
    {
        SpellInfo const* spellInfo = effect->GetSpellInfo();
        if (!spellInfo->HasAttribute(SPELL_ATTR0_NO_AURA_CANCEL) && !spellInfo->IsChanneled() &&
            spellInfo->IsPositive() && !spellInfo->IsPassive())
            locks.push_back(spellInfo->Id);
    }

    for (uint32 const spell : locks)
        bot->RemoveOwnedAura(spell, ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
}

uint32 YoggSaronSanityOf(Player* player)
{
    Aura const* sanity = player ? player->GetAura(SPELL_SANITY) : nullptr;
    return sanity ? sanity->GetStackAmount() : 0;
}

float YoggSaronHeadingGap(float from, float to)
{
    float const gap = Position::NormalizeOrientation(from - to);
    return std::min(gap, 2.0f * static_cast<float>(M_PI) - gap);
}

bool TurnTo(Player* bot, float heading)
{
    if (YoggSaronHeadingGap(bot->GetOrientation(), heading) <= ULDUAR_YOGG_SARON_FACING_TOLERANCE)
        return false;

    bot->SetFacingTo(heading);
    return true;
}

LastMovement& BookedWalk(Player* bot)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
}

uint32 SpellIdOf(Player* bot, std::string const& spell)
{
    return AiOf(bot)->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
}

bool PowerCovers(Player* player, SpellInfo const* info)
{
    return info->PowerType >= MAX_POWERS || info->PowerType == POWER_RUNE ||
           info->CalcPowerCost(player, info->GetSchoolMask()) <=
               static_cast<int32>(player->GetPower(Powers(info->PowerType)));
}

bool TryCast(Player* bot, char const* spell, Unit* target)
{
    return AiOf(bot)->CanCastSpell(spell, target) && AiOf(bot)->CastSpell(spell, target);
}

void ClearTarget(Player* bot)
{
    bot->SetTarget(ObjectGuid::Empty);
    bot->SetSelection(ObjectGuid());
    AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(nullptr);
}

void StopMinionsOn(Player* bot, Unit* target)
{
    for (Unit* minion : bot->m_Controlled)
        if (minion && minion->GetVictim() == target)
            minion->AttackStop();
}

bool ScanDue(uint32& lastMs, uint32 intervalMs)
{
    uint32 const now = getMSTime();
    if (getMSTimeDiff(lastMs, now) < intervalMs)
        return false;

    lastMs = now;
    return true;
}
}
