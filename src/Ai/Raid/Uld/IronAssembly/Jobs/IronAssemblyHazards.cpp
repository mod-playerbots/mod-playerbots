/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyHazards.h"

#include "IronAssemblyFocus.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyTanks.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "UldScripts.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldIronAssembly
{
namespace
{
bool TryGetIronAssemblyStation(PlayerbotAI* botAI, Player* bot, Position& station)
{
    if (TryGetIronAssemblyRaidSpot(botAI, bot, station))
        return true;

    if (TryGetIronAssemblyTankSpot(botAI, bot, station))
        return true;

    if (Unit* focus = IronAssemblyFocusTarget(botAI))
    {
        station = focus->GetPosition();
        return true;
    }

    return false;
}
}

bool TryGetIronAssemblyEscapeSpot(PlayerbotAI* botAI, Player* bot, std::vector<HazardCircle> const& hazards,
                                  Position& spot)
{
    Position station;
    bool const hasStation = TryGetIronAssemblyStation(botAI, bot, station);

    Position const clear = FindNearestPositionClearOfHazards(
        bot, hazards, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS, ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_STEP,
        ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_ANGLE_STEP, hasStation ? &station : nullptr);
    if (clear == Position())
        return false;

    spot = clear;
    return true;
}

void AddIronAssemblyHazards(std::vector<Position> const& centres, float clearance,
                            std::vector<HazardCircle>& hazards)
{
    for (Position const& centre : centres)
        hazards.emplace_back(centre, clearance);
}

bool IronAssemblyMemberMustMove(PlayerbotAI* botAI, Player* member)
{
    if (!botAI || !member)
        return false;

    if (IronAssemblyMeltdownRunner(member, GetIronAssemblyMember(botAI, NPC_STEELBREAKER)))
        return true;

    if (Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR))
    {
        float const distance = member->GetDistance2d(brundir);

        if (IronAssemblyTendrilsActive(brundir) && distance < ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE)
            return true;

        if (IronAssemblyOverloadActive(brundir) && !PlayerbotAI::IsTank(member) &&
            distance < ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE)
            return true;
    }

    std::vector<Position> runes;
    if (member == botAI->GetBot())
        runes = GetIronAssemblyScan(botAI).RunesOfDeath();
    else
        GatherIronAssemblyRunesOfDeath(member, runes);

    return !IsIronAssemblyPositionClearOfRunes(member->GetPosition(), runes,
                                               ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_DANGER_RADIUS);
}

bool IsIronAssemblyTendrilsEscapeDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    if (!brundir || !IronAssemblyTendrilsActive(brundir))
        return false;

    return bot->GetDistance2d(brundir) < ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE;
}

bool IsIronAssemblyOverloadEscapeDue(PlayerbotAI* botAI, Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    Unit* brundir = GetIronAssemblyMember(botAI, NPC_BRUNDIR);
    if (!brundir || !IronAssemblyOverloadActive(brundir))
        return false;

    return bot->GetDistance2d(brundir) < ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE;
}

bool IsIronAssemblyRuneOfDeathEscapeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IronAssemblyEncounterActive(botAI))
        return false;

    std::vector<Position> const runes = GetIronAssemblyScan(botAI).RunesOfDeath();
    if (runes.empty())
        return false;

    return !IsIronAssemblyPositionClearOfRunes(bot->GetPosition(), runes,
                                               ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_DANGER_RADIUS);
}
}
