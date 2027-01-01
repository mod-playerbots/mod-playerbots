/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimSquads.h"
#include "PlayerbotAI.h"
#include "RaidDifficulty.h"
#include "ThorimState.h"
#include <algorithm>
#include <unordered_set>
#include <vector>

namespace UldThorim
{
namespace
{
Player* GauntletTank(std::vector<Player*> const& roster)
{
    for (Player* member : roster)
        if (IsBotPlayer(member) && PlayerbotAI::IsAssistTankOfIndex(member, 0))
            return member;

    for (Player* member : roster)
        if (IsBotPlayer(member) && PlayerbotAI::IsTank(member) && !PlayerbotAI::IsMainTank(member))
            return member;

    return nullptr;
}

void AssignThorimSquads(ThorimEncounterState& state, Player* bot)
{
    if (state.squadsAssigned)
        return;

    if (!bot->GetGroup())
    {
        state.squads[bot->GetGUID()] = static_cast<uint8>(ThorimSquad::Arena);
        state.squadsAssigned = true;
        return;
    }

    std::vector<Player*> roster;
    for (Player* member : LivingMembers(bot))
        roster.push_back(member);

    if (roster.empty() || PlayerbotAI::GetMainTankGuid(bot->GetGroup()).IsEmpty())
        return;

    size_t const floorSize = static_cast<size_t>(ULDUAR_THORIM_ARENA_MIN_MEMBERS);
    size_t const cap = roster.size() > floorSize ? roster.size() - floorSize : 0;
    std::unordered_set<ObjectGuid> gauntlet;
    auto const take = [&](uint32 quota, bool (*fits)(Player*, bool))
    {
        for (Player* member : roster)
            if (quota && gauntlet.size() < cap && IsBotPlayer(member) && !PlayerbotAI::IsMainTank(member) &&
                fits(member, false) && gauntlet.insert(member->GetGUID()).second)
                --quota;
    };

    bool const twentyFive = IsRaid25Man(bot);
    uint32 dpsQuota = twentyFive ? 9 : 4;
    Player* tank = GauntletTank(roster);
    auto const tanks =
        std::count_if(roster.begin(), roster.end(), [](Player* member) { return PlayerbotAI::IsTank(member); });
    if (tank && tanks > 1 && !PlayerbotAI::IsMainTank(tank))
    {
        if (cap)
            gauntlet.insert(tank->GetGUID());
    }
    else
        ++dpsQuota;

    take(twentyFive ? 2 : 1, &PlayerbotAI::IsHeal);
    take(dpsQuota, &PlayerbotAI::IsDps);

    for (Player* member : roster)
        if (IsBotPlayer(member))
            state.squads[member->GetGUID()] =
                static_cast<uint8>(gauntlet.count(member->GetGUID()) ? ThorimSquad::Gauntlet : ThorimSquad::Arena);

    state.squadsAssigned = true;
}
}

void UpdateThorimSquads(ThorimEncounterState& state, Player* bot)
{
    AssignThorimSquads(state, bot);
    if (ScanDue(state.humanSquadScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        for (Player* member : SlotHolders(bot))
            if (!IsBotPlayer(member))
                state.squads[member->GetGUID()] =
                    static_cast<uint8>(HumanInGauntlet(member) ? ThorimSquad::Gauntlet : ThorimSquad::Arena);
}

ThorimSquad GetThorimSquad(Player* bot)
{
    ThorimEncounterState const* state =
        bot->GetMapId() == ULDUAR_MAP_ID && NearThorimEncounter(bot) && GetThorim(bot) ? ThorimStateOf(bot) : nullptr;
    return state ? SquadOf(*state, bot) : ThorimSquad::None;
}

bool ThorimGauntletSquadOnClock(Player* bot)
{
    return ThorimSplitActive(bot) && GetThorimSquad(bot) == ThorimSquad::Gauntlet;
}

bool ThorimCorridorFleeHeld(Player* bot)
{
    return PastThorimPortcullis(bot) && ThorimGauntletSquadOnClock(bot);
}
}
