/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallCyclone.h"

#include <algorithm>
#include <array>
#include <vector>

#include "FactionChampionsBallCommon.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsDefenceHazards.h"
#include "FactionChampionsTargets.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float SIDE_STEP_DEG = 15.0f;
constexpr float SIDE_REANCHOR = 6.0f;
constexpr float CYCLONE_STAND_MARGIN = 2.0f;
constexpr std::array<float, 3> CYCLONE_RINGS = {20.0f, 26.0f, 30.0f};

bool CycloneSpot(BallState& state, Player* druid, Unit* kill, Unit* healer, Position const& centre,
                 std::vector<EncounterHelpers::HazardCircle> const& hazards, Position& spot)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_CYCLONE);
    float const reach = (info ? info->GetMaxRange(false, druid) : 0.0f) + druid->GetCombatReach() +
                        healer->GetCombatReach() - CYCLONE_STAND_MARGIN;
    auto const held = state.cycloneStands.find(druid->GetGUID());
    if (held != state.cycloneStands.end() && held->second.kill == kill->GetGUID() &&
        held->second.healer == healer->GetGUID() && healer->GetExactDist2d(&held->second.spot) <= reach &&
        kill->GetExactDist2d(&held->second.spot) <= CYCLONE_RINGS.back() + SIDE_REANCHOR &&
        Clear(held->second.spot, hazards))
    {
        spot = held->second.spot;
        return true;
    }

    Vec const out = Unit2(kill->GetPositionX() - centre.GetPositionX(), kill->GetPositionY() - centre.GetPositionY());
    uint32 const steps = static_cast<uint32>(360.0f / SIDE_STEP_DEG);

    auto const tier = [&](Position const& candidate)
    {
        float const toHealer = healer->GetExactDist2d(&candidate);
        return toHealer <= reach - SIDE_REANCHOR ? 0 : (toHealer <= reach ? 1 : 2);
    };

    bool found = false;
    int bestTier = 2;
    Position best;
    for (float ring : CYCLONE_RINGS)
    {
        for (uint32 step = 0; step < steps; ++step)
        {
            Position const candidate = Along(kill->GetPosition(), Rotate(out, SIDE_STEP_DEG * step), ring);
            if (!Clear(candidate, hazards))
                continue;

            int const candidateTier = tier(candidate);
            bool better = !found || candidateTier < bestTier;
            if (found && candidateTier == bestTier)
            {
                if (candidateTier == 2)
                    better = healer->GetExactDist2d(&candidate) < healer->GetExactDist2d(&best);
                else if (centre.GetExactDist2d(&candidate) != centre.GetExactDist2d(&best))
                    better = centre.GetExactDist2d(&candidate) > centre.GetExactDist2d(&best);
                else
                    better = druid->GetExactDist2d(&candidate) < druid->GetExactDist2d(&best);
            }

            if (better)
            {
                found = true;
                bestTier = candidateTier;
                best = candidate;
            }
        }
    }

    if (!found)
        return false;

    state.cycloneStands[druid->GetGUID()] = {kill->GetGUID(), healer->GetGUID(), best};
    spot = best;
    return true;
}
}

void UpdateCycloneStands(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members)
{
    Position anchor;
    Position centre;
    Unit* killTarget = FactionChampionsKillTarget(botAI);
    Unit* packHealer = killTarget && FactionChampionsPack(botAI, anchor, centre) && FactionChampionsKillTargetOut(botAI)
                           ? FactionChampionsBlobHealer(botAI)
                           : nullptr;
    std::vector<ObjectGuid> covering;
    if (packHealer)
    {
        std::vector<EncounterHelpers::HazardCircle> const hazards = FactionChampionsAoeClearances(botAI);
        for (Player* member : members)
        {
            Position spot;
            if (GET_PLAYERBOT_AI(member) && !PlayerbotAI::IsTank(member) && !PlayerbotAI::IsHeal(member) &&
                PlayerbotAI::IsRanged(member) && FactionChampionsCycloneBot(member) &&
                CycloneSpot(state, member, killTarget, packHealer, centre, hazards, spot))
            {
                state.cyclone[member->GetGUID()] = packHealer->GetGUID();
                covering.push_back(member->GetGUID());
            }
        }
    }

    auto const covers = [&covering](ObjectGuid guid)
    { return std::find(covering.begin(), covering.end(), guid) != covering.end(); };
    std::vector<ObjectGuid> released;
    for (auto const& held : state.cyclone)
        if (!covers(held.first))
            released.push_back(held.first);

    for (auto const& held : state.cycloneStands)
        if (!covers(held.first))
            released.push_back(held.first);

    for (ObjectGuid const& guid : released)
    {
        state.cyclone.erase(guid);
        state.cycloneStands.erase(guid);
    }
}

bool FactionChampionsCycloneStand(PlayerbotAI* botAI, Position& spot)
{
    BallState const* state = BallOf(botAI);
    if (!state)
        return false;

    ObjectGuid const guid = botAI->GetBot()->GetGUID();
    auto const stand = state->cycloneStands.find(guid);
    if (stand == state->cycloneStands.end() || FactionChampionsHasCcDuty(botAI, guid))
        return false;

    spot = stand->second.spot;
    return true;
}
}
