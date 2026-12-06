/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaArmy.h"

#include "FreyaHazards.h"
#include "FreyaLashers.h"
#include "FreyaState.h"
#include "FreyaTremor.h"
#include "Group.h"
#include "PetDefines.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

#include <cmath>
#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
namespace
{
bool IsFreyaArmyPending(PlayerbotAI* botAI, Player* bot, FreyaWaveState& state)
{
    if (bot->getClass() != CLASS_DEATH_KNIGHT)
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    GatherFreyaWaveState(botAI, state);
    if (state.detonatingLashers.empty())
        return false;

    return IsFreyaArmyTurn(botAI) && HasUncoveredFreyaLasher(botAI, state);
}

bool IsFreyaArmyWalkPending(PlayerbotAI* botAI, Player* bot, FreyaWaveState const& state)
{
    if (PlayerbotAI::IsTank(bot) || FreyaBotCannotWalk(bot) || !bot->HasSpell(SPELL_ARMY_OF_THE_DEAD) ||
        bot->GetSpellHistory()->HasCooldown(SPELL_ARMY_OF_THE_DEAD))
        return false;

    if (!HasUncoveredFreyaLasher(botAI, state, true))
        return false;

    Position const camp = GetFreyaLasherCampSpot(botAI);
    if (camp == Position())
        return false;

    return bot->GetExactDist2d(camp.GetPositionX(), camp.GetPositionY()) > ULDUAR_FREYA_ARMY_CAMP_REACH;
}
}

bool IsFreyaArmyTurn(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return true;

    bool turn = true;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId() ||
            member->getClass() != CLASS_DEATH_KNIGHT)
            continue;

        for (Unit* minion : member->m_Controlled)
        {
            if (minion && minion->IsAlive() && minion->GetEntry() == NPC_ARMY_OF_THE_DEAD)
                turn = false;
        }

        if (member == bot)
            continue;

        if (IsFreyaArmyChanneling(member))
            turn = false;

        if (GET_PLAYERBOT_AI(member) && member->IsInCombat() && member->GetGUID() < bot->GetGUID() &&
            member->HasSpell(SPELL_ARMY_OF_THE_DEAD) && !member->GetSpellHistory()->HasCooldown(SPELL_ARMY_OF_THE_DEAD))
            turn = false;
    }

    return turn;
}

bool HasUncoveredFreyaLasher(PlayerbotAI* botAI, FreyaWaveState const& state, bool submergedOnly)
{
    FreyaArmyState const* army = FreyaArmyStateOf(botAI);
    uint32 const ghoulMark = army ? army->ghoulMark : 0;

    for (Unit* lasher : state.detonatingLashers)
    {
        if (!lasher || !lasher->IsAlive() || lasher->GetGUID().GetCounter() <= ghoulMark)
            continue;

        if (!submergedOnly || IsFreyaLasherSubmerged(lasher))
            return true;
    }

    return false;
}

bool CanFreyaArmyCastNow(PlayerbotAI* botAI, Player* bot)
{
    if (GetFreyaGroundTremorCaster(botAI))
        return false;

    return botAI->CanCastSpell("army of the dead", bot);
}

Position GetFreyaArmyWalkSpot(PlayerbotAI* botAI, Position const& camp)
{
    Player* bot = botAI->GetBot();

    float const search = bot->GetExactDist2d(camp.GetPositionX(), camp.GetPositionY()) +
                         ULDUAR_FREYA_ARMY_CAMP_STOP + ULDUAR_FREYA_SUN_BEAM_CLEARANCE;
    std::vector<HazardCircle> const hazards =
        BuildFreyaEscapeHazards(GetFreyaNatureBombPositions(bot, search), GetFreyaSunBeamPositions(botAI, search));

    float const bearing = camp.GetAngle(bot->GetPositionX(), bot->GetPositionY());
    auto const spotAt = [&camp](float angle)
    {
        return Position(camp.GetPositionX() + std::cos(angle) * ULDUAR_FREYA_ARMY_CAMP_STOP,
                        camp.GetPositionY() + std::sin(angle) * ULDUAR_FREYA_ARMY_CAMP_STOP, camp.GetPositionZ(),
                        0.0f);
    };

    auto const clear = [&hazards](Position const& spot)
    {
        for (HazardCircle const& hazard : hazards)
            if (hazard.first.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < hazard.second)
                return false;

        return true;
    };

    int const steps = static_cast<int>(std::lround(static_cast<float>(M_PI) / ULDUAR_FREYA_SWEEP_ANGLE_STEP));
    for (int step = 0; step <= steps; ++step)
    {
        float const turn = static_cast<float>(step) * ULDUAR_FREYA_SWEEP_ANGLE_STEP;
        for (float const angle : {bearing + turn, bearing - turn})
        {
            Position const spot = spotAt(angle);
            if (clear(spot))
                return spot;
        }
    }

    return spotAt(bearing);
}

bool IsFreyaArmyWalkDue(PlayerbotAI* botAI, Player* bot)
{
    FreyaWaveState state;
    return IsFreyaArmyPending(botAI, bot, state) && IsFreyaArmyWalkPending(botAI, bot, state);
}

bool IsFreyaSummonArmyDue(PlayerbotAI* botAI, Player* bot)
{
    FreyaWaveState state;
    if (!IsFreyaArmyPending(botAI, bot, state) || IsFreyaArmyWalkPending(botAI, bot, state))
        return false;

    return CanFreyaArmyCastNow(botAI, bot);
}
}
