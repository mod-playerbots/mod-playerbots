/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyCommon.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "GameTime.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "UldHardMode.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace UldIronAssembly
{
const Position ULDUAR_IRON_ASSEMBLY_ANCHOR = Position(1587.18f, 121.02f, 427.27f);

namespace
{
constexpr float HALL_LIST_RADIUS = 140.0f;

constexpr MemberDesign MEMBER_DESIGNS[] = {
    {NPC_BRUNDIR, ULDUAR_IRON_ASSEMBLY_BRUNDIR_BEARING, ULDUAR_IRON_ASSEMBLY_BRUNDIR_RADIUS},
    {NPC_STEELBREAKER, ULDUAR_IRON_ASSEMBLY_STEELBREAKER_BEARING, ULDUAR_IRON_ASSEMBLY_MELEE_BOSS_RADIUS},
    {NPC_MOLGEIM, ULDUAR_IRON_ASSEMBLY_MOLGEIM_BEARING, ULDUAR_IRON_ASSEMBLY_MELEE_BOSS_RADIUS},
};

struct RuneList
{
    uint32 tick = 0;
    std::vector<Position> runes;
};

RaidTickViews<CouncilView> tickViews;
RaidInstanceState<RuneList> deathRunes;
RaidCreatureList powerRunes(ULDUAR_IRON_ASSEMBLY_ANCHOR, HALL_LIST_RADIUS, {NPC_IRON_ASSEMBLY_RUNE_OF_POWER});

IronAssemblyTargets FindMembers(PlayerbotAI* botAI)
{
    IronAssemblyTargets members;
    std::pair<uint32, Unit**> const wanted[] = {{NPC_STEELBREAKER, &members.steelbreaker},
                                                {NPC_MOLGEIM, &members.molgeim},
                                                {NPC_BRUNDIR, &members.brundir}};
    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets no los"))
    {
        Unit* unit = botAI->GetUnit(guid);
        for (auto const& [entry, member] : wanted)
            if (unit && !*member && unit->GetEntry() == entry && unit->IsAlive())
                *member = unit;
    }

    return members;
}

CouncilView Look(Player* bot)
{
    CouncilView view;
    view.tank = PlayerbotAI::IsTank(bot);
    view.ranged = !view.tank && PlayerbotAI::IsRanged(bot);
    view.melee = !view.tank && !view.ranged;
    view.heal = PlayerbotAI::IsHeal(bot);

    PlayerbotAI* botAI = AiOf(bot);
    IronAssemblyTargets const members = view.members = FindMembers(botAI);
    view.active = InHall(bot) && std::ranges::any_of(members.All(),
                                                     [](Unit* member) { return member && member->IsInCombat(); });
    view.empowered = IsSteelbreakerEmpowered(botAI, members.steelbreaker, members.molgeim, members.brundir);
    view.brundirLast = members.brundir && members.AliveCount() == 1;
    view.overload = HasEither(members.brundir, SPELL_OVERLOAD_10_MAN, SPELL_OVERLOAD_25_MAN);
    view.tendrils = HasEither(members.brundir, SPELL_LIGHTNING_TENDRILS_10_MAN, SPELL_LIGHTNING_TENDRILS_25_MAN);
    return view;
}

std::optional<Position> Detour(Player* bot, Position const& goal, std::vector<Position> const& runes)
{
    float const fromX = bot->GetPositionX();
    float const fromY = bot->GetPositionY();
    float const dx = goal.GetPositionX() - fromX;
    float const dy = goal.GetPositionY() - fromY;
    float const lengthSq = dx * dx + dy * dy;

    Position const* blocking = nullptr;
    float nearest = 0.0f;
    for (Position const& rune : runes)
    {
        float const share = (rune.GetPositionX() - fromX) * dx + (rune.GetPositionY() - fromY) * dy;
        float const along = lengthSq > 0.0f ? std::clamp(share / lengthSq, 0.0f, 1.0f) : 0.0f;
        if (along <= 0.0f || (blocking && along >= nearest) ||
            rune.GetExactDist2d(fromX + along * dx, fromY + along * dy) >=
                ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS)
            continue;

        blocking = &rune;
        nearest = along;
    }

    if (!blocking)
        return std::nullopt;

    float const step = ULDUAR_IRON_ASSEMBLY_RUNE_DETOUR_STEP;
    float const start = Bearing(*blocking, *bot);
    bool const left = Position::NormalizeOrientation(Bearing(*blocking, goal) - start) <= RAID_PI;
    float const next = left ? std::floor((start + step * 0.25f) / step) + 1.0f
                            : std::ceil((start - step * 0.25f) / step) - 1.0f;

    Position const centre(blocking->GetPositionX(), blocking->GetPositionY(), bot->GetPositionZ());
    return EncounterHelpers::ValidateStaticFloorPoint(
        bot, Ahead(centre, next * step, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE));
}
}

CouncilView& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

void ForgetView(Player* bot) { tickViews.Forget(bot); }

IronAssemblyScan& MemoryOf(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return *AI_VALUE(IronAssemblyScan*, "iron assembly scan");
}

std::vector<Player*> const& Here(Player* bot)
{
    return Once(ViewOf(bot).here,
                [bot]
                {
                    std::vector<Player*> here = Raiders(bot);
                    std::erase_if(here, [bot](Player* member) { return !member->IsInMap(bot); });
                    return here;
                });
}

std::vector<Player*> const& Raid(Player* bot)
{
    return Once(ViewOf(bot).raid, [bot] { return LivingRaiders(bot); });
}

bool InHall(Player* player)
{
    return player->GetExactDist2d(ULDUAR_IRON_ASSEMBLY_ANCHOR) <= ULDUAR_IRON_ASSEMBLY_ARENA_RADIUS &&
           std::fabs(player->GetPositionZ() - ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ()) <=
               ULDUAR_IRON_ASSEMBLY_ARENA_HEIGHT;
}

bool HasEither(Unit const* unit, uint32 first, uint32 second)
{
    return unit && (unit->HasAura(first) || unit->HasAura(second));
}

uint32 PowerLeftMs(Unit const* unit)
{
    for (uint32 spellId : {SPELL_OVERWHELMING_POWER_25_MAN, SPELL_OVERWHELMING_POWER_10_MAN})
        if (Aura const* aura = unit->GetAura(spellId))
            return static_cast<uint32>(std::max(aura->GetDuration(), 1));

    return 0;
}

MemberDesign const* DesignOf(Unit const* boss)
{
    MemberDesign const* const design =
        std::ranges::find(MEMBER_DESIGNS, boss ? boss->GetEntry() : 0, &MemberDesign::entry);
    return design != std::end(MEMBER_DESIGNS) ? design : nullptr;
}

float Bearing(Position const& from, Position const& to)
{
    return std::atan2(to.GetPositionY() - from.GetPositionY(), to.GetPositionX() - from.GetPositionX());
}

float BearingOr(float fallback, Position const& from, Position const& to)
{
    return from.GetExactDist2d(to) < 0.5f ? fallback : Bearing(from, to);
}

Position Ahead(Position const& from, float bearing, float yards)
{
    return Position(from.GetPositionX() + std::cos(bearing) * yards, from.GetPositionY() + std::sin(bearing) * yards,
                    from.GetPositionZ());
}

Position Toward(Position const& from, Position const& to, float yards)
{
    float const share = yards / from.GetExactDist2d(to);
    return Position(from.GetPositionX() + (to.GetPositionX() - from.GetPositionX()) * share,
                    from.GetPositionY() + (to.GetPositionY() - from.GetPositionY()) * share, from.GetPositionZ());
}

Position HallSpot(float bearing, float radius) { return Ahead(ULDUAR_IRON_ASSEMBLY_ANCHOR, bearing, radius); }

Position StackPoint(Player* bot)
{
    return ViewOf(bot).brundirLast
               ? HallSpot(ULDUAR_IRON_ASSEMBLY_BRUNDIR_BEARING, ULDUAR_IRON_ASSEMBLY_BRUNDIR_LAST_STACK_RADIUS)
               : HallSpot(ULDUAR_IRON_ASSEMBLY_STACK_BEARING, ULDUAR_IRON_ASSEMBLY_STACK_RADIUS);
}

bool OnFloor(Player* bot, Position const& spot)
{
    float const floorZ = spot.GetPositionZ();
    float const ground = bot->GetMapWaterOrGroundLevel(spot.GetPositionX(), spot.GetPositionY(), floorZ);
    return ground > INVALID_HEIGHT && std::fabs(ground - floorZ) <= ULDUAR_IRON_ASSEMBLY_FLOOR_TOLERANCE;
}

std::vector<Position> FindRunesOfDeath(Player* from)
{
    auto const sweep = [from](float radius)
    {
        return EncounterHelpers::GetDynamicObjectPositions(from, radius,
                                                           {SPELL_RUNE_OF_DEATH_10_MAN, SPELL_RUNE_OF_DEATH_25_MAN});
    };
    if (!from->GetInstanceId() || !InHall(from))
        return sweep(ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SWEEP_RADIUS);

    RuneList& list = deathRunes.For(from->GetInstanceId());
    if (list.tick != WorldTick())
        list = {WorldTick(), sweep(ULDUAR_IRON_ASSEMBLY_ARENA_RADIUS * 2.0f)};

    std::vector<Position> runes = list.runes;
    std::erase_if(runes, [from](Position const& rune)
                  { return from->GetExactDist2d(rune) > ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SWEEP_RADIUS; });
    return runes;
}

std::vector<Position> const& RunesOfDeath(Player* bot)
{
    return Once(ViewOf(bot).runesOfDeath, [bot] { return FindRunesOfDeath(bot); });
}

std::vector<PowerRune> const& RunesOfPower(Player* bot)
{
    return Once(ViewOf(bot).runesOfPower,
                [bot]
                {
                    std::vector<PowerRune> runes;
                    for (Creature* rune : powerRunes.Near(bot, {NPC_IRON_ASSEMBLY_RUNE_OF_POWER},
                                                          ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SEARCH_RADIUS))
                        if (Aura const* pulse = rune->GetAura(SPELL_RUNE_OF_POWER_PULSE))
                            runes.push_back({rune->GetPosition(), pulse->GetApplyTime()});

                    return runes;
                });
}

float RuneLeftS(time_t laidAt)
{
    return static_cast<float>(static_cast<int64>(laidAt) - GameTime::GetGameTime().count()) +
           ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_LIFETIME_S;
}

bool ClearOf(Position const& spot, std::vector<Position> const& runes, float radius)
{
    return std::ranges::none_of(runes, [&](Position const& rune) { return rune.GetExactDist2d(spot) < radius; });
}

std::optional<Position> RouteStep(Player* bot, Position const& goal)
{
    std::vector<Position> const& runes = RunesOfDeath(bot);
    if (!ClearOf(goal, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return std::nullopt;

    std::optional<Position> const around = Detour(bot, goal, runes);
    if (around && !ClearOf(*around, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return std::nullopt;

    return around.value_or(goal);
}

bool MoveExactly(RaidWalkAction& walker, Player* bot, Position const& spot, MovementPriority priority)
{
    return walker.MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                         false, true, priority, true);
}

bool WalkRoute(RaidWalkAction& walker, Player* bot, Position const& goal, MovementPriority priority)
{
    std::optional<Position> const step = RouteStep(bot, goal);
    return step ? MoveExactly(walker, bot, *step, priority) : walker.LetGo();
}

char const* Castable(Player* bot, std::initializer_list<char const*> spells, Unit* target)
{
    PlayerbotAI* botAI = AiOf(bot);
    auto const spell = std::ranges::find_if(
        spells, [&](char const* name) { return botAI && botAI->CanCastSpell(name, target); });
    return spell != spells.end() ? *spell : nullptr;
}
}

void GatherIronAssemblyTargets(PlayerbotAI* botAI, IronAssemblyTargets& targets)
{
    targets = UldIronAssembly::ViewOf(botAI->GetBot()).members;
}
