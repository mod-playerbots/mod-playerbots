/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyCommon.h"

#include "AiObjectContext.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "UldScripts.h"
#include "UldTargets.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <list>

using namespace EncounterHelpers;

namespace UldIronAssembly
{
const Position ULDUAR_IRON_ASSEMBLY_ANCHOR = Position(1587.18f, 121.02f, 427.27f);

bool FreshThisTick(uint32& atMs)
{
    uint32 const now = getMSTime();
    if (atMs && atMs == now)
        return true;

    atMs = now;
    return false;
}

Position IronAssemblyPositionAt(float bearing, float radius)
{
    return Position(ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionX() + std::cos(bearing) * radius,
                    ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionY() + std::sin(bearing) * radius,
                    ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ());
}

bool IronAssemblyHasEitherAura(Unit const* unit, uint32 first, uint32 second)
{
    return unit && (unit->HasAura(first) || unit->HasAura(second));
}

bool IronAssemblyMemberCounts(Player* member, uint32 instanceId)
{
    return member && member->IsAlive() && member->GetMapId() == ULDUAR_MAP_ID &&
           member->GetInstanceId() == instanceId;
}

uint32 IronAssemblyOverwhelmingPowerLeftMs(Unit const* unit)
{
    if (!unit)
        return 0;

    for (uint32 spellId : {SPELL_OVERWHELMING_POWER_25_MAN, SPELL_OVERWHELMING_POWER_10_MAN})
        if (Aura const* aura = unit->GetAura(spellId))
            return static_cast<uint32>(std::max(aura->GetDuration(), 1));

    return 0;
}

bool IronAssemblySwappedOut(Player* member, Unit* steelbreaker)
{
    if (!member || !steelbreaker || !IronAssemblyOverwhelmingPowerLeftMs(member))
        return false;

    Unit* const victim = steelbreaker->GetVictim();
    Player* const holder = victim ? victim->ToPlayer() : nullptr;
    return holder && holder != member && holder->GetGroup() == member->GetGroup() && PlayerbotAI::IsTank(holder);
}

Position IronAssemblyStackPoint(PlayerbotAI* botAI, bool& brundirLast)
{
    brundirLast = IronAssemblyBrundirIsLast(botAI);
    if (brundirLast)
        return IronAssemblyPositionAt(ULDUAR_IRON_ASSEMBLY_BRUNDIR_BEARING,
                                      ULDUAR_IRON_ASSEMBLY_BRUNDIR_LAST_STACK_RADIUS);

    return IronAssemblyPositionAt(ULDUAR_IRON_ASSEMBLY_STACK_BEARING,
                                  ULDUAR_IRON_ASSEMBLY_STACK_RADIUS);
}

bool IronAssemblyBotInHall(Player* bot)
{
    if (!bot)
        return false;

    if (bot->GetExactDist2d(&ULDUAR_IRON_ASSEMBLY_ANCHOR) > ULDUAR_IRON_ASSEMBLY_ARENA_RADIUS)
        return false;

    return std::fabs(bot->GetPositionZ() - ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ()) <=
           ULDUAR_IRON_ASSEMBLY_ARENA_HEIGHT;
}

bool IronAssemblyTargetsEngaged(IronAssemblyTargets const& targets)
{
    return (targets.steelbreaker && targets.steelbreaker->IsInCombat()) ||
           (targets.molgeim && targets.molgeim->IsInCombat()) ||
           (targets.brundir && targets.brundir->IsInCombat());
}

bool IronAssemblyCouncilAtFullHealth(IronAssemblyTargets const& targets)
{
    if (targets.AliveCount() < 3)
        return false;

    for (Unit* member : {targets.steelbreaker, targets.molgeim, targets.brundir})
        if (member->GetHealth() < member->GetMaxHealth())
            return false;

    return true;
}

uint8 IronAssemblyTargets::AliveCount() const
{
    return (steelbreaker ? 1 : 0) + (molgeim ? 1 : 0) + (brundir ? 1 : 0);
}

void IronAssemblyScan::RefreshMembers()
{
    steelbreaker.Clear();
    molgeim.Clear();
    brundir.Clear();

    GuidVector const units =
        botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get();

    for (ObjectGuid const& guid : units)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_STEELBREAKER:
                if (!steelbreaker)
                    steelbreaker = guid;
                break;
            case NPC_MOLGEIM:
                if (!molgeim)
                    molgeim = guid;
                break;
            case NPC_BRUNDIR:
                if (!brundir)
                    brundir = guid;
                break;
            default:
                break;
        }
    }
}

Unit* IronAssemblyScan::Resolve(ObjectGuid const& guid) const
{
    if (!guid)
        return nullptr;

    Unit* unit = botAI->GetUnit(guid);
    return unit && unit->IsAlive() ? unit : nullptr;
}

void IronAssemblyScan::Members(IronAssemblyTargets& targets)
{
    if (!FreshThisTick(membersAtMs))
        RefreshMembers();

    targets.steelbreaker = Resolve(steelbreaker);
    targets.molgeim = Resolve(molgeim);
    targets.brundir = Resolve(brundir);
}

Unit* IronAssemblyScan::Member(uint32 entry)
{
    IronAssemblyTargets targets;
    Members(targets);

    switch (entry)
    {
        case NPC_STEELBREAKER:
            return targets.steelbreaker;
        case NPC_MOLGEIM:
            return targets.molgeim;
        case NPC_BRUNDIR:
            return targets.brundir;
        default:
            return GetUldUnitByEntry(botAI, entry);
    }
}

std::vector<Position> IronAssemblyScan::RunesOfDeath()
{
    if (!FreshThisTick(runesAtMs))
    {
        runes.clear();
        GatherIronAssemblyRunesOfDeath(botAI->GetBot(), runes);
    }

    return runes;
}

std::vector<Position> IronAssemblyScan::RunesOfPower()
{
    if (!FreshThisTick(runesOfPowerAtMs))
    {
        runesOfPower.clear();

        std::list<Creature*> found;
        botAI->GetBot()->GetCreatureListWithEntryInGrid(found, NPC_IRON_ASSEMBLY_RUNE_OF_POWER,
                                                        ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SEARCH_RADIUS);
        for (Creature* rune : found)
            if (rune && rune->IsAlive() && rune->HasAura(SPELL_RUNE_OF_POWER_PULSE))
                runesOfPower.push_back(rune->GetPosition());
    }

    return runesOfPower;
}

IronAssemblyScan& GetIronAssemblyScan(PlayerbotAI* botAI)
{
    return *botAI->GetAiObjectContext()->GetValue<IronAssemblyScan*>("iron assembly scan")->Get();
}

Unit* GetIronAssemblyMember(PlayerbotAI* botAI, uint32 entry)
{
    return GetIronAssemblyScan(botAI).Member(entry);
}

void GatherIronAssemblyTargets(PlayerbotAI* botAI, IronAssemblyTargets& targets)
{
    GetIronAssemblyScan(botAI).Members(targets);
}

bool IronAssemblyEncounterActive(PlayerbotAI* botAI)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    return targets.AliveCount() > 0;
}

bool IronAssemblyFormationActive(PlayerbotAI* botAI)
{
    if (!botAI)
        return false;

    if (!IronAssemblyBotInHall(botAI->GetBot()))
        return false;

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    return IronAssemblyTargetsEngaged(targets);
}

bool IronAssemblyBrundirIsLast(PlayerbotAI* botAI)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    return targets.brundir && !targets.steelbreaker && !targets.molgeim;
}

bool IronAssemblyOverloadActive(Unit* brundir)
{
    return IronAssemblyHasEitherAura(brundir, SPELL_OVERLOAD_10_MAN, SPELL_OVERLOAD_25_MAN);
}

bool IronAssemblyTendrilsActive(Unit* brundir)
{
    return IronAssemblyHasEitherAura(brundir, SPELL_LIGHTNING_TENDRILS_10_MAN,
                                     SPELL_LIGHTNING_TENDRILS_25_MAN);
}

void GatherIronAssemblyRunesOfDeath(Player* bot, std::vector<Position>& runes)
{
    if (!bot)
        return;

    std::vector<Position> const found = GetDynamicObjectPositions(
        bot, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS,
        {SPELL_RUNE_OF_DEATH_10_MAN, SPELL_RUNE_OF_DEATH_25_MAN});

    runes.insert(runes.end(), found.begin(), found.end());
}

bool IsIronAssemblyPositionClearOfRunes(Position const& spot, std::vector<Position> const& runes,
                                        float radius)
{
    for (Position const& rune : runes)
        if (rune.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < radius)
            return false;

    return true;
}

static bool TryGetIronAssemblyRuneDetour(Player* bot, Position const& goal, std::vector<Position> const& runes,
                                         Position& waypoint)
{
    float const fromX = bot->GetPositionX();
    float const fromY = bot->GetPositionY();
    float const dx = goal.GetPositionX() - fromX;
    float const dy = goal.GetPositionY() - fromY;
    float const lengthSq = dx * dx + dy * dy;

    Position const* blocking = nullptr;
    float blockingAlong = 0.0f;
    for (Position const& rune : runes)
    {
        float along = 0.0f;
        if (lengthSq > 0.0f)
            along = std::clamp(
                ((rune.GetPositionX() - fromX) * dx + (rune.GetPositionY() - fromY) * dy) / lengthSq, 0.0f, 1.0f);

        if (along <= 0.0f)
            continue;

        if (rune.GetExactDist2d(fromX + along * dx, fromY + along * dy) >=
            ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS)
            continue;

        if (!blocking || along < blockingAlong)
        {
            blocking = &rune;
            blockingAlong = along;
        }
    }

    if (!blocking)
        return false;

    float const runeX = blocking->GetPositionX();
    float const runeY = blocking->GetPositionY();
    float const botBearing = std::atan2(fromY - runeY, fromX - runeX);
    float const goalBearing = std::atan2(goal.GetPositionY() - runeY, goal.GetPositionX() - runeX);

    float const step = ULDUAR_IRON_ASSEMBLY_RUNE_DETOUR_STEP;
    float const turn = Position::NormalizeOrientation(goalBearing - botBearing);
    float const direction = turn <= static_cast<float>(M_PI) ? 1.0f : -1.0f;

    float const ahead = botBearing + direction * step * 0.25f;
    float const next = direction > 0.0f ? (std::floor(ahead / step) + 1.0f) * step
                                        : (std::ceil(ahead / step) - 1.0f) * step;

    waypoint = ValidateStaticFloorPoint(
        bot, Position(runeX + std::cos(next) * ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE,
                      runeY + std::sin(next) * ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE, bot->GetPositionZ()));
    return true;
}

bool TryGetIronAssemblyRouteStep(PlayerbotAI* botAI, Player* bot, Position const& goal, Position& step)
{
    std::vector<Position> const runes = GetIronAssemblyScan(botAI).RunesOfDeath();
    if (!IsIronAssemblyPositionClearOfRunes(goal, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return false;

    Position waypoint;
    if (!TryGetIronAssemblyRuneDetour(bot, goal, runes, waypoint))
    {
        step = goal;
        return true;
    }

    if (!IsIronAssemblyPositionClearOfRunes(waypoint, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return false;

    step = waypoint;
    return true;
}
}
