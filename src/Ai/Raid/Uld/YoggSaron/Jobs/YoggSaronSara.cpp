/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronSara.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronState.h"
#include "YoggSaronNova.h"

namespace UldYoggSaron
{
namespace
{
bool YoggSaronHandoverOpen(PlayerbotAI* botAI)
{
    if (!BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
        return false;

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    return yogg && yogg->IsAlive() && !yogg->HasAura(SPELL_SHADOW_BARRIER) &&
           !YoggSaronNearestCreature(botAI, NPC_BRAIN);
}
}

void YoggSaronTickHandover(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    uint32 const now = getMSTime();

    if (YoggSaronHandoverOpen(botAI))
    {
        state.handoverRingMs = 0;
        if (!state.handoverStartMs)
            state.handoverStartMs = now;

        return;
    }

    if (state.handoverStartMs)
    {
        state.handoverRingMs = now;
        state.handoverStartMs = 0;
    }

    if (state.handoverRingMs && getMSTimeDiff(state.handoverRingMs, now) >= ULDUAR_YOGG_SARON_HANDOVER_HOLD_MS)
        state.handoverRingMs = 0;
}

YoggSaronHandover YoggSaronHandoverState(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);

    YoggSaronHandover answer;
    if (!state)
        return answer;

    uint32 const now = getMSTime();
    answer.active = state->handoverStartMs != 0;

    bool const holding = !answer.active && state->handoverRingMs &&
                         getMSTimeDiff(state->handoverRingMs, now) < ULDUAR_YOGG_SARON_HANDOVER_HOLD_MS;

    if (!answer.active && !holding)
        return answer;

    answer.clearing = PlayerbotAI::IsTank(bot) || PlayerbotAI::IsMelee(bot);

    return answer;
}

bool YoggSaronHandoverChased(Player* bot)
{
    for (Unit* attacker : bot->getAttackers())
        if (attacker->GetEntry() == NPC_GUARDIAN_OF_YS && attacker->IsAlive() && attacker->GetVictim() == bot &&
            bot->GetExactDist2d(attacker) <= ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS)
            return true;

    return false;
}

bool YoggSaronHandoverBackLine(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronHandover const handover = YoggSaronHandoverState(botAI);
    return handover.active && handover.clearing && !PlayerbotAI::IsTank(bot) && !YoggSaronHandoverChased(bot) &&
           ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(bot) >= ULDUAR_YOGG_SARON_P1_BACK_LINE_INNER_EDGE;
}

Position const& YoggSaronHandoverSpot(Player* bot)
{
    return PlayerbotAI::IsTank(bot) || YoggSaronHandoverChased(bot) ? ULDUAR_YOGG_SARON_HANDOVER_TANK_SPOT
                                                                    : ULDUAR_YOGG_SARON_P1_RANGED_SPOT;
}

bool YoggSaronCloudsCanWake(PlayerbotAI* botAI) { return !YoggSaronHandoverState(botAI).active; }

bool YoggSaronPhase1TankPullSpot(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot) || !YoggSaronInPhase1(botAI) || !YoggSaronInPhase1Room(bot))
        return false;

    Unit* pulled = nullptr;
    for (Unit* attacker : bot->getAttackers())
    {
        if (attacker->GetEntry() != NPC_GUARDIAN_OF_YS || !attacker->IsAlive() || attacker->GetVictim() != bot ||
            YoggSaronGuardianOnTheStack(attacker))
            continue;

        if (!pulled || attacker->GetHealth() < pulled->GetHealth())
            pulled = attacker;
    }

    if (!pulled || YoggSaronHandoverState(botAI).active)
        return false;

    Position const& middle = ULDUAR_YOGG_SARON_MIDDLE;
    float const across = pulled->GetAngle(middle.GetPositionX(), middle.GetPositionY());
    spot.Relocate(middle.GetPositionX() + ULDUAR_YOGG_SARON_P1_TANK_PULL_OFFSET * std::cos(across),
                  middle.GetPositionY() + ULDUAR_YOGG_SARON_P1_TANK_PULL_OFFSET * std::sin(across),
                  middle.GetPositionZ());
    return true;
}

bool YoggSaronPhase1GuardianPreferred(Unit* candidate, Unit* incumbent)
{
    if (!candidate)
        return false;

    if (!incumbent)
        return true;

    bool const candidateIn = YoggSaronGuardianOnTheStack(candidate);
    if (candidateIn != YoggSaronGuardianOnTheStack(incumbent))
        return candidateIn;

    return candidate->GetHealth() < incumbent->GetHealth();
}

Unit* YoggSaronPhase1TauntTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, sPlayerbotAIConfig.SightDistance);

    Unit* focus = nullptr;
    for (Creature* guardian : guardians)
    {
        if (!guardian->IsAlive())
            continue;

        Player* victim = botAI->GetPlayer(guardian->GetTarget());
        if (victim && PlayerbotAI::IsTank(victim))
            continue;

        if (YoggSaronGuardianOnTheStack(guardian))
            continue;

        if (bot->GetDistance(guardian) > ULDUAR_YOGG_SARON_P1_TAUNT_RANGE)
            continue;

        if (YoggSaronPhase1GuardianPreferred(guardian, focus))
            focus = guardian;
    }

    return focus;
}

Unit* YoggSaronPhase1StackTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, ULDUAR_YOGG_SARON_P1_TAUNT_RANGE);

    Unit* pick = nullptr;
    bool pickKillable = false;
    for (Creature* guardian : guardians)
    {
        if (!guardian->IsAlive() || !bot->IsWithinMeleeRange(guardian))
            continue;

        bool const killable = YoggSaronPhase1GuardianKillable(botAI, guardian);
        bool better = !pick || (killable && !pickKillable);
        if (pick && killable == pickKillable)
            better = killable ? guardian->GetHealth() < pick->GetHealth() : guardian->GetHealth() > pick->GetHealth();

        if (better)
        {
            pick = guardian;
            pickKillable = killable;
        }
    }

    return pick;
}

bool YoggSaronBotTankAlive(PlayerbotAI* botAI)
{
    Group* group = botAI->GetBot()->GetGroup();
    if (!group)
        return PlayerbotAI::IsTank(botAI->GetBot());

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !PlayerbotAI::IsTank(member))
            continue;

        if (member->GetSession() && member->GetSession()->IsHeadless())
            return true;
    }

    return false;
}

namespace
{
bool YoggSaronGuardianWaitsOutNovaGap(Player* bot, Unit* guardian)
{
    return guardian->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
           YoggSaronGuardianDiedWithin(bot, ULDUAR_YOGG_SARON_P1_NOVA_GAP_MS);
}

bool YoggSaronGuardianWaitsOnLowerNeighbour(Unit* guardian)
{
    if (guardian->GetHealthPct() >= ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT)
        return false;

    std::list<Creature*> guardians;
    guardian->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS);
    for (Creature* other : guardians)
    {
        if (other != guardian && other->IsAlive() && other->GetHealth() < guardian->GetHealth() &&
            other->GetExactDist2d(guardian) <= ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS)
            return true;
    }

    return false;
}
}

bool YoggSaronPhase1GuardianKillable(PlayerbotAI* botAI, Unit* guardian)
{
    if (!guardian || !guardian->IsAlive())
        return false;

    if (YoggSaronGuardianWaitsOutNovaGap(botAI->GetBot(), guardian) || YoggSaronGuardianWaitsOnLowerNeighbour(guardian))
        return false;

    return YoggSaronGuardianOnTheStack(guardian) ||
           guardian->GetHealthPct() > ULDUAR_YOGG_SARON_P1_PARK_HEALTH_PCT ||
           YoggSaronHandoverState(botAI).active || !YoggSaronBotTankAlive(botAI);
}

Unit* YoggSaronPhase1TankHeldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!YoggSaronHandoverState(botAI).clearing &&
        bot->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(), ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) >
            ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS)
        return nullptr;

    Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!current || !current->IsAlive() || current->GetEntry() != NPC_GUARDIAN_OF_YS ||
        (!YoggSaronGuardianWaitsOutNovaGap(bot, current) && !YoggSaronGuardianWaitsOnLowerNeighbour(current)))
        return nullptr;

    Unit* hold = YoggSaronPhase1StackTarget(botAI);
    if (!hold || hold == current)
        return nullptr;

    bool const better = YoggSaronPhase1GuardianKillable(botAI, hold) || hold->GetHealth() > current->GetHealth();
    return better ? current : nullptr;
}

Unit* YoggSaronPhase1Focus(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    ObjectGuid const heldGuid = state ? state->phase1Focus : ObjectGuid::Empty;

    Creature* held = heldGuid ? ObjectAccessor::GetCreature(*bot, heldGuid) : nullptr;
    if (!YoggSaronInPhase1Room(bot))
        return YoggSaronPhase1GuardianKillable(botAI, held) ? held : nullptr;

    return held;
}

void ElectYoggSaronPhase1Focus(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!YoggSaronInPhase1Room(bot))
        return;

    ObjectGuid const heldGuid = state.phase1Focus;

    Creature* held = heldGuid ? ObjectAccessor::GetCreature(*bot, heldGuid) : nullptr;
    bool const heldKillable = YoggSaronPhase1GuardianKillable(botAI, held);

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, sPlayerbotAIConfig.SightDistance);

    bool const handover = YoggSaronHandoverState(botAI).active;

    Unit* best = nullptr;
    bool killableOnStack = false;
    for (Creature* guardian : guardians)
    {
        if (!YoggSaronPhase1GuardianKillable(botAI, guardian))
            continue;

        killableOnStack = killableOnStack || YoggSaronGuardianOnTheStack(guardian);
        if (handover ? !best || guardian->GetHealth() < best->GetHealth()
                     : YoggSaronPhase1GuardianPreferred(guardian, best))
            best = guardian;
    }

    bool const lower = heldKillable && best && best != held && YoggSaronLowGuardianTakesOver(best, held);
    bool const abandon =
        heldKillable && (lower || (!handover && !YoggSaronGuardianCountsForSara(held) && killableOnStack));
    if (heldKillable && !abandon)
        return;

    state.phase1Focus = best ? best->GetGUID() : ObjectGuid::Empty;
}

bool YoggSaronPhase1AoeHold(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    ObjectGuid const focusGuid = state ? state->phase1Focus : ObjectGuid::Empty;

    Creature* focus = focusGuid ? ObjectAccessor::GetCreature(*bot, focusGuid) : nullptr;
    if (focus && !focus->IsAlive())
        focus = nullptr;

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, sPlayerbotAIConfig.SightDistance);

    for (Creature* guardian : guardians)
    {
        if (guardian == focus || !guardian->IsAlive() ||
            guardian->GetHealthPct() >= ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT)
            continue;

        if (guardian->GetDistance2d(ULDUAR_YOGG_SARON_MIDDLE.GetPositionX(),
                                    ULDUAR_YOGG_SARON_MIDDLE.GetPositionY()) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS ||
            (focus && guardian->GetExactDist2d(focus) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS))
            return true;
    }

    return false;
}

bool YoggSaronLeftoverGuardianKillable(PlayerbotAI* botAI, Unit* guardian)
{
    return guardian && guardian->IsAlive() && !YoggSaronGuardianWaitsOutNovaGap(botAI->GetBot(), guardian) &&
           !YoggSaronGuardianWaitsOnLowerNeighbour(guardian);
}

bool YoggSaronLowGuardianTakesOver(Unit* candidate, Unit* current)
{
    return candidate->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
           candidate->GetHealth() < current->GetHealth();
}

bool YoggSaronLeftoverAoeHold(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && !target->IsAlive())
        target = nullptr;

    std::list<Creature*> guardians;
    bot->GetCreatureListWithEntryInGrid(guardians, NPC_GUARDIAN_OF_YS, sPlayerbotAIConfig.SightDistance);

    for (Creature* guardian : guardians)
    {
        if (guardian == target || !guardian->IsAlive() ||
            guardian->GetHealthPct() >= ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT)
            continue;

        if (guardian->GetExactDist2d(bot) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS ||
            (target && guardian->GetExactDist2d(target) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS))
            return true;
    }

    return false;
}

Position YoggSaronCloudLead(Creature* cloud, uint32 leadMs)
{
    float const travel = cloud->GetSpeed(MOVE_RUN) * leadMs / IN_MILLISECONDS;
    float const heading = cloud->GetOrientation();

    return Position(cloud->GetPositionX() + std::cos(heading) * travel,
                    cloud->GetPositionY() + std::sin(heading) * travel, cloud->GetPositionZ());
}

bool YoggSaronRouteClearOfClouds(Player* bot, std::vector<Position> const& clouds, float x, float y)
{
    float const originX = bot->GetPositionX();
    float const originY = bot->GetPositionY();
    float const legX = x - originX;
    float const legY = y - originY;
    float const legSquared = legX * legX + legY * legY;

    for (Position const& cloud : clouds)
    {
        float along = 0.0f;
        if (legSquared > 0.0f)
        {
            along = ((cloud.GetPositionX() - originX) * legX + (cloud.GetPositionY() - originY) * legY) / legSquared;
            along = std::max(0.0f, std::min(1.0f, along));
        }

        if (cloud.GetExactDist2d(originX + legX * along, originY + legY * along) <
            ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS)
            return false;
    }

    return true;
}

bool YoggSaronWalkCrossesCloud(Player* bot, Position const& to, Position const* exempt, float exemptRadius)
{
    float const leg = bot->GetExactDist2d(to.GetPositionX(), to.GetPositionY());

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_OMINOUS_CLOUD, leg + ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);
    if (found.empty())
        return false;

    float const speed = bot->GetSpeed(MOVE_RUN);
    uint32 const arrivalMs = speed > 0.0f ? static_cast<uint32>(leg / speed * IN_MILLISECONDS) : 0;

    float const originX = bot->GetPositionX();
    float const originY = bot->GetPositionY();
    float const legX = to.GetPositionX() - originX;
    float const legY = to.GetPositionY() - originY;

    for (Creature* cloud : found)
    {
        if (!cloud->IsAlive())
            continue;

        if (bot->GetExactDist2d(cloud) < ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS)
            return false;

        if (exempt && cloud->GetExactDist2d(exempt) <= exemptRadius)
            continue;

        for (uint32 step = 0; step <= ULDUAR_YOGG_SARON_WALK_CLOUD_STEPS; ++step)
        {
            float const share = static_cast<float>(step) / ULDUAR_YOGG_SARON_WALK_CLOUD_STEPS;
            Position const at = YoggSaronCloudLead(cloud, static_cast<uint32>(arrivalMs * share));
            if (at.GetExactDist2d(originX + legX * share, originY + legY * share) <
                ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS)
                return true;
        }
    }

    return false;
}
}
