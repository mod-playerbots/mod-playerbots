/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPEncounter_Twins.h"
#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Playerbots.h"
#include "SWPInstanceState.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThreatHelpers.h"
#include "ThreatManager.h"
#include <initializer_list>

using namespace EncounterHelpers;

namespace SwpHelpers
{

namespace
{

// Positions around Alythess follow her if she moves. Her script stops her from chasing but leaves
// her combat movement on, so the core still repositions her as it does any creature with a victim:
// she backs away from a victim within half their combined combat reaches, and circles around a
// crowded victim that isn't attacking her. This looks like a gap in the script.
Position GetAdjustedPosition(Unit* alythess, Position const& basePosition)
{
    if (!alythess)
        return basePosition;

    float const offsetX = alythess->GetPositionX() - ALYTHESS_START_POSITION.GetPositionX();
    float const offsetY = alythess->GetPositionY() - ALYTHESS_START_POSITION.GetPositionY();
    float const offsetZ = alythess->GetPositionZ() - ALYTHESS_START_POSITION.GetPositionZ();

    return Position(
        basePosition.GetPositionX() + offsetX, basePosition.GetPositionY() + offsetY,
        basePosition.GetPositionZ() + offsetZ);
}

Position GetEredarTwinsPhase2Position(Player* bot, Unit* alythess)
{
    return GetAdjustedPosition(
        alythess, bot->getClass() == CLASS_HUNTER ?
            EREDAR_TWINS_P2_HUNTER_POSITION : EREDAR_TWINS_P2_STACK_POSITION);
}

GuidVector const& GetBlazes(Player* bot)
{
    return GetInstanceObjectList(
        SwpState(bot->GetInstanceId()).eredarTwinsBlazes, EREDAR_TWINS_BLAZE_CACHE_INTERVAL_MS, bot,
        FindEredarTwinsBlazeGuids);
}

bool IsClearOfBlaze(PlayerbotAI* botAI, Position const& position, float clearance)
{
    Player* bot = botAI->GetBot();
    for (ObjectGuid const& guid : GetBlazes(bot))
    {
        GameObject* blaze = ObjectAccessor::GetGameObject(*bot, guid);
        if (blaze && blaze->isSpawned() && blaze->GetExactDist2d(position) <= clearance)
            return false;
    }

    return true;
}

// The first clear fallback while a Blaze patch is on the bot's phase 2 position; empty otherwise,
// and while every fallback has a patch too.
std::optional<Position> GetEredarTwinsPhase2Fallback(PlayerbotAI* botAI, Unit* alythess)
{
    Player* bot = botAI->GetBot();
    constexpr float clearance = EREDAR_TWINS_P2_BLAZE_CLEARANCE;
    if (IsClearOfBlaze(botAI, GetEredarTwinsPhase2Position(bot, alythess), clearance))
        return std::nullopt;

    for (Position const& basePosition : EREDAR_TWINS_P2_FALLBACK_POSITIONS)
    {
        Position const fallback = GetAdjustedPosition(alythess, basePosition);
        if (IsClearOfBlaze(botAI, fallback, clearance))
            return fallback;
    }

    return std::nullopt;
}

// True if a straight move from the bot to the destination keeps clear of a patch at every
// Alythess tank position.
bool IsClearOfAlythessTankPositions(Player* bot, Unit* alythess, Position const& destination)
{
    for (uint8 index = 0; index < ALYTHESS_TANK_POSITIONS.size(); ++index)
    {
        Position const position = GetAlythessTankPosition(alythess, index);
        if (position.GetExactDist2d(ClosestPointOnSegment(position, *bot, destination)) <
            BLAZE_ROUTE_CLEARANCE)
        {
            return false;
        }
    }

    return true;
}

bool HasClosedOnTankThreat(Unit* boss, Player* bot, float tankThreat, float threatHoldRatio)
{
    return tankThreat > 0.0f &&
        boss->GetThreatMgr().GetThreat(bot) >= tankThreat * threatHoldRatio;
}

bool ShouldHoldAlythessThreat(Player* bot, Unit* alythess)
{
    Player* alythessTank = GetAlythessTank(bot);
    if (!alythessTank || alythessTank == bot || !alythessTank->IsAlive())
        return false;

    auto& threatMgr = alythess->GetThreatMgr();
    if (!threatMgr.IsThreatenedBy(alythessTank))
        return false;

    return HasClosedOnTankThreat(
        alythess, bot, threatMgr.GetThreat(alythessTank), ALYTHESS_THREAT_HOLD_RATIO);
}

} // end anonymous namespace

// Each twin, if it is on the bot's threat list. Alythess stands for the encounter boss, so she is
// also found only while the encounter is in progress.
Unit* FindAlythess(Player* bot)
{
    return GetSwpBoss(bot, SwpBosses::DATA_EREDAR_TWINS);
}

Unit* FindSacrolash(Player* bot)
{
    return FindThreatTarget(bot, "lady sacrolash");
}

Position GetAlythessTankPosition(Unit* alythess, uint8 index)
{
    if (index == ALYTHESS_TANK_POSITIONS.size() - 1 && alythess &&
        alythess->HasAura(Id(SwpSpells::SPELL_EMPOWER)))
    {
        return GetAdjustedPosition(alythess, ALYTHESS_EMPOWERED_LAST_TANK_POSITION);
    }

    return GetAdjustedPosition(alythess, ALYTHESS_TANK_POSITIONS[index]);
}

// Where a bot that has pulled aggro on Alythess (other than her tank) waits.
Position GetEredarTwinsStepAsidePosition(Unit* alythess, bool onBalcony)
{
    return onBalcony ? EREDAR_TWINS_P1_RANGED_ASIDE_POSITION :
        GetAdjustedPosition(alythess, EREDAR_TWINS_FLOOR_ASIDE_POSITION);
}

// A fallback, else the bot's phase 2 position, or the next waypoint while the straight line to it
// crosses the Alythess tank positions.
// Every waypoint leads to the stack waypoint, from which the straight line to the bot's position is
// clear. The position 4 waypoint serves the landing and the floor step-aside; from Sacrolash's
// side its line crosses the tank positions, so bots there go around positions 2 and 3, clear of the
// floor Conflagration position. A bot nearer the position 0 waypoint than the position 2 one goes
// around position 0 instead.
Position GetEredarTwinsPhase2RouteTarget(PlayerbotAI* botAI, Unit* alythess)
{
    if (std::optional<Position> const fallback = GetEredarTwinsPhase2Fallback(botAI, alythess))
        return *fallback;

    Player* bot = botAI->GetBot();

    Position const destination = GetEredarTwinsPhase2Position(bot, alythess);
    Position const stackWaypoint = GetAdjustedPosition(alythess, EREDAR_TWINS_P2_STACK_WAYPOINT);
    Position const position0Waypoint =
        GetAdjustedPosition(alythess, EREDAR_TWINS_P2_POSITION_0_WAYPOINT);
    Position const position4Waypoint =
        GetAdjustedPosition(alythess, EREDAR_TWINS_P2_POSITION_4_WAYPOINT);
    Position const position3Waypoint =
        GetAdjustedPosition(alythess, EREDAR_TWINS_P2_POSITION_3_WAYPOINT);
    Position const position2Waypoint =
        GetAdjustedPosition(alythess, EREDAR_TWINS_P2_POSITION_2_WAYPOINT);
    constexpr float arrival = EREDAR_TWINS_WAYPOINT_REACHED_DISTANCE;

    // A bot on the leg between two route points keeps heading for the second, since the straight
    // line to it can pass just inside the clearance there.
    auto const isOnLeg = [bot](Position const& from, Position const& to)
    {
        return bot->GetExactDist2d(from) + bot->GetExactDist2d(to) <=
            from.GetExactDist2d(to) + EREDAR_TWINS_ROUTE_LEG_TOLERANCE;
    };

    if (IsClearOfAlythessTankPositions(bot, alythess, destination) ||
        isOnLeg(stackWaypoint, destination) || bot->GetExactDist2d(stackWaypoint) <= arrival)
    {
        return destination;
    }

    if (IsClearOfAlythessTankPositions(bot, alythess, stackWaypoint) ||
        isOnLeg(position0Waypoint, stackWaypoint) || isOnLeg(position4Waypoint, stackWaypoint) ||
        bot->GetExactDist2d(position0Waypoint) <= arrival ||
        bot->GetExactDist2d(position4Waypoint) <= arrival)
    {
        return stackWaypoint;
    }

    if (IsClearOfAlythessTankPositions(bot, alythess, position4Waypoint) ||
        isOnLeg(position3Waypoint, position4Waypoint) ||
        bot->GetExactDist2d(position3Waypoint) <= arrival)
    {
        return position4Waypoint;
    }

    if (IsClearOfAlythessTankPositions(bot, alythess, position3Waypoint) ||
        isOnLeg(position2Waypoint, position3Waypoint) ||
        bot->GetExactDist2d(position2Waypoint) <= arrival)
    {
        return position3Waypoint;
    }

    return bot->GetExactDist2d(position0Waypoint) < bot->GetExactDist2d(position2Waypoint) ?
        position0Waypoint : position2Waypoint;
}

bool UpdateEredarTwinsClassRoleAnnouncement(PlayerbotAI* botAI)
{
    SwpInstanceState& state = SwpState(botAI->GetBot()->GetInstanceId());
    return UpdateClassRoleAnnouncement(
        botAI, Id(SwpNpcs::NPC_GRAND_WARLOCK_ALYTHESS), ALYTHESS_START_POSITION,
        EREDAR_TWINS_CLASS_ROLE_ANNOUNCE_DISTANCE, EREDAR_TWINS_CLASS_ROLE_REARM_DISTANCE, {
            { ALYTHESS_PALADIN_TANK_ROLE, state.alythessPaladinTank },
        });
}

// Alythess is tanked by a protection paladin chosen by the class role rules. If none was ever
// chosen, the main tank tanks her, whatever its class.
Player* GetAlythessTank(Player* player)
{
    SwpInstanceState const* state = FindSwpState(player->GetInstanceId());
    if (!state || !state->alythessPaladinTank.choice)
        return nullptr;

    ClassRoleAssignment const& assignment = state->alythessPaladinTank;
    if (!GetClassRolePlayerGuid(assignment).IsEmpty())
        return GetClassRolePlayer(player, assignment);

    if (assignment.announcedChoice && !assignment.announcedChoice->guid.IsEmpty())
        return nullptr;

    Player* mainTank = GetGroupMainTank(player);
    return mainTank && PlayerbotAI::IsTank(mainTank) ? mainTank : nullptr;
}

bool IsAlythessTank(Player* player)
{
    return player && PlayerbotAI::IsTank(player) && GetAlythessTank(player) == player;
}

// Alythess is attacking the player, who isn't her tank.
bool IsHoldingAlythessAggro(Player* player, Unit* alythess)
{
    return player && alythess && alythess->GetVictim() == player && !IsAlythessTank(player);
}

// The main tank, else the first living assist tank, and never the Alythess tank.
Player* GetSacrolashPullTank(Player* bot)
{
    Player* alythessTank = GetAlythessTank(bot);
    Player* mainTank = GetGroupMainTank(bot);
    if (mainTank && PlayerbotAI::IsTank(mainTank) && mainTank != alythessTank)
        return mainTank;

    for (uint8 index = 0; Player* assistTank = GetGroupAssistTank(bot, index); ++index)
    {
        if (assistTank != alythessTank)
            return assistTank;
    }

    return nullptr;
}

// Sacrolash is attacked by every tank except the one assigned to Alythess.
bool IsSacrolashTank(Player* player)
{
    return PlayerbotAI::IsTank(player) && GetAlythessTank(player) != player;
}

// The second-highest Sacrolash tank on her threat list, or the highest if there is only one.
Player* GetSacrolashSecondTank(Player* bot, Unit* sacrolash)
{
    Player* alythessTank = GetAlythessTank(bot);
    Player* highestTank = nullptr;
    Player* secondTank = nullptr;
    float highestThreat = 0.0f;
    float secondThreat = 0.0f;

    auto const threatList = sacrolash->GetThreatMgr().GetUnsortedThreatList();
    for (auto itr = threatList.begin(); itr != threatList.end(); ++itr)
    {
        ThreatReference const* threatRef = *itr;
        if (!threatRef || !threatRef->IsAvailable())
            continue;

        Unit* victim = threatRef->GetVictim();
        Player* threatPlayer = victim ? victim->ToPlayer() : nullptr;

        if (!threatPlayer || !threatPlayer->IsAlive() || threatPlayer == alythessTank ||
            !PlayerbotAI::IsTank(threatPlayer))
        {
            continue;
        }

        float const threat = threatRef->GetThreat();
        if (!highestTank || threat > highestThreat)
        {
            secondTank = highestTank;
            secondThreat = highestThreat;
            highestTank = threatPlayer;
            highestThreat = threat;
        }
        else if (!secondTank || threat > secondThreat)
        {
            secondTank = threatPlayer;
            secondThreat = threat;
        }
    }

    return secondTank ? secondTank : highestTank;
}

// The first living bot hunter in group order, who misdirects Alythess at the pull.
bool IsAlythessPullMisdirectHunter(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) &&
            member->getClass() == CLASS_HUNTER && GET_PLAYERBOT_AI(member))
        {
            return member == bot;
        }
    }

    return false;
}

// The first EREDAR_TWINS_DPS_HOLD_MS after the pull, for the tanks to get aggro.
bool IsEredarTwinsStartHoldWindowActive(Player* bot)
{
    EredarTwinsEncounterState const* state = FindEredarTwinsState(bot->GetInstanceId());
    if (state && state->dpsHoldStartMs &&
        getMSTimeDiff(*state->dpsHoldStartMs, getMSTime()) >= EREDAR_TWINS_DPS_HOLD_MS)
    {
        return false;
    }

    return FindSacrolash(bot);
}

bool IsEredarTwinsStartHoldActive(Player* bot)
{
    return !PlayerbotAI::IsTank(bot) && IsEredarTwinsStartHoldWindowActive(bot);
}

EredarTwinsThreatHolds FindEredarTwinsThreatHolds(Player* bot)
{
    EredarTwinsThreatHolds holds;
    if (PlayerbotAI::IsHeal(bot))
        return holds;

    // Fine to exclude all tanks for Sacrolash because the Alythess tank never attacks her.
    Unit* sacrolash = FindSacrolash(bot);
    Player* sacrolashTank =
        sacrolash && !PlayerbotAI::IsTank(bot) ? GetSacrolashSecondTank(bot, sacrolash) : nullptr;
    if (sacrolashTank && HasClosedOnTankThreat(
            sacrolash, bot, sacrolash->GetThreatMgr().GetThreat(sacrolashTank),
            SACROLASH_THREAT_HOLD_RATIO))
    {
        holds.sacrolash = sacrolash->GetGUID();
    }

    Unit* alythess = FindAlythess(bot);
    if (alythess && ShouldHoldAlythessThreat(bot, alythess))
        holds.alythess = alythess->GetGUID();

    return holds;
}

GuidVector FindEredarTwinsBlazeGuids(Player* bot)
{
    return FindGameObjectGuidsAround(
        bot, EREDAR_TWINS_ROOM_CENTER, BLAZE_SEARCH_RADIUS, { Id(SwpObjects::GO_BLAZE) });
}

bool IsAlythessTankPositionSafe(PlayerbotAI* botAI, Position const& position)
{
    return IsClearOfBlaze(botAI, position, BLAZE_CLEARANCE);
}

// The target of a twin's Conflagration cast, once the reaction delay has passed. Alythess casts it
// while Sacrolash lives; Sacrolash casts it if Alythess dies (but this strategy kills Sacrolash
// first). The cast is read live; once it ends, the twin's next cast replaces it, so the missile's
// flight comes from the record the spell listener writes.
ObjectGuid GetEredarTwinsConflagrationTargetGuid(Unit* alythess, Unit* sacrolash)
{
    for (Unit* twin : { alythess, sacrolash })
    {
        Spell* spell = twin ? twin->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
        if (spell && spell->m_spellInfo->Id == Id(SwpSpells::SPELL_CONFLAGRATION) &&
            spell->GetCastTime() - spell->GetCastTimeRemaining() >= CONFLAGRATION_DELAY_MS)
        {
            return spell->m_targets.GetUnitTargetGUID();
        }
    }

    Unit* twin = alythess ? alythess : sacrolash;
    EredarTwinsEncounterState const* state =
        twin ? FindEredarTwinsState(twin->GetInstanceId()) : nullptr;
    if (!state || !state->conflagrationImpact ||
        getMSTimeDiff(state->conflagrationImpact->recordedMs, getMSTime()) >=
            CONFLAGRATION_IMPACT_WINDOW_MS)
    {
        return ObjectGuid::Empty;
    }

    return state->conflagrationImpact->targetGuid;
}

bool IsEredarTwinsConflagrationTarget(Player* bot, Unit* alythess, Unit* sacrolash)
{
    return GetEredarTwinsConflagrationTargetGuid(alythess, sacrolash) == bot->GetGUID();
}

bool IsEredarTwinsConflagrationActive(Player* bot, Unit* alythess, Unit* sacrolash)
{
    if (!GetEredarTwinsConflagrationTargetGuid(alythess, sacrolash).IsEmpty())
        return true;

    EredarTwinsEncounterState const* state = FindEredarTwinsState(bot->GetInstanceId());
    if (!state || !state->conflagrationImpact)
        return false;

    Player* target = ObjectAccessor::GetPlayer(*bot, state->conflagrationImpact->targetGuid);
    return target && target->HasAura(Id(SwpSpells::SPELL_CONFLAGRATION));
}

// Another player, targeted by Conflagration but stunned by a Shadow Image's Shadowfury. Images are
// Sacrolash's summons and despawn with her.
Player* FindEredarTwinsStunnedConflagrationTarget(Player* bot)
{
    Unit* sacrolash = FindSacrolash(bot);
    if (!sacrolash)
        return nullptr;

    ObjectGuid const targetGuid =
        GetEredarTwinsConflagrationTargetGuid(FindAlythess(bot), sacrolash);
    if (targetGuid.IsEmpty() || targetGuid == bot->GetGUID())
        return nullptr;

    Player* target = ObjectAccessor::GetPlayer(*bot, targetGuid);
    return target && target->HasAura(Id(SwpSpells::SPELL_SHADOWFURY)) ? target : nullptr;
}

// Records a completed Conflagration cast (a Vanish that stops it never completes it).
void RecordEredarTwinsConflagrationImpact(Player* target)
{
    EredarTwinsState(target->GetInstanceId()).conflagrationImpact =
        EredarTwinsConflagrationImpact{ target->GetGUID(), getMSTime() };
}

// Shared encounter state

EredarTwinsEncounterState& EredarTwinsState(uint32 instanceId)
{
    std::optional<EredarTwinsEncounterState>& state = SwpState(instanceId).eredarTwins;
    if (!state)
        state.emplace();

    return *state;
}

EredarTwinsEncounterState* FindEredarTwinsState(uint32 instanceId)
{
    SwpInstanceState* state = FindSwpState(instanceId);
    return state && state->eredarTwins ? &*state->eredarTwins : nullptr;
}

}
