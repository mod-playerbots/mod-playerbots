/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyStands.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyHazards.h"
#include "IronAssemblyLastRune.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyNature.h"
#include "IronAssemblySettle.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include <algorithm>
#include <array>
#include <set>

namespace UldIronAssembly
{
namespace
{
constexpr uint8 RING_SAMPLES = ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES;
constexpr float RING_STEP = 2.0f * RAID_PI / RING_SAMPLES;
constexpr float RING_RADIUS = ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS;

using RingMask = std::array<bool, RING_SAMPLES>;

struct RingFloorMemo
{
    uint32 instanceId = 0;
    Position centre;
    RingMask onFloor{};
};

RingMask const& RingOnFloor(Player* bot, Position const& centre)
{
    thread_local RingFloorMemo memo;
    if (memo.instanceId == bot->GetInstanceId() && memo.centre.GetExactDist2d(centre) < 0.1f)
        return memo.onFloor;

    memo.instanceId = bot->GetInstanceId();
    memo.centre = centre;
    for (uint8 i = 0; i < RING_SAMPLES; ++i)
        memo.onFloor[i] = OnFloor(bot, Ahead(centre, RING_STEP * i, RING_RADIUS));

    return memo.onFloor;
}

struct RingGap
{
    uint8 start = 0;
    uint8 length = 0;

    float Middle() const { return RING_STEP * (start + (length - 1) * 0.5f); }
    float TurnFrom(float bearing) const
    {
        return Position::NormalizeOrientation(bearing - Middle()) / (2.0f * RAID_PI);
    }
};

std::optional<RingGap> LongestGap(RingMask const& open)
{
    auto const count = std::ranges::count(open, true);
    if (count == 0 || count == RING_SAMPLES)
        return std::nullopt;

    std::size_t const origin = std::ranges::find(open, true) - open.begin();
    RingGap longest;
    RingGap run;
    for (uint8 k = 1; k <= RING_SAMPLES; ++k)
    {
        uint8 const i = static_cast<uint8>((origin + k) % RING_SAMPLES);
        if (open[i])
        {
            run.length = 0;
            continue;
        }

        if (!run.length)
            run.start = i;

        if (++run.length > longest.length)
            longest = run;
    }

    return longest;
}

bool SpreadOver(RingMask const& open, float& bearing)
{
    std::optional<RingGap> const gap = LongestGap(open);
    if (!gap)
        return false;

    std::vector<uint8> order;
    for (uint8 k = 0; k < RING_SAMPLES; ++k)
        if (uint8 const i = static_cast<uint8>((gap->start + gap->length + k) % RING_SAMPLES); open[i])
            order.push_back(i);

    std::size_t const rank = static_cast<std::size_t>(gap->TurnFrom(bearing) * static_cast<float>(order.size()));
    bearing = RING_STEP * order[std::min(rank, order.size() - 1)];
    return true;
}

void SqueezeOver(RingMask const& clear, float& bearing)
{
    if (std::optional<RingGap> const gap = LongestGap(clear))
        bearing = RING_STEP * (gap->start + gap->length) +
                  RING_STEP * (RING_SAMPLES - gap->length - 1) * gap->TurnFrom(bearing);
}

struct StackHazard
{
    Position centre;
    float clearance;

    bool Reaches(Position const& spot) const { return centre.GetExactDist2d(spot) < clearance; }
};

StackSpot FindStack(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    Position const stack = StackPoint(bot);
    std::vector<StackHazard> hazards;
    for (Position const& rune : RunesOfDeath(bot))
        if (rune.GetExactDist2d(stack) < ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS)
            hazards.push_back({rune, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE});

    if (view.overload)
        hazards.push_back({view.members.brundir->GetPosition(), ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE});

    auto const clear = [&](Position const& spot)
    { return std::ranges::none_of(hazards, [&](StackHazard const& hazard) { return hazard.Reaches(spot); }); };
    if (clear(stack))
        return {stack};

    auto const at = [](int8 heading)
    {
        return HallSpot(2.0f * RAID_PI * heading / ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS,
                        ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_RADIUS);
    };
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    int8 heading = state ? state->stackShiftHeading : -1;
    if (heading < 0 || !clear(at(heading)))
    {
        heading = -1;
        for (int8 other = 0; other < ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS; ++other)
            if (clear(at(other)) &&
                (heading < 0 || stack.GetExactDist2d(at(other)) < stack.GetExactDist2d(at(heading))))
                heading = other;
    }

    return heading < 0 ? StackSpot{stack} : StackSpot{at(heading), heading};
}

bool PlaceSoakStand(Player* bot, SoakRune& soak)
{
    std::vector<Position> const& runesOfDeath = RunesOfDeath(bot);
    auto const nearest = std::ranges::min_element(
        runesOfDeath, {}, [&](Position const& death) { return death.GetExactDist2d(soak.centre); });
    float const gap = nearest != runesOfDeath.end() ? nearest->GetExactDist2d(soak.centre)
                                                    : ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE;
    if (gap >= ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE)
        return true;

    if (gap < ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MIN_FROM_DEATH)
        return false;

    float const shift = ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE - gap;
    soak.stand = Toward(soak.centre, *nearest, -shift);
    soak.tolerance = std::min(soak.tolerance, (ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_RADIUS - shift) * 0.5f);
    return ClearOf(soak.stand, runesOfDeath, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS) &&
           OnFloor(bot, soak.stand);
}

bool PlaceOnRune(Player* bot, SoakRune& soak)
{
    CouncilView const& view = ViewOf(bot);
    Unit* brundir = view.members.brundir;
    Position const opening = HallSpot(ULDUAR_IRON_ASSEMBLY_STACK_BEARING, ULDUAR_IRON_ASSEMBLY_STACK_RADIUS);
    if (brundir && soak.centre.GetExactDist2d(opening) >= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SOAK_MAX_TRAVEL)
        return false;

    if (!PlaceSoakStand(bot, soak) ||
        (view.overload && brundir->GetExactDist2d(soak.stand) < ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE))
        return false;

    std::optional<Position> const healers = MiddleOf(bot, true);
    return !healers || healers->GetExactDist2d(soak.stand) <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_HEALER_REACH;
}

SoakRune FindSoakRune(Player* bot)
{
    std::vector<SoakRune> soaks;
    for (PowerRune const& rune : RunesOfPower(bot))
    {
        SoakRune soak;
        soak.centre = soak.stand = rune.centre;
        soak.leftS = RuneLeftS(rune.laidAt);
        soak.refused = !PlaceOnRune(bot, soak);
        soaks.push_back(soak);
    }

    auto const best = std::ranges::min_element(
        soaks, {}, [](SoakRune const& soak) { return std::pair(soak.refused, -soak.leftS); });
    return best != soaks.end() ? *best : SoakRune();
}

bool WorthStanding(Player* bot, SoakRune const& soak, Position const& stand)
{
    return bot->GetExactDist2d(soak.centre) <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_RADIUS ||
           RuneRepaysWalk(bot, soak, bot->GetExactDist2d(stand));
}

SoakRune const* CasterRune(Player* bot)
{
    SoakRune const& soak = SoakRuneOf(bot);
    return !soak.refused && RuneReachesFocus(bot, soak) && WorthStanding(bot, soak, soak.stand) ? &soak : nullptr;
}

std::optional<Position> HunterEdge(Player* bot, Unit* boss, Position const& rune, bool mayStepOff)
{
    float const gap = boss->GetExactDist2d(rune);
    if (gap < 0.5f)
        return std::nullopt;

    float const shot = ULDUAR_IRON_ASSEMBLY_HUNTER_MIN_RANGE + boss->GetCombatReach() + bot->GetCombatReach() +
                       ULDUAR_IRON_ASSEMBLY_HUNTER_RANGE_MARGIN;
    float const depth = std::max(ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_DEPTH, shot - gap);
    if (!mayStepOff && depth > ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_DEPTH_MAX)
        return std::nullopt;

    Position const edge = Toward(rune, *boss, -depth);
    if (!ClearOf(edge, RunesOfDeath(bot), ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return std::nullopt;

    return edge;
}

std::optional<CouncilSpot> HunterSoak(Player* bot)
{
    Unit* focus = FocusOf(bot);
    SoakRune const* soak = focus && focus->GetEntry() == NPC_MOLGEIM ? CasterRune(bot) : nullptr;
    std::optional<Position> const edge = soak ? HunterEdge(bot, focus, soak->centre, false) : std::nullopt;
    if (!edge || (bot->GetExactDist2d(soak->centre) > ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_RADIUS &&
                  (focus->isMoving() ||
                   focus->GetExactDist2d(soak->centre) >
                       ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET + ULDUAR_IRON_ASSEMBLY_RUNE_PULL_DONE)))
        return std::nullopt;

    return CouncilSpot{*edge, ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_TOLERANCE, true};
}

std::optional<CouncilSpot> HeldRuneSpot(Player* bot, float& tolerance)
{
    IronAssemblyLastRune const* held = HeldRune(bot);
    Unit* steelbreaker = ViewOf(bot).members.steelbreaker;
    if (!held || steelbreaker->GetExactDist2d(held->rune) >
                     sPlayerbotAIConfig.SpellDistance + steelbreaker->GetCombatReach())
        return std::nullopt;

    SoakRune soak;
    soak.centre = soak.stand = held->rune;
    soak.leftS = RuneLeftS(held->laidAt);
    if (soak.leftS <= 0.0f || !PlaceSoakStand(bot, soak))
        return std::nullopt;

    bool const hunter = bot->getClass() == CLASS_HUNTER;
    tolerance = hunter ? ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_TOLERANCE : soak.tolerance;
    std::optional<Position> const stand =
        hunter ? HunterEdge(bot, steelbreaker, held->rune, true) : std::optional(soak.stand);
    if (!stand || (hunter && !OnFloor(bot, *stand)) || !WorthStanding(bot, soak, *stand))
        return std::nullopt;

    return CouncilSpot{*stand, tolerance, true};
}

std::optional<CouncilSpot> RuneSpot(Player* bot, float& ringTolerance)
{
    CouncilView const& view = ViewOf(bot);
    if (view.heal)
        return std::nullopt;

    if (view.empowered)
        return HeldRuneSpot(bot, ringTolerance);

    if (bot->getClass() == CLASS_HUNTER)
        return HunterSoak(bot);

    SoakRune const* soak = CasterRune(bot);
    return soak ? std::optional(CouncilSpot{soak->stand, soak->tolerance, true}) : std::nullopt;
}

std::optional<CouncilSpot> SettledSpot(Player* bot)
{
    StackSpot const& stack = StackOf(bot);
    if (!OpensOnStack(bot, stack.at))
    {
        IronAssemblyStand const& stand = SettleCaster(bot);
        if (stand.state == IronAssemblyStandState::Walk)
            return CouncilSpot{stand.goal, 0.0f};

        if (stand.state == IronAssemblyStandState::Hold)
            return std::nullopt;
    }

    return CouncilSpot{stack.at, ULDUAR_IRON_ASSEMBLY_SLOT_TOLERANCE};
}

std::optional<CouncilSpot> SpreadSpot(Player* bot, float tolerance)
{
    if (HealerWaits(bot))
        return std::nullopt;

    uint8 slot = ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS;
    if (IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot))
        if (auto const held = state->spreadSlots.find(bot->GetGUID()); held != state->spreadSlots.end())
            slot = held->second;

    CouncilSpot spot{StackOf(bot).at, tolerance};
    if (slot >= ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS && !HeldRune(bot))
        return spot;

    Position const centre = *BossTankSpot(bot, ViewOf(bot).members.steelbreaker);
    RingMask const& onFloor = RingOnFloor(bot, centre);
    RingMask clear{};
    for (uint8 i = 0; i < RING_SAMPLES; ++i)
        clear[i] = onFloor[i] && ClearOf(Ahead(centre, RING_STEP * i, RING_RADIUS), RunesOfDeath(bot),
                                         ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE);

    float bearing = 2.0f * RAID_PI * slot / ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS;
    if (std::ranges::count(onFloor, true) == RING_SAMPLES)
        SqueezeOver(clear, bearing);
    else if (!SpreadOver(clear, bearing) && !SpreadOver(onFloor, bearing))
        return spot;

    spot.at = Ahead(centre, bearing, RING_RADIUS);
    return spot;
}

std::optional<CouncilSpot> FindRaidSpot(Player* bot)
{
    float ringTolerance = ULDUAR_IRON_ASSEMBLY_SLOT_TOLERANCE;
    if (std::optional<CouncilSpot> const spot = RuneSpot(bot, ringTolerance))
        return spot;

    return ViewOf(bot).empowered ? SpreadSpot(bot, ringTolerance) : SettledSpot(bot);
}
}

std::optional<Position> MiddleOf(Player* bot, bool healersOnly)
{
    float x = 0.0f;
    float y = 0.0f;
    uint32 count = 0;
    for (Player* member : Raid(bot))
    {
        if (!InHall(member) || !PlayerbotAI::IsRanged(member) || PlayerbotAI::IsTank(member) ||
            (healersOnly && !PlayerbotAI::IsHeal(member)))
            continue;

        x += member->GetPositionX();
        y += member->GetPositionY();
        ++count;
    }

    return count ? std::optional(Position(x / count, y / count, ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ()))
                 : std::nullopt;
}

bool FillsRing(Player* bot, Position const& centre)
{
    return std::ranges::count(RingOnFloor(bot, centre), true) >= ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MIN_RING;
}

SoakRune const& SoakRuneOf(Player* bot)
{
    return Once(ViewOf(bot).soakRune, [bot] { return FindSoakRune(bot); });
}

StackSpot const& StackOf(Player* bot)
{
    return Once(ViewOf(bot).stack, [bot] { return FindStack(bot); });
}

void EnsureSpreadSlot(IronAssemblyEncounterState& state, Player* bot)
{
    ObjectGuid const guid = bot->GetGUID();
    if (!bot->GetGroup())
    {
        state.spreadSlots[guid] = 0;
        return;
    }

    std::set<ObjectGuid> present;
    ObjectGuid natureHunter;
    for (Player* member : Raid(bot))
    {
        if (!PlayerbotAI::IsRanged(member) || PlayerbotAI::IsTank(member))
            continue;

        present.insert(member->GetGUID());
        if (NatureHunter(AiOf(member)))
            natureHunter = member->GetGUID();
    }

    for (auto itr = state.spreadSlots.begin(); itr != state.spreadSlots.end();)
        itr = present.count(itr->first) ? std::next(itr) : state.spreadSlots.erase(itr);

    if (state.spreadSlots.count(guid))
        return;

    std::set<uint8> taken;
    for (auto const& [holder, slot] : state.spreadSlots)
        taken.insert(slot);

    ElectNatureTotem(state, bot);
    Player* shaman = NatureTotemShaman(bot);
    ObjectGuid const natureTotem = shaman && present.count(shaman->GetGUID()) ? shaman->GetGUID() : ObjectGuid::Empty;

    uint8 pick = ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS;
    for (uint8 slot = 0; slot < ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS; ++slot)
    {
        ObjectGuid const owner = slot == ULDUAR_IRON_ASSEMBLY_NATURE_HUNTER_SLOT  ? natureHunter
                                 : slot == ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_SLOT ? natureTotem
                                                                                  : ObjectGuid::Empty;
        if (taken.count(slot) || (owner && owner != guid))
            continue;

        if (owner == guid || pick == ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS)
            pick = slot;

        if (owner == guid)
            break;
    }

    state.spreadSlots[guid] = pick;
}

std::optional<CouncilSpot> const& RaidSpotOf(Player* bot)
{
    CouncilView& view = ViewOf(bot);
    return Once(view.raidSpot, [&] { return view.ranged ? FindRaidSpot(bot) : std::nullopt; });
}

bool RaidSpotDue(Player* bot) { return ViewOf(bot).active && RaidSpotOf(bot); }

bool WalkToRaidSpot(RaidWalkAction& walker, Player* bot)
{
    if (InOverload(bot))
        return walker.LetGo();

    bool& reached = MemoryOf(bot).raidSpotReached;
    std::optional<CouncilSpot> const& spot = RaidSpotOf(bot);
    float const distance = spot ? bot->GetExactDist2d(spot->at) : 0.0f;
    reached = spot && distance <= (reached ? spot->tolerance * 2.0f : spot->tolerance);
    std::optional<Position> const step = spot && !reached ? RouteStep(bot, spot->at) : std::nullopt;
    if (!step)
        return walker.LetGo();

    if (ViewOf(bot).empowered)
        BoostWalk(bot, distance);

    return MoveExactly(walker, bot, *step);
}

bool OnRuneOfPower(Player* bot) { return RaidSpotDue(bot) && RaidSpotOf(bot)->onRune; }

bool CasterWalking(Player* bot)
{
    if (ViewOf(bot).empowered || !RaidSpotDue(bot))
        return false;

    std::optional<CouncilSpot> const& spot = RaidSpotOf(bot);
    return bot->GetExactDist2d(spot->at) > spot->tolerance && RouteStep(bot, spot->at);
}

bool OnMeleeRune(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    Unit* focus = view.melee && view.active ? FocusOf(bot) : nullptr;
    std::optional<Position> const rune = focus ? BossRuneOfPower(bot, focus) : std::nullopt;
    return rune && bot->GetExactDist2d(*rune) <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_HOLD;
}

bool BehindMeetsRuneOfDeath(Player* bot)
{
    Unit* target = RunesOfDeath(bot).empty() ? nullptr : CurrentTargetOf(bot);
    if (!target)
        return false;

    Point const at = SetBehindSpot(bot, target);
    Position const behind(at.x, at.y, target->GetPositionZ());
    std::optional<Position> const step = RouteStep(bot, behind);
    return !step || step->GetExactDist2d(behind) > 0.1f;
}

std::optional<Position> MeleeRuneSpot(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.melee || !view.active)
        return std::nullopt;

    Unit* focus = FocusOf(bot);
    std::optional<Position> const rune = focus ? BossRuneOfPower(bot, focus) : std::nullopt;
    float const offset = rune ? focus->GetExactDist2d(*rune) : 0.0f;
    if (offset < 0.5f)
        return std::nullopt;

    float const reach = bot->GetMeleeRange(focus) - 1.0f;
    Position const spot = Toward(*rune, *focus,
                                 std::clamp(offset - reach + 0.5f, ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH,
                                            ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH_MAX));
    if (focus->GetExactDist2d(spot) > reach || view.overload || view.tendrils ||
        !ClearOf(spot, RunesOfDeath(bot), ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS))
        return std::nullopt;

    bool const there =
        bot->GetExactDist2d(*rune) <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_HOLD && bot->IsWithinMeleeRange(focus);
    return there ? std::nullopt : std::optional(spot);
}

bool WalkToMeleeRune(RaidWalkAction& walker, Player* bot)
{
    std::optional<Position> const spot = MeleeRuneSpot(bot);
    return spot ? WalkRoute(walker, bot, *spot) : walker.LetGo();
}
}
