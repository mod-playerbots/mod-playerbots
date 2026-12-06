/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyTanks.h"

#include "Group.h"
#include "IronAssemblyFocus.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>

namespace UldIronAssembly
{
namespace
{
void GatherIronAssemblyTankOrder(IronAssemblyTargets const& targets, std::vector<Unit*>& bosses)
{
    if (targets.brundir)
        bosses.push_back(targets.brundir);
    if (targets.steelbreaker)
        bosses.push_back(targets.steelbreaker);
    if (targets.molgeim)
        bosses.push_back(targets.molgeim);
}
}

void GatherIronAssemblyTanks(PlayerbotAI* botAI, Player* bot, std::vector<Player*>& tanks)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint32 const instanceId = bot->GetInstanceId();
    Unit* steelbreaker = GetIronAssemblyMember(botAI, NPC_STEELBREAKER);

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (IronAssemblyMemberCounts(member, instanceId) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsTank(member) && !IronAssemblySwappedOut(member, steelbreaker))
            tanks.push_back(member);
    }

    std::sort(tanks.begin(), tanks.end(),
              [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
}

static Unit* DeriveIronAssemblyAssignedBoss(PlayerbotAI* botAI, Player* bot)
{
    std::vector<Player*> tanks;
    GatherIronAssemblyTanks(botAI, bot, tanks);

    size_t rank = tanks.size();
    for (size_t i = 0; i < tanks.size(); ++i)
        if (tanks[i] == bot)
            rank = i;

    if (rank >= tanks.size())
        return nullptr;

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    if (IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir) &&
        targets.steelbreaker)
    {
        if (rank < 2)
            return targets.steelbreaker;

        return nullptr;
    }

    std::vector<Unit*> bosses;
    GatherIronAssemblyTankOrder(targets, bosses);
    if (bosses.empty())
        return nullptr;

    if (tanks.size() == 2 && bosses.size() > 2 && rank == 1)
    {
        Unit* focus = IronAssemblyFocusTarget(botAI);
        if (focus && focus != targets.brundir)
            return focus;
    }

    if (rank >= bosses.size())
        return nullptr;

    return bosses[rank];
}

Unit* IronAssemblyAssignedBoss(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !PlayerbotAI::IsTank(bot))
        return nullptr;

    return DeriveIronAssemblyAssignedBoss(botAI, bot);
}

Unit* IronAssemblyUnheldMemberToTaunt(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !PlayerbotAI::IsTank(bot) || !IronAssemblyFormationActive(botAI))
        return nullptr;

    std::vector<Player*> tanks;
    GatherIronAssemblyTanks(botAI, bot, tanks);
    if (tanks.size() != 2 || tanks.front() != bot)
        return nullptr;

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    if (targets.AliveCount() != 3)
        return nullptr;

    Unit* const own = DeriveIronAssemblyAssignedBoss(botAI, tanks[0]);
    Unit* const partner = DeriveIronAssemblyAssignedBoss(botAI, tanks[1]);

    for (Unit* member : {targets.steelbreaker, targets.molgeim, targets.brundir})
    {
        if (member == own || member == partner)
            continue;

        Unit* const victim = member->GetVictim();
        Player* const holder = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!holder || holder == bot || holder->GetGroup() != bot->GetGroup())
            return nullptr;

        return victim == holder && PlayerbotAI::IsTank(holder) ? nullptr : member;
    }

    return nullptr;
}

bool IronAssemblyDesignedTankSpot(Unit* boss, Position& spot, float& bearing)
{
    if (!boss)
        return false;

    float radius = 0.0f;
    switch (boss->GetEntry())
    {
        case NPC_BRUNDIR:
            bearing = ULDUAR_IRON_ASSEMBLY_BRUNDIR_BEARING;
            radius = ULDUAR_IRON_ASSEMBLY_BRUNDIR_RADIUS;
            break;
        case NPC_STEELBREAKER:
            bearing = ULDUAR_IRON_ASSEMBLY_STEELBREAKER_BEARING;
            radius = ULDUAR_IRON_ASSEMBLY_MELEE_BOSS_RADIUS;
            break;
        case NPC_MOLGEIM:
            bearing = ULDUAR_IRON_ASSEMBLY_MOLGEIM_BEARING;
            radius = ULDUAR_IRON_ASSEMBLY_MELEE_BOSS_RADIUS;
            break;
        default:
            return false;
    }

    spot = IronAssemblyPositionAt(bearing, radius);
    return true;
}

bool TryGetIronAssemblyBossRuneOfPower(PlayerbotAI* botAI, Unit* boss, Position& rune)
{
    Position designed;
    float bearing = 0.0f;
    if (!IronAssemblyDesignedTankSpot(boss, designed, bearing))
        return false;

    float best = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_OWNER_RADIUS;
    bool found = false;
    for (Position const& candidate : GetIronAssemblyScan(botAI).RunesOfPower())
    {
        float const distance = candidate.GetExactDist2d(designed.GetPositionX(), designed.GetPositionY());
        if (distance < best)
        {
            best = distance;
            rune = candidate;
            found = true;
        }
    }

    return found;
}

bool TryGetIronAssemblyBossTankSpot(PlayerbotAI* botAI, Unit* boss, Position& position)
{
    float bearing = 0.0f;
    if (!IronAssemblyDesignedTankSpot(boss, position, bearing))
        return false;

    Position rune;
    if (!TryGetIronAssemblyBossRuneOfPower(botAI, boss, rune))
        return true;

    float const dx = position.GetPositionX() - rune.GetPositionX();
    float const dy = position.GetPositionY() - rune.GetPositionY();
    float const away = dx * dx + dy * dy < 0.25f ? bearing : std::atan2(dy, dx);
    float const reach = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET + boss->GetCombatReach() +
                        DEFAULT_COMBAT_REACH + CONTACT_DISTANCE;

    bool brundirLast = false;
    Position const stack = IronAssemblyStackPoint(botAI, brundirLast);
    float const minStack = boss->GetEntry() == NPC_BRUNDIR ? ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_BRUNDIR_MIN_STACK
                                                           : ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MELEE_MIN_STACK;
    float const nearStop = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET;
    float const farStop = nearStop + ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OVERSHOOT;
    auto const miss = [&](float heading)
    {
        float yards = 0.0f;
        for (float off : {nearStop, farStop})
        {
            float const fromStack = stack.GetExactDist2d(rune.GetPositionX() + std::cos(heading) * off,
                                                         rune.GetPositionY() + std::sin(heading) * off);
            yards += std::max(minStack - fromStack, 0.0f) +
                     std::max(fromStack - ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MAX_STACK, 0.0f);
        }

        return yards;
    };

    float heading = away;
    float best = miss(away);
    float const quarter = static_cast<float>(M_PI) / 4.0f;
    for (int8 turn : {1, -1, 2, -2, 3, -3, 4})
    {
        if (best <= 0.0f)
            break;

        float const candidate = away + quarter * turn;
        float const yards = miss(candidate);
        if (yards < best)
        {
            heading = candidate;
            best = yards;
        }
    }

    position = Position(rune.GetPositionX() + std::cos(heading) * reach,
                        rune.GetPositionY() + std::sin(heading) * reach, position.GetPositionZ());
    return true;
}

bool TryGetIronAssemblyTankSpot(PlayerbotAI* botAI, Player* bot, Position& position)
{
    return TryGetIronAssemblyBossTankSpot(botAI, IronAssemblyAssignedBoss(botAI, bot), position);
}

bool IronAssemblyHeldByOtherTank(Player* bot, Unit* boss)
{
    Unit* const victim = boss ? boss->GetVictim() : nullptr;
    Player* const holder = victim ? victim->ToPlayer() : nullptr;
    return holder && holder != bot && holder->GetGroup() == bot->GetGroup() && PlayerbotAI::IsTank(holder);
}

bool IsIronAssemblyTankAssignmentDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IronAssemblyFormationActive(botAI))
        return false;

    Unit* boss = IronAssemblyAssignedBoss(botAI, bot);
    if (!boss)
        return false;

    if (boss->GetVictim() != bot)
        return true;

    Position spot;
    if (!TryGetIronAssemblyBossTankSpot(botAI, boss, spot))
        return false;

    return bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) >
           ULDUAR_IRON_ASSEMBLY_TANK_SPOT_TOLERANCE;
}
}
