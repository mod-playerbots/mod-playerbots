/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaLashers.h"

#include "AiObjectContext.h"
#include "Creature.h"
#include "FreyaHealing.h"
#include "FreyaTargets.h"
#include "Group.h"
#include "PetDefines.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Unit.h"

#include <vector>

using namespace EncounterHelpers;

namespace UldFreya
{
bool IsFreyaLowLasherChasing(Player* bot, Unit* lasher)
{
    return lasher && lasher->IsAlive() && lasher->GetHealthPct() < ULDUAR_FREYA_LASHER_BAIL_PCT &&
           lasher->GetVictim() == bot && !lasher->HasUnitState(UNIT_STATE_NOT_MOVE);
}

uint32 CountFreyaLashersNear(Position const& centre, FreyaWaveState const& state, float radius)
{
    uint32 count = 0;
    for (Unit* lasher : state.detonatingLashers)
    {
        if (lasher && lasher->IsAlive() && centre.GetExactDist2d(lasher->GetPosition()) <= radius)
            ++count;
    }

    return count;
}

std::vector<Position> GetFreyaLowLasherPositions(PlayerbotAI* botAI, FreyaWaveState const& state, float maxPct,
                                                 float radius, bool spareChasers)
{
    Player* bot = botAI->GetBot();
    std::vector<Position> low;

    for (Unit* lasher : state.detonatingLashers)
    {
        if (!lasher || !lasher->IsAlive() || lasher->GetHealthPct() >= maxPct)
            continue;

        if (spareChasers && IsFreyaLowLasherChasing(bot, lasher))
            continue;

        if (bot->GetExactDist2d(lasher) <= radius)
            low.push_back(lasher->GetPosition());
    }

    return low;
}

bool IsFreyaLasherSubmerged(Unit* lasher)
{
    Creature* creature = lasher ? lasher->ToCreature() : nullptr;
    return creature && creature->IsAlive() && creature->GetEntry() == NPC_DETONATING_LASHER &&
           creature->HasReactState(REACT_PASSIVE);
}

std::vector<Position> GetFreyaSubmergedLasherPositions(PlayerbotAI* botAI, FreyaWaveState const& state, float radius)
{
    Player* bot = botAI->GetBot();
    std::vector<Position> submerged;

    for (Unit* lasher : state.detonatingLashers)
        if (IsFreyaLasherSubmerged(lasher) && bot->GetExactDist2d(lasher) <= radius)
            submerged.push_back(lasher->GetPosition());

    return submerged;
}

Position GetFreyaLasherCampSpot(PlayerbotAI* botAI)
{
    return GetFreyaScan(botAI).LasherCamp();
}

bool IsFreyaLasherHeldByGhoul(PlayerbotAI* botAI, Unit* lasher)
{
    if (!lasher || !lasher->IsAlive())
        return false;

    Unit* victim = lasher->GetVictim();
    if (victim && victim->GetEntry() == NPC_ARMY_OF_THE_DEAD)
        return true;

    Group* group = botAI->GetBot()->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member->getClass() != CLASS_DEATH_KNIGHT || member->GetMapId() != lasher->GetMapId())
            continue;

        for (Unit* minion : member->m_Controlled)
        {
            if (minion && minion->IsAlive() && minion->GetEntry() == NPC_ARMY_OF_THE_DEAD &&
                minion->GetVictim() == lasher)
                return true;
        }
    }

    return false;
}

bool IsFreyaLasherBlowDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsMelee(bot))
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    return !GetFreyaLowLasherPositions(botAI, state, ULDUAR_FREYA_LASHER_BAIL_PCT, ULDUAR_FREYA_DETONATE_RADIUS,
                                       true)
                .empty();
}

bool IsFreyaRangedCampDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (PlayerbotAI::IsTank(bot) || !(PlayerbotAI::IsRangedDps(bot) || PlayerbotAI::IsHeal(bot)))
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);
    if (state.detonatingLashers.empty())
        return false;

    std::vector<Position> const blasts =
        GetFreyaLowLasherPositions(botAI, state, ULDUAR_FREYA_LASHER_BAIL_PCT, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS);
    for (Position const& blast : blasts)
        if (bot->GetExactDist2d(blast.GetPositionX(), blast.GetPositionY()) <= ULDUAR_FREYA_DETONATE_RADIUS)
            return true;

    if (!blasts.empty())
        return false;

    if (GetFreyaTankToHeal(botAI, bot))
        return false;

    if (PlayerbotAI::IsRangedDps(bot) && IsFreyaLasherHeldByGhoul(botAI, GetFreyaRangedLasherAim(state)))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (PlayerbotAI::IsRangedDps(bot) && target && target->IsAlive() && target->GetEntry() == NPC_EONARS_GIFT)
        return false;

    Position const camp = GetFreyaLasherCampSpot(botAI);
    if (camp == Position())
        return false;

    float const tolerance =
        PlayerbotAI::IsHeal(bot) ? ULDUAR_FREYA_HEALER_CAMP_TOLERANCE : ULDUAR_FREYA_RANGED_CAMP_TOLERANCE;

    return bot->GetExactDist2d(camp.GetPositionX(), camp.GetPositionY()) > tolerance;
}

bool IsFreyaHeldPackReachDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();

    if (PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsRangedDps(bot))
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (AI_VALUE(Unit*, "current target") != boss)
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);
    if (state.detonatingLashers.empty() ||
        CountFreyaLashersNear(bot->GetPosition(), state, sPlayerbotAIConfig.SpellDistance))
        return false;

    return IsFreyaLasherHeldByGhoul(botAI, GetFreyaRangedLasherAim(state));
}

bool IsFreyaGiftReachDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();

    if (PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsRangedDps(bot))
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    Unit* gift = AI_VALUE(Unit*, "current target");
    if (!gift || !gift->IsAlive() || gift->GetEntry() != NPC_EONARS_GIFT ||
        bot->IsWithinCombatRange(gift, sPlayerbotAIConfig.SpellDistance))
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    float const corridor = bot->GetExactDist2d(gift) + ULDUAR_FREYA_LASHER_CAMP_STANDOFF;
    std::vector<Position> const blasts =
        GetFreyaLowLasherPositions(botAI, state, ULDUAR_FREYA_LASHER_BAIL_PCT, corridor);
    for (Position const& blast : blasts)
        if (bot->GetExactDist2d(blast.GetPositionX(), blast.GetPositionY()) <= ULDUAR_FREYA_DETONATE_RADIUS)
            return false;

    return !blasts.empty() || !GetFreyaSubmergedLasherPositions(botAI, state, corridor).empty();
}

bool IsFreyaFrostNovaDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_MAGE)
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    if (CountFreyaLashersNear(bot->GetPosition(), state, ULDUAR_FREYA_FROST_NOVA_RADIUS) <
        ULDUAR_FREYA_FROST_NOVA_MIN_LASHERS)
        return false;

    return botAI->CanCastSpell("frost nova", bot);
}

bool IsFreyaLasherTrapDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER)
        return false;

    Unit* boss = GetFreyaScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    FreyaWaveState state;
    GatherFreyaWaveState(botAI, state);

    if (!CountFreyaLashersNear(bot->GetPosition(), state, ULDUAR_FREYA_FROST_TRAP_ARM_RANGE))
        return false;

    return botAI->CanCastSpell("frost trap", bot);
}
}
