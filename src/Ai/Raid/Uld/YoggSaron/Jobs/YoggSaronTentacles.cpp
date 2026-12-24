/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTentacles.h"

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
#include "YoggSaronBrain.h"

namespace UldYoggSaron
{
bool YoggSaronConstrictorHolding(Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_CONSTRICTOR_TENTACLE)
        return false;

    Vehicle* seat = unit->GetVehicleKit();
    return seat && seat->IsVehicleInUse();
}

namespace
{
bool YoggSaronPowerChannelling(Unit* crusher)
{
    Spell const* channel = crusher->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->GetSpellInfo()->Id == SPELL_DIMINISH_POWER &&
           channel->getState() == SPELL_STATE_CASTING;
}
}

std::vector<Unit*> GetYoggSaronChannellingCrushers(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_CRUSH_RANGE);

    std::vector<Unit*> channelling;
    for (Creature* crusher : crushers)
        if (crusher->IsAlive() && YoggSaronPowerChannelling(crusher))
            channelling.push_back(crusher);

    return channelling;
}

std::vector<char const*> YoggSaronJudgementSpells(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN)
        return {};

    return {"judgement of wisdom", "judgement of light", "judgement of justice"};
}

namespace
{
bool YoggSaronPowerBreaker(Player* member, Player* bot)
{
    return IsYoggSaronBot(member) && member->IsAlive() && member->GetMap() == bot->GetMap() &&
           PlayerbotAI::IsTank(member) && YoggSaronRoomOf(member) == YOGG_SARON_ROOM_ARENA &&
           !member->GetVehicle() && !member->IsCharmed() &&
           !member->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED);
}

bool YoggSaronPowerCarriedBelow(Player* bot, Unit* crusher)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->GetMap() == bot->GetMap() &&
            member->HasAura(SPELL_ILLUSION_ROOM) && member->HasAura(SPELL_DIMINISH_POWER, crusher->GetGUID()))
            return true;
    }

    return false;
}

bool YoggSaronPowerSpotOnPlatform(float x, float y)
{
    float const fromMiddle = ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y);
    return fromMiddle >= ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS &&
           fromMiddle <= ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE;
}

Position YoggSaronPowerBreakSpot(Player* bot, Creature* crusher)
{
    float const standoff = crusher->GetMeleeRange(bot) - ULDUAR_YOGG_SARON_POWER_BREAK_MELEE_SLACK;
    float const arc = ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC * static_cast<float>(M_PI) / 180.0f;

    std::vector<Position> raid;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member != bot && member->IsAlive() && member->GetMap() == bot->GetMap() &&
                YoggSaronRoomOf(member) == YOGG_SARON_ROOM_ARENA &&
                crusher->GetExactDist2d(member) <= ULDUAR_YOGG_SARON_CRUSH_RANGE)
                raid.push_back(member->GetPosition());
        }
    }

    auto const at = [crusher](float bearing, float distance)
    {
        return Position(crusher->GetPositionX() + std::cos(bearing) * distance,
                        crusher->GetPositionY() + std::sin(bearing) * distance, crusher->GetPositionZ());
    };

    bool found = false;
    Position best = at(crusher->GetAngle(bot), standoff);
    std::size_t bestInCone = 0;
    float bestWalk = 0.0f;
    for (uint32 step = 0; step < ULDUAR_YOGG_SARON_POWER_BREAK_BEARINGS; ++step)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * step / ULDUAR_YOGG_SARON_POWER_BREAK_BEARINGS;
        Position const spot = at(bearing, standoff);
        Position const exit = at(bearing, ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS);
        if (!YoggSaronPowerSpotOnPlatform(spot.GetPositionX(), spot.GetPositionY()) ||
            !YoggSaronPowerSpotOnPlatform(exit.GetPositionX(), exit.GetPositionY()))
            continue;

        std::size_t const inCone = static_cast<std::size_t>(std::count_if(
            raid.begin(), raid.end(),
            [crusher, bearing, arc](Position const& member)
            {
                float offset = Position::NormalizeOrientation(crusher->GetAngle(&member) - bearing);
                if (offset > static_cast<float>(M_PI))
                    offset = 2.0f * static_cast<float>(M_PI) - offset;

                return offset <= arc;
            }));
        float const walk = bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY());
        if (!found || inCone < bestInCone || (inCone == bestInCone && walk < bestWalk))
        {
            found = true;
            best = spot;
            bestInCone = inCone;
            bestWalk = walk;
        }
    }

    return best;
}

Position YoggSaronPowerBreakExit(Player* bot, Creature* crusher)
{
    float const toward = crusher->GetAngle(bot);
    constexpr float turns[] = {0.0f, 0.5236f, -0.5236f, 1.0472f, -1.0472f, 1.5708f, -1.5708f};

    for (float const turn : turns)
    {
        float const bearing = toward + turn;
        float const x = crusher->GetPositionX() + std::cos(bearing) * ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS;
        float const y = crusher->GetPositionY() + std::sin(bearing) * ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS;
        if (YoggSaronPowerSpotOnPlatform(x, y))
            return Position(x, y, bot->GetPositionZ());
    }

    return Position(crusher->GetPositionX() + std::cos(toward) * ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS,
                    crusher->GetPositionY() + std::sin(toward) * ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS,
                    bot->GetPositionZ());
}

Creature* YoggSaronPowerBreakClaim(Player* bot, YoggSaronEncounterState& state)
{
    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, ULDUAR_YOGG_SARON_POWER_BREAK_SEARCH_RADIUS);
    crushers.remove_if(
        [bot](Creature* crusher)
        {
            return !crusher->IsAlive() || !YoggSaronPowerChannelling(crusher) ||
                   !YoggSaronPowerCarriedBelow(bot, crusher);
        });
    if (crushers.empty())
        return nullptr;

    std::vector<Player*> unclaimed{bot};
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member != bot && YoggSaronPowerBreaker(member, bot) &&
                !state.powerBreaks.count(member->GetGUID()))
                unclaimed.push_back(member);
        }
    }

    auto const taken = [bot, &state](Creature* crusher)
    {
        for (auto const& [owner, held] : state.powerBreaks)
        {
            if (held.out || held.crusher != crusher->GetGUID() || owner == bot->GetGUID())
                continue;

            Player* tank = ObjectAccessor::GetPlayer(*bot, owner);
            if (tank && YoggSaronPowerBreaker(tank, bot))
                return true;
        }

        return false;
    };

    Creature* pick = nullptr;
    for (Creature* crusher : crushers)
    {
        if (taken(crusher))
            continue;

        Player* nearest = nullptr;
        for (Player* tank : unclaimed)
        {
            float const gap = tank->GetExactDist2d(crusher);
            float const best = nearest ? nearest->GetExactDist2d(crusher) : 0.0f;
            if (!nearest || gap < best || (!(best < gap) && tank->GetGUID() < nearest->GetGUID()))
                nearest = tank;
        }

        if (nearest == bot && (!pick || bot->GetExactDist2d(crusher) < bot->GetExactDist2d(pick)))
            pick = crusher;
    }

    if (!pick)
        return nullptr;

    YoggSaronEncounterState::PowerBreak& claim = state.powerBreaks[bot->GetGUID()];
    claim = YoggSaronEncounterState::PowerBreak();
    claim.crusher = pick->GetGUID();
    claim.spot = YoggSaronPowerBreakSpot(bot, pick);

    return pick;
}
}

void UpdateYoggSaronPowerBreak(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    bool const live = YoggSaronInPhase2(botAI) && YoggSaronPowerBreaker(bot, bot);

    YoggSaronPowerBreakStep step = YOGG_SARON_POWER_BREAK_NONE;

    auto const own = state.powerBreaks.find(bot->GetGUID());
    if (own != state.powerBreaks.end())
    {
        YoggSaronEncounterState::PowerBreak& held = own->second;
        Creature* crusher = ObjectAccessor::GetCreature(*bot, held.crusher);
        bool const usable = live && crusher && crusher->IsAlive() && !crusher->HasAura(SPELL_SHATTERED_ILLUSION);
        bool const inReach =
            usable && bot->GetExactDist2d(crusher) < ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS;

        if (!usable)
            step = YOGG_SARON_POWER_BREAK_NONE;
        else if (held.out)
            step = inReach && getMSTimeDiff(held.outMs, getMSTime()) < ULDUAR_YOGG_SARON_POWER_BREAK_OUT_MS
                       ? YOGG_SARON_POWER_BREAK_OUT
                       : YOGG_SARON_POWER_BREAK_NONE;
        else if (YoggSaronPowerChannelling(crusher) && YoggSaronPowerCarriedBelow(bot, crusher))
            step = bot->GetExactDist2d(held.spot) <= ULDUAR_YOGG_SARON_POWER_BREAK_ARRIVED_RADIUS
                       ? YOGG_SARON_POWER_BREAK_HIT
                       : YOGG_SARON_POWER_BREAK_WALK;
        else if (inReach)
        {
            held.out = true;
            held.outMs = getMSTime();
            held.exit = YoggSaronPowerBreakExit(bot, crusher);
            step = YOGG_SARON_POWER_BREAK_OUT;
        }

        if (step == YOGG_SARON_POWER_BREAK_NONE)
            state.powerBreaks.erase(own);
    }

    if (step == YOGG_SARON_POWER_BREAK_NONE && live)
        YoggSaronPowerBreakClaim(bot, state);
}

YoggSaronPowerBreakStep YoggSaronPowerBreakPlan(PlayerbotAI* botAI, Unit*& target, Position& spot)
{
    Player* bot = botAI->GetBot();
    target = nullptr;
    if (!PlayerbotAI::IsTank(bot))
        return YOGG_SARON_POWER_BREAK_NONE;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    bool const live = YoggSaronInPhase2(botAI) && YoggSaronPowerBreaker(bot, bot);

    YoggSaronPowerBreakStep step = YOGG_SARON_POWER_BREAK_NONE;
    Creature* crusher = nullptr;

    YoggSaronEncounterState::PowerBreak const* held = nullptr;
    if (state)
    {
        auto const own = state->powerBreaks.find(bot->GetGUID());
        if (own != state->powerBreaks.end())
            held = &own->second;
    }

    if (held)
    {
        crusher = ObjectAccessor::GetCreature(*bot, held->crusher);
        bool const usable = live && crusher && crusher->IsAlive() && !crusher->HasAura(SPELL_SHATTERED_ILLUSION);
        bool const inReach =
            usable && bot->GetExactDist2d(crusher) < ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS;

        if (!usable)
            step = YOGG_SARON_POWER_BREAK_NONE;
        else if (held->out)
            step = inReach && getMSTimeDiff(held->outMs, getMSTime()) < ULDUAR_YOGG_SARON_POWER_BREAK_OUT_MS
                       ? YOGG_SARON_POWER_BREAK_OUT
                       : YOGG_SARON_POWER_BREAK_NONE;
        else if (YoggSaronPowerChannelling(crusher) && YoggSaronPowerCarriedBelow(bot, crusher))
            step = bot->GetExactDist2d(held->spot) <= ULDUAR_YOGG_SARON_POWER_BREAK_ARRIVED_RADIUS
                       ? YOGG_SARON_POWER_BREAK_HIT
                       : YOGG_SARON_POWER_BREAK_WALK;

        if (step == YOGG_SARON_POWER_BREAK_NONE)
            crusher = nullptr;
        else
            spot = step == YOGG_SARON_POWER_BREAK_OUT ? held->exit : held->spot;
    }

    target = crusher;
    return step;
}

std::vector<char const*> YoggSaronPowerBreakStrikes(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return {"shield slam", "revenge", "devastate"};
        case CLASS_PALADIN:
            return {"shield of righteousness"};
        case CLASS_DEATH_KNIGHT:
            return {"plague strike", "death strike", "blood strike"};
        case CLASS_DRUID:
            return {"mangle (bear)", "lacerate"};
        default:
            return {};
    }
}

namespace
{
bool YoggSaronCrusherCanSwing(PlayerbotAI* botAI, Creature* crusher)
{
    if (YoggSaronCrusherStunHolds(botAI, crusher))
        return false;

    Unit* victim = crusher->GetVictim();

    return victim && victim->IsAlive() && crusher->IsWithinMeleeRange(victim);
}
}

std::vector<Position> GetYoggSaronCrushWedges(PlayerbotAI* botAI, float searchRadius)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, searchRadius);

    std::vector<Position> wedges;
    for (Creature* crusher : crushers)
    {
        if (!crusher->IsAlive() || crusher->GetVictim() == bot)
            continue;

        if (!YoggSaronCrusherCanSwing(botAI, crusher))
            continue;

        wedges.push_back(crusher->GetPosition());
    }

    return wedges;
}

bool InYoggSaronCrushWedge(std::vector<Position> const& wedges, float x, float y, float arcDegrees)
{
    float const arc = arcDegrees * static_cast<float>(M_PI) / 180.0f;

    for (Position const& wedge : wedges)
    {
        if (wedge.GetExactDist2d(x, y) > ULDUAR_YOGG_SARON_CRUSH_RANGE)
            continue;

        float const bearing = std::atan2(y - wedge.GetPositionY(), x - wedge.GetPositionX());
        float offset = Position::NormalizeOrientation(bearing - wedge.GetOrientation());
        if (offset > static_cast<float>(M_PI))
            offset = 2.0f * static_cast<float>(M_PI) - offset;

        if (offset <= arc)
            return true;
    }

    return false;
}

std::vector<Position> GetYoggSaronCrusherReaches(PlayerbotAI* botAI, float searchRadius)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE, searchRadius);

    bool const melee = PlayerbotAI::IsMelee(bot);

    std::vector<Position> reaches;
    for (Creature* crusher : crushers)
    {
        if (!crusher->IsAlive())
            continue;

        if (melee &&
            (!crusher->HasAura(SPELL_SHATTERED_ILLUSION) || YoggSaronCrusherStunHolds(botAI, crusher)))
            continue;

        reaches.push_back(crusher->GetPosition());
    }

    return reaches;
}

bool YoggSaronCrusherStunHolds(PlayerbotAI* botAI, Unit* crusher)
{
    if (!crusher || !crusher->IsAlive() || !crusher->HasAura(SPELL_SHATTERED_ILLUSION))
        return false;

    Creature* brain = YoggSaronNearestCreature(botAI, NPC_BRAIN);
    if (!brain || !brain->IsAlive())
        return false;

    bool const held = brain->GetHealthPct() > ULDUAR_YOGG_SARON_BRAIN_HOLD_GUARD_PCT &&
                      YoggSaronBrainHoldInForce(botAI->GetBot());
    if (!held && brain->GetHealthPct() <= ULDUAR_YOGG_SARON_STUN_BRAIN_FLOOR_PCT)
        return false;

    uint32 const lead = held ? ULDUAR_YOGG_SARON_BRAIN_RESUME_MS + ULDUAR_YOGG_SARON_STUN_EXIT_LEAD_MS
                             : ULDUAR_YOGG_SARON_STUN_EXIT_LEAD_MS;

    Spell* induceMadness = brain->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return induceMadness && induceMadness->m_spellInfo->Id == SPELL_INDUCE_MADNESS &&
           induceMadness->GetCastTimeRemaining() > static_cast<int32>(lead);
}

bool YoggSaronInSwingingCrusherReach(PlayerbotAI* botAI, float slack)
{
    Player* bot = botAI->GetBot();

    std::list<Creature*> crushers;
    bot->GetCreatureListWithEntryInGrid(crushers, NPC_CRUSHER_TENTACLE,
                                        ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS + slack);

    for (Creature* crusher : crushers)
        if (crusher->IsAlive() && bot->GetExactDist2d(crusher) <= crusher->GetMeleeRange(bot) + slack &&
            !YoggSaronCrusherStunHolds(botAI, crusher))
            return true;

    return false;
}

bool YoggSaronInCrusherReach(PlayerbotAI* botAI, float radius)
{
    Player* bot = botAI->GetBot();

    for (Position const& reach : GetYoggSaronCrusherReaches(botAI, radius))
        if (reach.GetExactDist2d(bot) <= radius)
            return true;

    return false;
}

Player* YoggSaronSqueezeVictim(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    uint32 const squeeze = sSpellMgr->GetSpellIdForDifficulty(SPELL_SQUEEZE, bot);

    Player* victim = nullptr;
    float best = 0.0f;
    float bestDistance = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->HasAura(squeeze))
            continue;

        float const distance = bot->GetExactDist2d(member);
        if (distance > ULDUAR_YOGG_SARON_HAND_OF_PROTECTION_RANGE)
            continue;

        float const health = member->GetHealthPct();
        if (!victim || health < best || (health == best && distance < bestDistance))
        {
            victim = member;
            best = health;
            bestDistance = distance;
        }
    }

    return victim;
}
}
