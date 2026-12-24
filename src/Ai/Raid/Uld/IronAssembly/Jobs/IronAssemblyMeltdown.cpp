/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyMeltdown.h"

#include "EncounterHelpers.h"
#include "Group.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace EncounterHelpers;

namespace UldIronAssembly
{
namespace
{
struct IronAssemblyBlowingCarrierMemo
{
    uint32 instanceId = 0;
    ObjectGuid group;
    ObjectGuid steelbreaker;
    uint32 atMs = 0;
    ObjectGuid carrier;
};

Player* IronAssemblyBlowingCarrier(Player* bot, Unit* steelbreaker)
{
    thread_local IronAssemblyBlowingCarrierMemo memo;
    Group* group = bot->GetGroup();
    ObjectGuid const groupGuid = group ? group->GetGUID() : ObjectGuid::Empty;
    if (memo.instanceId != bot->GetInstanceId() || memo.group != groupGuid ||
        memo.steelbreaker != steelbreaker->GetGUID())
    {
        memo.instanceId = bot->GetInstanceId();
        memo.group = groupGuid;
        memo.steelbreaker = steelbreaker->GetGUID();
        memo.atMs = 0;
    }

    if (!FreshThisTick(memo.atMs))
    {
        memo.carrier = ObjectGuid::Empty;
        float nearest = 0.0f;
        uint32 const instanceId = bot->GetInstanceId();
        for (GroupReference* ref = group ? group->GetFirstMember() : nullptr; ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!IronAssemblyMemberCounts(member, instanceId))
                continue;

            uint32 const left = IronAssemblyOverwhelmingPowerLeftMs(member);
            if (!left || left > ULDUAR_IRON_ASSEMBLY_MELTDOWN_STEP_OUT_MS)
                continue;

            float const distance = member->GetExactDist2d(steelbreaker);
            if (memo.carrier.IsEmpty() || distance < nearest)
            {
                memo.carrier = member->GetGUID();
                nearest = distance;
            }
        }
    }

    return memo.carrier.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, memo.carrier);
}
}

Position IronAssemblyMeltdownPoint()
{
    return IronAssemblyPositionAt(ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_BEARING,
                                  ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_RADIUS);
}

static bool IronAssemblyWillBoost(Player* bot, float walk)
{
    return walk > ULDUAR_IRON_ASSEMBLY_NITRO_MIN_WALK && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) &&
           NitroBoostsReady(bot);
}

bool IronAssemblyUseNitroBoosts(Player* bot, float walk)
{
    if (!bot || !IronAssemblyWillBoost(bot, walk))
        return false;

    bot->CastStop();
    return UseNitroBoosts(bot);
}

static uint32 IronAssemblyWalkMs(Player* bot, float walk)
{
    float const speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
    if (!IronAssemblyWillBoost(bot, walk))
        return static_cast<uint32>(walk / speed * IN_MILLISECONDS);

    float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
    float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    if (walk <= boosted)
        return static_cast<uint32>(walk / fast * IN_MILLISECONDS);

    return NITRO_BOOSTS_DURATION_MS + static_cast<uint32>((walk - boosted) / speed * IN_MILLISECONDS);
}

bool IronAssemblyMeltdownRunner(Player* member, Unit* steelbreaker)
{
    if (!member || !IronAssemblySwappedOut(member, steelbreaker))
        return false;

    IronAssemblyEncounterState const* state = IronAssemblyStateOf(member);
    return state && state->meltdownRunners.count(member->GetGUID());
}

void UpdateIronAssemblyMeltdownRunner(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot,
                                      IronAssemblyTargets const& targets)
{
    uint32 const left = IronAssemblyOverwhelmingPowerLeftMs(bot);
    if (!left)
    {
        state.meltdownRunners.erase(bot->GetGUID());
        return;
    }

    if (state.meltdownRunners.count(bot->GetGUID()) ||
        !IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir) ||
        !IronAssemblySwappedOut(bot, targets.steelbreaker))
        return;

    Position const point = IronAssemblyMeltdownPoint();
    float const distance = bot->GetExactDist2d(point.GetPositionX(), point.GetPositionY());
    if (IronAssemblyWalkMs(bot, distance) + ULDUAR_IRON_ASSEMBLY_MELTDOWN_WALK_SLACK_MS <= left)
        state.meltdownRunners.insert(bot->GetGUID());
}

static IronAssemblyMeltdownRole DeriveIronAssemblyMeltdownRole(PlayerbotAI* botAI, Player* bot)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    Unit* steelbreaker = targets.steelbreaker;

    uint32 const left = IronAssemblyOverwhelmingPowerLeftMs(bot);
    if (!IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
        return IronAssemblyMeltdownRole::None;

    if (left)
    {
        if (IronAssemblySwappedOut(bot, steelbreaker))
        {
            Position const point = IronAssemblyMeltdownPoint();
            float const distance = bot->GetExactDist2d(point.GetPositionX(), point.GetPositionY());

            if (!IronAssemblyMeltdownRunner(bot, steelbreaker))
            {
                uint32 const walkMs = IronAssemblyWalkMs(bot, distance) + ULDUAR_IRON_ASSEMBLY_MELTDOWN_WALK_SLACK_MS;
                if (walkMs > left)
                    return IronAssemblyMeltdownRole::Late;
            }

            return distance <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_TOLERANCE ? IronAssemblyMeltdownRole::Parked
                                                                              : IronAssemblyMeltdownRole::Run;
        }

        if (left <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS)
        {
            std::vector<Player*> tanks;
            GatherIronAssemblyTanks(botAI, bot, tanks);
            if (tanks.size() < 2)
                return IronAssemblyMeltdownRole::NoPartner;
        }

        return IronAssemblyMeltdownRole::Hold;
    }

    if (!steelbreaker || IronAssemblyAssignedBoss(botAI, bot) != steelbreaker)
        return IronAssemblyMeltdownRole::None;

    Unit* const victim = steelbreaker->GetVictim();
    Player* const holder = victim ? victim->ToPlayer() : nullptr;
    if (!holder || holder == bot || holder->GetGroup() != bot->GetGroup() || !PlayerbotAI::IsTank(holder))
        return IronAssemblyMeltdownRole::None;

    uint32 const holderLeft = IronAssemblyOverwhelmingPowerLeftMs(holder);
    return holderLeft && holderLeft <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS ? IronAssemblyMeltdownRole::Taunt
                                                                                  : IronAssemblyMeltdownRole::None;
}

IronAssemblyMeltdownRole IronAssemblyMeltdownRoleFor(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !PlayerbotAI::IsTank(bot) || !IronAssemblyFormationActive(botAI))
        return IronAssemblyMeltdownRole::None;

    IronAssemblyMeltdownRole const role = DeriveIronAssemblyMeltdownRole(botAI, bot);

    return role;
}

bool IronAssemblyMeltdownMeleeWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsRanged(bot) || !IronAssemblyFormationActive(botAI))
        return false;

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    if (!targets.steelbreaker ||
        !IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
        return false;

    Player* carrier = IronAssemblyBlowingCarrier(bot, targets.steelbreaker);
    return carrier && carrier != bot &&
           carrier->GetExactDist2d(targets.steelbreaker) <
               ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE + bot->GetMeleeRange(targets.steelbreaker);
}

static bool DeriveIronAssemblyMeltdownStepOut(PlayerbotAI* botAI, Player* bot, Position& spot)
{
    Unit* steelbreaker =
        IronAssemblyMeltdownMeleeWindow(botAI) ? GetIronAssemblyMember(botAI, NPC_STEELBREAKER) : nullptr;
    Player* carrier = steelbreaker ? IronAssemblyBlowingCarrier(bot, steelbreaker) : nullptr;
    if (!carrier)
        return false;

    if (bot->GetExactDist(carrier) >= ULDUAR_IRON_ASSEMBLY_MELTDOWN_DANGER_RADIUS)
        return false;

    float const dx = steelbreaker->GetPositionX() - carrier->GetPositionX();
    float const dy = steelbreaker->GetPositionY() - carrier->GetPositionY();
    float const apart = std::sqrt(dx * dx + dy * dy);
    float const bearing =
        apart < 0.5f ? steelbreaker->GetOrientation() + static_cast<float>(M_PI) : std::atan2(dy, dx);
    float const inReach = bot->GetMeleeRange(steelbreaker) - 1.0f;
    float const radius = std::max(inReach, ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE - apart);

    spot = Position(steelbreaker->GetPositionX() + std::cos(bearing) * radius,
                    steelbreaker->GetPositionY() + std::sin(bearing) * radius, steelbreaker->GetPositionZ());

    Position designed;
    float designedBearing = 0.0f;
    if (IronAssemblyDesignedTankSpot(steelbreaker, designed, designedBearing))
    {
        float const ox = spot.GetPositionX() - designed.GetPositionX();
        float const oy = spot.GetPositionY() - designed.GetPositionY();
        float const off = std::sqrt(ox * ox + oy * oy);
        if (off > ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS)
        {
            float const scale = ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS / off;
            spot = Position(designed.GetPositionX() + ox * scale, designed.GetPositionY() + oy * scale,
                            spot.GetPositionZ());
        }
    }

    return true;
}

bool TryGetIronAssemblyMeltdownStepOut(PlayerbotAI* botAI, Player* bot, Position& spot)
{
    if (!botAI || !bot || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsRanged(bot))
        return false;

    return DeriveIronAssemblyMeltdownStepOut(botAI, bot, spot);
}
}
