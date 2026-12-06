/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyStands.h"

#include "Group.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyNature.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <set>
#include <unordered_set>
#include <vector>

namespace UldIronAssembly
{
namespace
{
bool IronAssemblyOnFloor(Player* bot, float x, float y, float floorZ)
{
    float const ground = bot->GetMapWaterOrGroundLevel(x, y, floorZ);
    return ground > INVALID_HEIGHT && std::fabs(ground - floorZ) <= ULDUAR_IRON_ASSEMBLY_FLOOR_TOLERANCE;
}

struct IronAssemblyRingFloorMemo
{
    uint32 instanceId = 0;
    Position centre;
    float radius = 0.0f;
    std::array<bool, ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES> onFloor{};
};

std::array<bool, ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES> const& IronAssemblyRingOnFloor(Player* bot,
                                                                                         Position const& centre,
                                                                                         float radius)
{
    thread_local IronAssemblyRingFloorMemo memo;
    if (memo.instanceId == bot->GetInstanceId() && memo.radius == radius &&
        memo.centre.GetExactDist2d(centre.GetPositionX(), centre.GetPositionY()) < 0.1f)
        return memo.onFloor;

    memo.instanceId = bot->GetInstanceId();
    memo.centre = centre;
    memo.radius = radius;
    float const sampleStep =
        2.0f * static_cast<float>(M_PI) / static_cast<float>(ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES);
    for (uint8 i = 0; i < ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES; ++i)
    {
        float const bearing = sampleStep * static_cast<float>(i);
        memo.onFloor[i] = IronAssemblyOnFloor(bot, centre.GetPositionX() + std::cos(bearing) * radius,
                                              centre.GetPositionY() + std::sin(bearing) * radius,
                                              centre.GetPositionZ());
    }

    return memo.onFloor;
}
}

bool IronAssemblyTakesRaidSpot(PlayerbotAI* botAI, Player* member)
{
    return member && botAI && PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsTank(member);
}

void EnsureIronAssemblySpreadSlot(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        state.spreadSlots[bot->GetGUID()] = 0;
        return;
    }

    uint32 const instanceId = bot->GetInstanceId();

    std::unordered_set<ObjectGuid> present;
    ObjectGuid natureHunter;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IronAssemblyMemberCounts(member, instanceId) || !IronAssemblyTakesRaidSpot(botAI, member))
            continue;

        present.insert(member->GetGUID());
        if (PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member))
            if (IsIronAssemblyNatureHunter(memberAI))
                natureHunter = member->GetGUID();
    }

    for (auto itr = state.spreadSlots.begin(); itr != state.spreadSlots.end();)
        itr = present.count(itr->first) ? std::next(itr) : state.spreadSlots.erase(itr);

    if (state.spreadSlots.count(bot->GetGUID()))
        return;

    std::set<uint8> taken;
    for (auto const& assignment : state.spreadSlots)
        taken.insert(assignment.second);

    ElectIronAssemblyNatureTotem(state, bot);
    Player* totemShaman = IronAssemblyNatureTotemShaman(botAI);
    ObjectGuid const natureTotem =
        totemShaman && present.count(totemShaman->GetGUID()) ? totemShaman->GetGUID() : ObjectGuid::Empty;

    auto const reservedFor = [&](uint8 slot)
    {
        if (slot == ULDUAR_IRON_ASSEMBLY_NATURE_HUNTER_SLOT)
            return natureHunter;

        return slot == ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_SLOT ? natureTotem : ObjectGuid::Empty;
    };

    for (uint8 slot : {ULDUAR_IRON_ASSEMBLY_NATURE_HUNTER_SLOT, ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_SLOT})
    {
        if (reservedFor(slot) == bot->GetGUID() && !taken.count(slot))
        {
            state.spreadSlots[bot->GetGUID()] = slot;
            return;
        }
    }

    for (uint8 slot = 0; slot < ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS; ++slot)
    {
        ObjectGuid const owner = reservedFor(slot);
        if (!taken.count(slot) && (owner.IsEmpty() || owner == bot->GetGUID()))
        {
            state.spreadSlots[bot->GetGUID()] = slot;
            return;
        }
    }

    state.spreadSlots[bot->GetGUID()] = ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS;
}

enum class IronAssemblyStackShift : uint8
{
    None,
    Rune,
    Overload,
};

struct IronAssemblyStackHazard
{
    Position centre;
    float clearance;
    IronAssemblyStackShift kind;
};

static void GatherIronAssemblyStackHazards(PlayerbotAI* botAI, Position const& stack,
                                           std::vector<IronAssemblyStackHazard>& hazards)
{
    std::vector<Position> const swept = GetIronAssemblyScan(botAI).RunesOfDeath();

    for (Position const& rune : swept)
        if (rune.GetExactDist2d(stack.GetPositionX(), stack.GetPositionY()) <
            ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS)
        {
            hazards.push_back({rune, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE,
                               IronAssemblyStackShift::Rune});
        }

    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    if (brundir && IronAssemblyOverloadActive(brundir))
    {
        hazards.push_back({brundir->GetPosition(), ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE,
                           IronAssemblyStackShift::Overload});
    }
}

static bool IsIronAssemblyStackSpotClear(Position const& spot,
                                         std::vector<IronAssemblyStackHazard> const& hazards)
{
    for (IronAssemblyStackHazard const& hazard : hazards)
        if (hazard.centre.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < hazard.clearance)
            return false;

    return true;
}

static Position DisplaceIronAssemblyStackPoint(PlayerbotAI* botAI, Position const& stack, int8& latch,
                                               IronAssemblyStackShift& shift)
{
    shift = IronAssemblyStackShift::None;

    std::vector<IronAssemblyStackHazard> hazards;
    GatherIronAssemblyStackHazards(botAI, stack, hazards);

    if (IsIronAssemblyStackSpotClear(stack, hazards))
    {
        latch = -1;
        return stack;
    }

    float worst = 0.0f;
    for (IronAssemblyStackHazard const& hazard : hazards)
    {
        float const bite =
            hazard.clearance - hazard.centre.GetExactDist2d(stack.GetPositionX(), stack.GetPositionY());
        if (bite > worst)
        {
            worst = bite;
            shift = hazard.kind;
        }
    }

    if (latch >= 0 && latch < ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) *
                              static_cast<float>(latch) /
                              static_cast<float>(ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS);
        Position const held = IronAssemblyPositionAt(bearing, ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_RADIUS);
        if (IsIronAssemblyStackSpotClear(held, hazards))
            return held;
    }

    Position best;
    float bestTravel = 0.0f;
    int8 bestHeading = -1;
    for (uint8 heading = 0; heading < ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS; ++heading)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(heading) /
                              static_cast<float>(ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS);
        Position const candidate = IronAssemblyPositionAt(bearing, ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_RADIUS);

        if (!IsIronAssemblyStackSpotClear(candidate, hazards))
            continue;

        float const travel = stack.GetExactDist2d(candidate.GetPositionX(), candidate.GetPositionY());
        if (bestHeading < 0 || travel < bestTravel)
        {
            best = candidate;
            bestTravel = travel;
            bestHeading = static_cast<int8>(heading);
        }
    }

    if (bestHeading < 0)
    {
        latch = -1;
        shift = IronAssemblyStackShift::None;
        return stack;
    }

    latch = bestHeading;
    return best;
}

void UpdateIronAssemblyStackShift(IronAssemblyEncounterState& state, PlayerbotAI* botAI)
{
    bool brundirLast = false;
    IronAssemblyStackShift shift = IronAssemblyStackShift::None;
    DisplaceIronAssemblyStackPoint(botAI, IronAssemblyStackPoint(botAI, brundirLast), state.stackShiftHeading, shift);
}

using IronAssemblyRingMask = std::array<bool, ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES>;

static Position IronAssemblyRingPoint(Position const& centre, float radius, float bearing)
{
    return Position(centre.GetPositionX() + std::cos(bearing) * radius,
                    centre.GetPositionY() + std::sin(bearing) * radius, centre.GetPositionZ());
}

static bool LongestIronAssemblyRingGap(IronAssemblyRingMask const& open, uint8& gapStart, uint8& gapLength)
{
    constexpr uint8 samples = ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES;

    uint8 const openCount = static_cast<uint8>(std::count(open.begin(), open.end(), true));
    if (openCount == 0 || openCount == samples)
        return false;

    uint8 origin = 0;
    while (!open[origin])
        ++origin;

    gapStart = 0;
    gapLength = 0;
    uint8 runStart = 0;
    uint8 runLength = 0;
    for (uint8 k = 1; k <= samples; ++k)
    {
        uint8 const i = static_cast<uint8>((origin + k) % samples);
        if (open[i])
        {
            runLength = 0;
            continue;
        }

        if (runLength == 0)
            runStart = i;

        if (++runLength > gapLength)
        {
            gapStart = runStart;
            gapLength = runLength;
        }
    }

    return true;
}

static bool SpreadIronAssemblyRingOver(IronAssemblyRingMask const& open, float& bearing)
{
    uint8 gapStart = 0;
    uint8 gapLength = 0;
    if (!LongestIronAssemblyRingGap(open, gapStart, gapLength))
        return false;

    constexpr uint8 samples = ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES;
    float const sampleStep = 2.0f * static_cast<float>(M_PI) / static_cast<float>(samples);

    std::array<uint8, samples> order{};
    uint8 openCount = 0;
    for (uint8 k = 0; k < samples; ++k)
    {
        uint8 const i = static_cast<uint8>((gapStart + gapLength + k) % samples);
        if (open[i])
            order[openCount++] = i;
    }

    float const cut = sampleStep * (static_cast<float>(gapStart) + (gapLength - 1) * 0.5f);
    float const fromCut = Position::NormalizeOrientation(bearing - cut) / (2.0f * static_cast<float>(M_PI));
    uint8 const rank =
        std::min<uint8>(openCount - 1, static_cast<uint8>(fromCut * static_cast<float>(openCount)));
    bearing = sampleStep * static_cast<float>(order[rank]);
    return true;
}

static bool SqueezeIronAssemblyRing(IronAssemblyRingMask const& clear, float& bearing)
{
    uint8 coveredStart = 0;
    uint8 coveredLength = 0;
    if (!LongestIronAssemblyRingGap(clear, coveredStart, coveredLength))
        return false;

    constexpr uint8 samples = ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES;
    float const sampleStep = 2.0f * static_cast<float>(M_PI) / static_cast<float>(samples);

    float const cut = sampleStep * (static_cast<float>(coveredStart) + (coveredLength - 1) * 0.5f);
    float const arcStart = sampleStep * static_cast<float>(coveredStart + coveredLength);
    float const arcSpan = sampleStep * static_cast<float>(samples - coveredLength - 1);

    float const fromCut = Position::NormalizeOrientation(bearing - cut);
    bearing = arcStart + arcSpan * fromCut / (2.0f * static_cast<float>(M_PI));
    return true;
}

static bool TryGetIronAssemblySoakRune(PlayerbotAI* botAI, Position& rune)
{
    std::vector<Position> const runesOfPower = GetIronAssemblyScan(botAI).RunesOfPower();
    if (runesOfPower.empty())
        return false;

    Position const opening =
        IronAssemblyPositionAt(ULDUAR_IRON_ASSEMBLY_STACK_BEARING, ULDUAR_IRON_ASSEMBLY_STACK_RADIUS);
    std::vector<Position> const runesOfDeath = GetIronAssemblyScan(botAI).RunesOfDeath();

    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    bool const overload = brundir && IronAssemblyOverloadActive(brundir);

    float best = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SOAK_MAX_TRAVEL;
    bool found = false;
    for (Position const& candidate : runesOfPower)
    {
        float const travel = candidate.GetExactDist2d(opening.GetPositionX(), opening.GetPositionY());
        if (travel >= best)
            continue;

        if (!IsIronAssemblyPositionClearOfRunes(candidate, runesOfDeath, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE))
            continue;

        if (overload && brundir->GetExactDist2d(candidate.GetPositionX(), candidate.GetPositionY()) <
                            ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE)
            continue;

        best = travel;
        rune = candidate;
        found = true;
    }

    return found;
}

bool IronAssemblyTakesRuneOfPower(Player* bot)
{
    return bot && !PlayerbotAI::IsHeal(bot) && bot->getClass() != CLASS_HUNTER;
}

bool IronAssemblyOnRuneOfPower(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!IronAssemblyTakesRuneOfPower(bot) || !IronAssemblyTakesRaidSpot(botAI, bot) ||
        !IronAssemblyFormationActive(botAI) || IsSteelbreakerEmpowered(botAI))
        return false;

    Position rune;
    return TryGetIronAssemblySoakRune(botAI, rune);
}

static bool DeriveIronAssemblyRaidSpot(PlayerbotAI* botAI, Player* bot, Position& position, float& tolerance)
{
    bool brundirLast = false;
    Position const opening = IronAssemblyStackPoint(botAI, brundirLast);

    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    int8 latch = state ? state->stackShiftHeading : -1;
    IronAssemblyStackShift shift = IronAssemblyStackShift::None;
    Position const stack = DisplaceIronAssemblyStackPoint(botAI, opening, latch, shift);

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    if (!IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
    {
        Position rune;
        if (IronAssemblyTakesRuneOfPower(bot) && TryGetIronAssemblySoakRune(botAI, rune))
        {
            position = rune;
            tolerance = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SLOT_TOLERANCE;
            return true;
        }

        position = stack;
        return true;
    }

    uint8 slot = ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS;
    if (state)
        if (auto const assignment = state->spreadSlots.find(bot->GetGUID()); assignment != state->spreadSlots.end())
            slot = assignment->second;

    if (slot >= ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS)
    {
        position = stack;
        return true;
    }

    float bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(slot) /
                    static_cast<float>(ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS);

    Position steelbreakerSpot;
    if (!TryGetIronAssemblyBossTankSpot(botAI, targets.steelbreaker, steelbreakerSpot))
    {
        position = IronAssemblyRingPoint(stack, ULDUAR_IRON_ASSEMBLY_SPREAD_RING_RADIUS, bearing);
        return true;
    }

    float const ringRadius = ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS;
    IronAssemblyRingMask const onFloor = IronAssemblyRingOnFloor(bot, steelbreakerSpot, ringRadius);
    std::vector<Position> const runes = GetIronAssemblyScan(botAI).RunesOfDeath();

    float const sampleStep =
        2.0f * static_cast<float>(M_PI) / static_cast<float>(ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES);
    IronAssemblyRingMask clear{};
    bool floorCut = false;
    for (uint8 i = 0; i < ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES; ++i)
    {
        Position const point = IronAssemblyRingPoint(steelbreakerSpot, ringRadius, sampleStep * static_cast<float>(i));
        clear[i] = onFloor[i] &&
                   IsIronAssemblyPositionClearOfRunes(point, runes, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE);
        floorCut = floorCut || !onFloor[i];
    }

    if (!floorCut)
        SqueezeIronAssemblyRing(clear, bearing);
    else if (!SpreadIronAssemblyRingOver(clear, bearing) && !SpreadIronAssemblyRingOver(onFloor, bearing))
    {
        position = stack;
        return true;
    }

    position = IronAssemblyRingPoint(steelbreakerSpot, ringRadius, bearing);
    return true;
}

bool TryGetIronAssemblyRaidSpot(PlayerbotAI* botAI, Player* bot, Position& position, float* tolerance)
{
    if (!IronAssemblyTakesRaidSpot(botAI, bot))
        return false;

    float spotTolerance = ULDUAR_IRON_ASSEMBLY_SLOT_TOLERANCE;
    bool const found = DeriveIronAssemblyRaidSpot(botAI, bot, position, spotTolerance);
    if (tolerance)
        *tolerance = spotTolerance;

    return found;
}

static bool DeriveIronAssemblyMeleeRuneSpot(PlayerbotAI* botAI, Player* bot, Position& spot)
{
    Unit* focus = IronAssemblyFocusTarget(botAI);
    Position rune;
    if (!focus || !TryGetIronAssemblyBossRuneOfPower(botAI, focus, rune))
        return false;

    float const dx = focus->GetPositionX() - rune.GetPositionX();
    float const dy = focus->GetPositionY() - rune.GetPositionY();
    float const offset = std::sqrt(dx * dx + dy * dy);
    if (offset < 0.5f)
        return false;

    float const reach = bot->GetMeleeRange(focus) - 1.0f;
    float const depth = std::clamp(offset - reach + 0.5f, ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH,
                                   ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH_MAX);
    spot = Position(rune.GetPositionX() + dx / offset * depth, rune.GetPositionY() + dy / offset * depth,
                    rune.GetPositionZ());

    if (focus->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) > reach)
        return false;

    std::vector<Position> const runesOfDeath = GetIronAssemblyScan(botAI).RunesOfDeath();
    if (!IsIronAssemblyPositionClearOfRunes(spot, runesOfDeath, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE))
        return false;

    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    if (brundir && (IronAssemblyOverloadActive(brundir) || IronAssemblyTendrilsActive(brundir)))
        return false;

    float const fromRune = bot->GetExactDist2d(rune.GetPositionX(), rune.GetPositionY());
    if (fromRune <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_HOLD && bot->IsWithinMeleeRange(focus))
        return false;

    return true;
}

bool TryGetIronAssemblyMeleeRuneSpot(PlayerbotAI* botAI, Player* bot, Position& spot)
{
    if (!botAI || !bot || PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot))
        return false;

    return DeriveIronAssemblyMeleeRuneSpot(botAI, bot, spot);
}

bool IsIronAssemblyMeleeRuneDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IronAssemblyFormationActive(botAI))
        return false;

    Position spot;
    return TryGetIronAssemblyMeleeRuneSpot(botAI, bot, spot);
}

bool IsIronAssemblyRaidPositionDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IronAssemblyFormationActive(botAI))
        return false;

    Position spot;
    return TryGetIronAssemblyRaidSpot(botAI, bot, spot);
}
}
