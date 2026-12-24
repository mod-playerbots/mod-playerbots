/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronCommon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"

namespace UldYoggSaron
{
const std::vector<uint32> ULDUAR_YOGG_SARON_ILLUSION_MOBS = {
    NPC_INFLUENCE_TENTACLE, NPC_SUIT_OF_ARMOR,   NPC_DEATHSWORN_ZEALOT,  NPC_RUBY_CONSORT,
    NPC_AZURE_CONSORT,      NPC_BRONZE_CONSORT,  NPC_EMERALD_CONSORT,    NPC_OBSIDIAN_CONSORT};

const Position ULDUAR_YOGG_SARON_PORTAL_SPOTS[ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN] = {
    Position(1964.60f, -42.71f, 325.08f), Position(1986.94f, -46.21f, 324.98f),
    Position(1989.50f, -6.70f, 325.08f),  Position(1965.52f, -8.09f, 324.95f),
    Position(2000.84f, -25.40f, 325.19f), Position(1960.22f, -26.14f, 325.01f),
    Position(1976.30f, -47.83f, 325.11f), Position(1997.69f, -37.46f, 325.04f),
    Position(1998.07f, -13.36f, 325.17f), Position(1976.99f, -3.96f, 325.17f)};

const Position ULDUAR_YOGG_SARON_MIDDLE = Position(1980.28f, -25.5868f, 329.397f);
const Position ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE = Position(1927.1511f, 68.507256f, 242.37657f);
const Position ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE = Position(1925.6553f, -121.59296f, 239.98965f);
const Position ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE = Position(2104.5667f, -25.509348f, 242.64679f);
const Position ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE = Position(1980.1971f, -27.854689f, 236.06789f);
const Position ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS[ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT] = {
    Position(1901.60f, -107.58f, 240.09f), Position(1916.27f, -137.88f, 240.07f),
    Position(1952.63f, -135.08f, 240.10f)};
const Position ULDUAR_YOGG_SARON_ICECROWN_STAGE_SPOT = Position(1952.10f, -73.62f, 240.008f);
const Position ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT = Position(1955.17f, 18.87f, 239.721f);
const Position ULDUAR_YOGG_SARON_BRAIN_MELEE_SPOT = Position(1977.0f, -25.43f, 236.30f);
const Position ULDUAR_YOGG_SARON_BRAIN_WEST_SPOT = Position(1948.05f, -23.76f, 241.785f);
const Position ULDUAR_YOGG_SARON_BRAIN_SOUTH_SPOT = Position(1992.4f, -52.8f, 240.585f);
const Position ULDUAR_YOGG_SARON_BRAIN_NORTH_SPOT = Position(1994.6f, -0.1f, 240.292f);
const Position ULDUAR_YOGG_SARON_STORMWIND_KEEPER_ENTRANCE = Position(1954.06f, 21.66f, 239.71f);
const Position ULDUAR_YOGG_SARON_ICECROWN_CITADEL_ENTRANCE = Position(1950.11f, -79.284f, 239.98982f);
const Position ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_ENTRANCE = Position(2048.63f, -25.5f, 239.72f);
const Position ULDUAR_YOGG_SARON_P1_RANGED_SPOT = Position(1958.78f, -25.587f, 324.889f);
const Position ULDUAR_YOGG_SARON_HANDOVER_TANK_SPOT = Position(1973.315f, -5.246f, 324.889f);
const Position ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT = Position(1998.5377f, -22.90317f, 324.8895f);
const Position ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT = Position(2018.7628f, -18.896868f, 327.07245f);
const Position ULDUAR_YOGG_SARON_PHASE_3_PILE_SPOTS[ULDUAR_YOGG_SARON_PHASE_3_PILE_COUNT] = {
    Position(1998.17f, -15.41f, 325.11f), Position(1998.10f, -30.39f, 324.97f)};
const std::vector<Position> ULDUAR_YOGG_SARON_PHASE_3_RANGED_STANDBY_SPOTS = {
    Position(2019.18f, -29.08f, 327.154f), Position(2015.72f, -9.16f, 327.155f),
    Position(2016.95f, -39.03f, 327.678f), Position(2010.26f, -0.55f, 327.291f)};
const Position ULDUAR_YOGG_SARON_BEACON_DRAG_NORTH = Position(1983.68f, 13.27f, 327.472f);
const Position ULDUAR_YOGG_SARON_BEACON_DRAG_SOUTH = Position(1993.62f, -62.23f, 327.625f);
const Position ULDUAR_YOGG_SARON_BEACON_DRAG_NORTHEAST = Position(2017.05f, 5.26f, 328.781f);
const Position ULDUAR_YOGG_SARON_BEACON_STAGE_NORTH = Position(1990.94f, -4.40f, 325.104f);
const Position ULDUAR_YOGG_SARON_BEACON_STAGE_SOUTH = Position(1996.06f, -42.75f, 324.889f);
const Position ULDUAR_YOGG_SARON_BEACON_STAGE_NORTHEAST = Position(2009.52f, -6.19f, 326.989f);

namespace
{
thread_local YoggSaronPassReads yoggSaronPassReads;

int32 YoggSaronCacheSlot(uint32 const* entries, size_t count, uint32 entry)
{
    for (size_t slot = 0; slot < count; ++slot)
        if (entries[slot] == entry)
            return static_cast<int32>(slot);

    return -1;
}
}

YoggSaronPassReads* YoggSaronPassReadsFor(PlayerbotAI* botAI)
{
    uint32 const passId = EncounterTriggerPassId(botAI);
    if (!passId)
        return nullptr;

    if (yoggSaronPassReads.botAI != botAI || yoggSaronPassReads.passId != passId)
    {
        yoggSaronPassReads = YoggSaronPassReads();
        yoggSaronPassReads.botAI = botAI;
        yoggSaronPassReads.passId = passId;
    }

    return &yoggSaronPassReads;
}

Creature* YoggSaronFindNearestCreature(Player* bot, uint32 entry)
{
    constexpr float range = ULDUAR_YOGG_SARON_SEARCH_RANGE;

    uint32 type = 0;
    switch (entry)
    {
        case NPC_YOGG_SARON:
            type = ULD_BOSS_YOGGSARON;
            break;
        case NPC_SARA_PHASE_1:
            type = ULD_DATA_SARA;
            break;
        case NPC_BRAIN:
            type = ULD_DATA_BRAIN_OF_YOGG_SARON;
            break;
        default:
            return bot->FindNearestCreature(entry, range, true);
    }

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return bot->FindNearestCreature(entry, range, true);

    Creature* creature = instance->GetCreature(type);
    if (!creature)
        return nullptr;

    float const taxicab = std::abs(bot->GetPositionX() - creature->GetPositionX()) +
                          std::abs(bot->GetPositionY() - creature->GetPositionY());
    if (creature->GetEntry() != entry || taxicab >= range)
        return bot->FindNearestCreature(entry, range, true);

    return creature->IsAlive() && bot->IsWithinDist(creature, range) && bot->InSamePhase(creature) ? creature : nullptr;
}

GameObject* YoggSaronNearestDoor(PlayerbotAI* botAI, uint32 entry)
{
    Player* bot = botAI->GetBot();

    int32 const slot =
        YoggSaronCacheSlot(YOGG_SARON_CACHED_DOORS, std::size(YOGG_SARON_CACHED_DOORS), entry);
    YoggSaronPassReads* reads = slot < 0 ? nullptr : YoggSaronPassReadsFor(botAI);
    if (!reads)
        return bot->FindNearestGameObject(entry, ULDUAR_YOGG_SARON_SEARCH_RANGE);

    if (!reads->doorRead[slot])
    {
        GameObject* found = bot->FindNearestGameObject(entry, ULDUAR_YOGG_SARON_SEARCH_RANGE);
        reads->doorRead[slot] = true;
        reads->door[slot] = found ? found->GetGUID() : ObjectGuid::Empty;
        return found;
    }

    return reads->door[slot] ? ObjectAccessor::GetGameObject(*bot, reads->door[slot]) : nullptr;
}

Creature* YoggSaronNearestCreature(PlayerbotAI* botAI, uint32 entry)
{
    Player* bot = botAI->GetBot();

    int32 const slot =
        YoggSaronCacheSlot(YOGG_SARON_CACHED_CREATURES, std::size(YOGG_SARON_CACHED_CREATURES), entry);
    YoggSaronPassReads* reads = slot < 0 ? nullptr : YoggSaronPassReadsFor(botAI);
    if (!reads)
        return YoggSaronFindNearestCreature(bot, entry);

    if (!reads->creatureRead[slot])
    {
        Creature* found = YoggSaronFindNearestCreature(bot, entry);
        reads->creatureRead[slot] = true;
        reads->creature[slot] = found ? found->GetGUID() : ObjectGuid::Empty;
        return found;
    }

    return reads->creature[slot] ? ObjectAccessor::GetCreature(*bot, reads->creature[slot]) : nullptr;
}

namespace
{
uint32 YoggSaronPhaseNow(PlayerbotAI* botAI)
{
    if (!BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
        return 0;

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);

    uint32 phase = 0;
    if (yogg && yogg->IsAlive() && yogg->HasAura(SPELL_SHADOW_BARRIER))
        phase = 2;
    else if (yogg && yogg->IsAlive() && YoggSaronNearestCreature(botAI, NPC_BRAIN))
        phase = 3;
    else if (YoggSaronNearestCreature(botAI, NPC_SARA_PHASE_1))
        phase = 1;

    return phase;
}
}

uint32 YoggSaronPhase(PlayerbotAI* botAI)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (!reads)
        return YoggSaronPhaseNow(botAI);

    if (!reads->phaseRead)
    {
        reads->phase = YoggSaronPhaseNow(botAI);
        reads->phaseRead = true;
    }

    return reads->phase;
}

bool YoggSaronEncounterActive(PlayerbotAI* botAI) { return YoggSaronPhase(botAI) != 0; }
bool YoggSaronInPhase1(PlayerbotAI* botAI) { return YoggSaronPhase(botAI) == 1; }
bool YoggSaronInPhase2(PlayerbotAI* botAI) { return YoggSaronPhase(botAI) == 2; }
bool YoggSaronInPhase3(PlayerbotAI* botAI) { return YoggSaronPhase(botAI) == 3; }

bool YoggSaronOnBrainLevel(Player* player)
{
    return player && player->GetPositionZ() > ULDUAR_YOGG_SARON_BRAIN_LEVEL_MIN_Z &&
           player->GetPositionZ() < ULDUAR_YOGG_SARON_BRAIN_LEVEL_MAX_Z;
}

YoggSaronRoom YoggSaronRoomOf(Player* player)
{
    if (!player)
        return YOGG_SARON_ROOM_NONE;

    if (player->GetPositionZ() >= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return YOGG_SARON_ROOM_ARENA;

    if (!YoggSaronOnBrainLevel(player))
        return YOGG_SARON_ROOM_NONE;

    if (player->GetDistance2d(ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE.GetPositionX(),
                              ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE.GetPositionY()) <
        ULDUAR_YOGG_SARON_BRAIN_ROOM_RADIUS)
        return YOGG_SARON_ROOM_BRAIN;

    if (player->GetDistance2d(ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE.GetPositionX(),
                              ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE.GetPositionY()) <
        ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS)
        return YOGG_SARON_ROOM_STORMWIND;

    if (player->GetDistance2d(ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE.GetPositionX(),
                              ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE.GetPositionY()) <
        ULDUAR_YOGG_SARON_ICECROWN_CITADEL_RADIUS)
        return YOGG_SARON_ROOM_ICECROWN;

    if (player->GetDistance2d(ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE.GetPositionX(),
                              ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE.GetPositionY()) <
        ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_RADIUS)
        return YOGG_SARON_ROOM_CHAMBER;

    return YOGG_SARON_ROOM_NONE;
}

bool YoggSaronRoomMiddle(Player* player, Position& middle)
{
    switch (YoggSaronRoomOf(player))
    {
        case YOGG_SARON_ROOM_STORMWIND:
            middle = ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE;
            return true;
        case YOGG_SARON_ROOM_ICECROWN:
            middle = ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE;
            return true;
        case YOGG_SARON_ROOM_CHAMBER:
            middle = ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE;
            return true;
        default:
            return false;
    }
}

uint32 YoggSaronCancelAbilityLock(Player* bot)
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

    return locks.empty() ? 0 : locks.front();
}

uint32 YoggSaronSanityOf(Player* player)
{
    Aura const* sanity = player ? player->GetAura(SPELL_SANITY) : nullptr;
    return sanity ? sanity->GetStackAmount() : 0;
}

float YoggSaronHeadingGap(float from, float to)
{
    float const gap = Position::NormalizeOrientation(from - to);

    return gap > static_cast<float>(M_PI) ? 2.0f * static_cast<float>(M_PI) - gap : gap;
}

bool YoggSaronInBodyKnockback(Player* player)
{
    return player && player->GetPositionZ() > ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT &&
           player->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(),
                                 ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) <
               ULDUAR_YOGG_SARON_BODY_KNOCKBACK_RADIUS;
}

namespace
{
float ClosestApproach(float fromX, float fromY, float toX, float toY, Position const& to)
{
    float const legX = toX - fromX;
    float const legY = toY - fromY;
    float const legSquared = legX * legX + legY * legY;

    float along = 0.0f;
    if (legSquared > 0.0f)
    {
        along = ((to.GetPositionX() - fromX) * legX + (to.GetPositionY() - fromY) * legY) / legSquared;
        along = std::max(0.0f, std::min(1.0f, along));
    }

    return to.GetExactDist2d(fromX + legX * along, fromY + legY * along);
}
}

bool YoggSaronRouteClearOfBody(Player* bot, float x, float y)
{
    if (YoggSaronInBodyKnockback(bot))
        return true;

    return ClosestApproach(bot->GetPositionX(), bot->GetPositionY(), x, y, ULDUAR_YOGG_SARON_MIDDLE) >=
           ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS;
}

bool YoggSaronRouteClearOfDeathRays(Player* bot, std::vector<Position> const& rays, float x, float y)
{
    constexpr float slack = 0.05f;
    for (Position const& ray : rays)
    {
        float const now = ray.GetExactDist2d(bot->GetPositionX(), bot->GetPositionY());
        float const keep = std::min(now, ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);
        if (ClosestApproach(bot->GetPositionX(), bot->GetPositionY(), x, y, ray) < keep - slack)
            return false;
    }

    return true;
}

bool YoggSaronWalkMeetsDeathRay(Player* bot, float x, float y)
{
    if (bot->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return false;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_DEATH_RAY,
                                        bot->GetExactDist2d(x, y) + ULDUAR_YOGG_SARON_DEATH_RAY_TRIGGER_RADIUS);

    constexpr float slack = 0.05f;
    for (Creature* ray : found)
    {
        if (!ray->IsAlive())
            continue;

        float const keep = std::min(ray->GetExactDist2d(bot), ULDUAR_YOGG_SARON_DEATH_RAY_TRIGGER_RADIUS);
        if (ClosestApproach(bot->GetPositionX(), bot->GetPositionY(), x, y, ray->GetPosition()) < keep - slack)
            return true;
    }

    return false;
}

bool YoggSaronHoldWalkForDeathRay(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (bot->isMoving() && last.msTime && last.lastMoveShort.GetMapId() == bot->GetMapId() &&
        YoggSaronWalkMeetsDeathRay(bot, last.lastMoveShort.GetPositionX(), last.lastMoveShort.GetPositionY()))
    {
        bot->StopMoving();
        last.clear();
    }

    return true;
}

bool YoggSaronDeathRayNear(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    return bot->GetPositionZ() > ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT &&
           bot->FindNearestCreature(NPC_DEATH_RAY, ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS, true);
}

bool YoggSaronBodyDetour(Player* bot, Position const& destination, Position& waypoint)
{
    if (YoggSaronRouteClearOfBody(bot, destination.GetPositionX(), destination.GetPositionY()))
        return false;

    float const middleX = ULDUAR_YOGG_SARON_MIDDLE.GetPositionX();
    float const middleY = ULDUAR_YOGG_SARON_MIDDLE.GetPositionY();

    float const from = std::atan2(bot->GetPositionY() - middleY, bot->GetPositionX() - middleX);
    float const to = std::atan2(destination.GetPositionY() - middleY, destination.GetPositionX() - middleX);

    float turn = Position::NormalizeOrientation(to - from);
    if (turn > static_cast<float>(M_PI))
        turn -= 2.0f * static_cast<float>(M_PI);

    float const heading = from + turn / 2.0f;

    waypoint = Position(middleX + std::cos(heading) * ULDUAR_YOGG_SARON_BODY_DETOUR_RADIUS,
                        middleY + std::sin(heading) * ULDUAR_YOGG_SARON_BODY_DETOUR_RADIUS,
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

bool IsYoggSaronBot(Player* player) { return player && player->GetSession() && player->GetSession()->IsHeadless(); }

bool YoggSaronBeforePhase3(PlayerbotAI* botAI)
{
    uint32 const phase = YoggSaronPhase(botAI);

    return phase == 1 || phase == 2;
}

bool YoggSaronHealerTargetless(PlayerbotAI* botAI)
{
    return botAI->GetBot()->IsInCombat() &&
           !botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() && YoggSaronEncounterActive(botAI);
}

namespace
{
float YoggSaronDistanceFromMiddle(Unit* unit)
{
    return unit->GetExactDist2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(),
                                ULDUAR_YOGG_SARON_MIDDLE.GetPositionY());
}
}

bool YoggSaronGuardianCountsForSara(Unit* guardian)
{
    return guardian && YoggSaronDistanceFromMiddle(guardian) <= ULDUAR_YOGG_SARON_P1_SARA_NOVA_RADIUS;
}

bool YoggSaronGuardianOnTheStack(Unit* guardian)
{
    return guardian && YoggSaronDistanceFromMiddle(guardian) <= ULDUAR_YOGG_SARON_P1_LEASH;
}

bool YoggSaronInPhase1Room(Player* bot)
{
    return bot->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) <=
           ULDUAR_YOGG_SARON_P1_ROOM_RADIUS;
}

bool YoggSaronInPhase1Approach(Player* bot)
{
    return bot->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) <=
           ULDUAR_YOGG_SARON_P1_DOOR_RADIUS;
}

bool YoggSaronPlatformIdle(PlayerbotAI* botAI)
{
    for (uint32 entry : {NPC_GUARDIAN_OF_YS, NPC_CRUSHER_TENTACLE, NPC_CONSTRICTOR_TENTACLE, NPC_CORRUPTOR_TENTACLE})
        if (YoggSaronNearestCreature(botAI, entry))
            return false;

    return true;
}

bool YoggSaronFearWindowActive(PlayerbotAI* botAI)
{
    uint32 const phase = YoggSaronPhase(botAI);

    return phase == 2 || phase == 3;
}
}
