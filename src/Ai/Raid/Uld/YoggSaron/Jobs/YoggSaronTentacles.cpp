/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTentacles.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Vehicle.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronBrain.h"
#include "YoggSaronState.h"
#include <algorithm>
#include <cmath>

namespace UldYoggSaron
{
namespace
{
constexpr uint32 SPELL_FORBEARANCE = 25771;

enum class BreakStep : uint8
{
    None,
    Walk,
    Hit,
    Out,
};

struct BreakPlan
{
    BreakStep step = BreakStep::None;
    Creature* crusher = nullptr;
    Position spot;
};

using PowerBreak = YoggSaronEncounterState::PowerBreak;

std::vector<Creature*> CrushersAround(Player* bot, float radius)
{
    return LivingAround(bot, {NPC_CRUSHER_TENTACLE}, radius);
}

bool Channelling(Creature* crusher)
{
    Spell const* channel = crusher->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return channel && channel->GetSpellInfo()->Id == SPELL_DIMINISH_POWER && channel->getState() == SPELL_STATE_CASTING;
}

template <class Land>
bool Judge(Player* bot, Land const& land)
{
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    for (Creature* crusher : CrushersAround(bot, ULDUAR_YOGG_SARON_CRUSH_RANGE))
        if (Channelling(crusher))
            for (char const* spell : {"judgement of wisdom", "judgement of light", "judgement of justice"})
                if (land(bot, spell, crusher))
                    return true;

    return false;
}

bool MayBreak(Player* member, Player* bot)
{
    return IsYoggSaronBot(member) && member->IsAlive() && member->GetMap() == bot->GetMap() &&
           PlayerbotAI::IsTank(member) && OnPlatformLevel(member) && !member->GetVehicle() && !member->IsCharmed() &&
           !member->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_FLEEING | UNIT_STATE_CONFUSED);
}

bool CarriedBelow(Player* bot, Creature* crusher)
{
    return std::ranges::any_of(LivingRaiders(bot),
                               [crusher](Player* member)
                               {
                                   return member->HasAura(SPELL_ILLUSION_ROOM) &&
                                          member->HasAura(SPELL_DIMINISH_POWER, crusher->GetGUID());
                               });
}

Position BesideCrusher(Creature* crusher, float bearing, float distance)
{
    return Position(crusher->GetPositionX() + std::cos(bearing) * distance,
                    crusher->GetPositionY() + std::sin(bearing) * distance, crusher->GetPositionZ());
}

bool OnPlatform(Position const& spot)
{
    float const fromMiddle = ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(spot);
    return fromMiddle >= ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS &&
           fromMiddle <= ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE;
}

Position BreakSpot(Player* bot, Creature* crusher)
{
    float const standoff = crusher->GetMeleeRange(bot) - ULDUAR_YOGG_SARON_POWER_BREAK_MELEE_SLACK;
    float const arc = ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC * static_cast<float>(M_PI) / 180.0f;

    std::vector<Player*> raid = LivingRaiders(bot);
    std::erase_if(raid,
                  [&](Player* member)
                  {
                      return member == bot || !OnPlatformLevel(member) ||
                             crusher->GetExactDist2d(member) > ULDUAR_YOGG_SARON_CRUSH_RANGE;
                  });

    Position best = BesideCrusher(crusher, crusher->GetAngle(bot), standoff);
    std::optional<std::pair<std::ptrdiff_t, float>> bestCost;
    for (uint32 step = 0; step < ULDUAR_YOGG_SARON_POWER_BREAK_BEARINGS; ++step)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * step / ULDUAR_YOGG_SARON_POWER_BREAK_BEARINGS;
        Position const spot = BesideCrusher(crusher, bearing, standoff);
        if (!OnPlatform(spot) ||
            !OnPlatform(BesideCrusher(crusher, bearing, ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS)))
            continue;

        auto const inCone = std::ranges::count_if(
            raid, [&](Player* member) { return YoggSaronHeadingGap(crusher->GetAngle(member), bearing) <= arc; });
        std::pair const cost(inCone, bot->GetExactDist2d(spot));
        if (!bestCost || cost < *bestCost)
        {
            best = spot;
            bestCost = cost;
        }
    }

    return best;
}

Position BreakExit(Player* bot, Creature* crusher)
{
    constexpr float turns[] = {0.0f, 0.5236f, -0.5236f, 1.0472f, -1.0472f, 1.5708f, -1.5708f};
    auto const at = [&](float turn)
    {
        Position exit =
            BesideCrusher(crusher, crusher->GetAngle(bot) + turn, ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS);
        exit.m_positionZ = bot->GetPositionZ();
        return exit;
    };

    auto const open = std::ranges::find_if(turns, [&](float turn) { return OnPlatform(at(turn)); });
    return at(open != std::end(turns) ? *open : 0.0f);
}

Creature* HeldCrusher(Player* bot, PowerBreak const& held)
{
    Creature* crusher = ObjectAccessor::GetCreature(*bot, held.crusher);
    return YoggSaronInPhase2(bot) && MayBreak(bot, bot) && crusher && crusher->IsAlive() &&
                   !crusher->HasAura(SPELL_SHATTERED_ILLUSION)
               ? crusher
               : nullptr;
}

bool InReach(Player* bot, Creature* crusher)
{
    return bot->GetExactDist2d(crusher) < ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS;
}

BreakStep StepOf(Player* bot, PowerBreak const& held, Creature* crusher)
{
    if (!crusher)
        return BreakStep::None;

    if (held.out)
        return InReach(bot, crusher) && getMSTimeDiff(held.outMs, getMSTime()) < ULDUAR_YOGG_SARON_POWER_BREAK_OUT_MS
                   ? BreakStep::Out
                   : BreakStep::None;

    if (!Channelling(crusher) || !CarriedBelow(bot, crusher))
        return BreakStep::None;

    return bot->GetExactDist2d(held.spot) <= ULDUAR_YOGG_SARON_POWER_BREAK_ARRIVED_RADIUS ? BreakStep::Hit
                                                                                         : BreakStep::Walk;
}

Creature* CrusherToClaim(YoggSaronEncounterState const& state, Player* bot)
{
    std::vector<Creature*> crushers = CrushersAround(bot, ULDUAR_YOGG_SARON_POWER_BREAK_SEARCH_RADIUS);
    std::erase_if(crushers, [bot](Creature* crusher) { return !Channelling(crusher) || !CarriedBelow(bot, crusher); });
    if (crushers.empty())
        return nullptr;

    std::vector<Player*> tanks = Raiders(bot);
    std::erase_if(tanks, [&](Player* member)
                  { return member == bot || !MayBreak(member, bot) || state.powerBreaks.contains(member->GetGUID()); });
    tanks.push_back(bot);

    auto const taken = [&](Creature* crusher)
    {
        return std::ranges::any_of(state.powerBreaks,
                                   [&](auto const& entry)
                                   {
                                       auto const& [owner, held] = entry;
                                       if (held.out || held.crusher != crusher->GetGUID() || owner == bot->GetGUID())
                                           return false;

                                       Player* tank = ObjectAccessor::GetPlayer(*bot, owner);
                                       return tank && MayBreak(tank, bot);
                                   });
    };
    auto const isMine = [&](Creature* crusher)
    {
        return Lowest(tanks, [](Player*) { return true; },
                      [crusher](Player* tank)
                      { return std::pair(tank->GetExactDist2d(crusher), tank->GetGUID()); }) == bot;
    };
    return Lowest(
        crushers, [&](Creature* crusher) { return !taken(crusher) && isMine(crusher); },
        [bot](Creature* crusher) { return bot->GetExactDist2d(crusher); });
}

BreakPlan PlanBreak(Player* bot)
{
    BreakPlan plan;
    if (!PlayerbotAI::IsTank(bot))
        return plan;

    if (YoggSaronEncounterState const* state = YoggSaronStateOf(bot))
        if (auto const own = state->powerBreaks.find(bot->GetGUID()); own != state->powerBreaks.end())
        {
            PowerBreak const& held = own->second;
            Creature* crusher = HeldCrusher(bot, held);
            plan.step = StepOf(bot, held, crusher);
            plan.crusher = plan.step == BreakStep::None ? nullptr : crusher;
            plan.spot = plan.step == BreakStep::Out ? held.exit : held.spot;
        }

    return plan;
}

std::vector<char const*> Strikes(Player* bot)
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

bool CanSwing(Player* bot, Creature* crusher)
{
    Unit* victim = crusher->GetVictim();
    return victim && victim->IsAlive() && crusher->IsWithinMeleeRange(victim) &&
           !YoggSaronCrusherStunHolds(bot, crusher);
}

uint32 SqueezeSpell(Player* bot) { return sSpellMgr->GetSpellIdForDifficulty(SPELL_SQUEEZE, bot); }

Player* SqueezedRaider(Player* bot)
{
    return Lowest(
        Raiders(bot),
        [bot, squeeze = SqueezeSpell(bot)](Player* member)
        {
            return member != bot && member->IsAlive() && member->HasAura(squeeze) &&
                   bot->GetExactDist2d(member) <= ULDUAR_YOGG_SARON_HAND_OF_PROTECTION_RANGE;
        },
        [bot](Player* member) { return std::pair(member->GetHealthPct(), bot->GetExactDist2d(member)); });
}
}

bool YoggSaronConstrictorHolding(Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_CONSTRICTOR_TENTACLE)
        return false;

    Vehicle* seat = unit->GetVehicleKit();
    return seat && seat->IsVehicleInUse();
}

bool YoggSaronCrusherStunHolds(Player* bot, Unit* crusher)
{
    if (!crusher || !crusher->IsAlive() || !crusher->HasAura(SPELL_SHATTERED_ILLUSION))
        return false;

    Creature* brain = LivingBrain(bot);
    if (!brain)
        return false;

    bool const held =
        brain->GetHealthPct() > ULDUAR_YOGG_SARON_BRAIN_HOLD_GUARD_PCT && YoggSaronBrainHoldInForce(bot);
    if (!held && brain->GetHealthPct() <= ULDUAR_YOGG_SARON_STUN_BRAIN_FLOOR_PCT)
        return false;

    uint32 const lead = ULDUAR_YOGG_SARON_STUN_EXIT_LEAD_MS + (held ? ULDUAR_YOGG_SARON_BRAIN_RESUME_MS : 0);
    Spell* induceMadness = brain->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return induceMadness && induceMadness->m_spellInfo->Id == SPELL_INDUCE_MADNESS &&
           induceMadness->GetCastTimeRemaining() > static_cast<int32>(lead);
}

std::vector<Position> GetYoggSaronCrushWedges(Player* bot, float searchRadius)
{
    std::vector<Position> wedges;
    for (Creature* crusher : CrushersAround(bot, searchRadius))
        if (crusher->GetVictim() != bot && CanSwing(bot, crusher))
            wedges.push_back(crusher->GetPosition());

    return wedges;
}

bool InYoggSaronCrushWedge(std::vector<Position> const& wedges, float x, float y, float arcDegrees)
{
    float const arc = arcDegrees * static_cast<float>(M_PI) / 180.0f;
    return std::ranges::any_of(
        wedges,
        [&](Position const& wedge)
        {
            float const bearing = std::atan2(y - wedge.GetPositionY(), x - wedge.GetPositionX());
            return wedge.GetExactDist2d(x, y) <= ULDUAR_YOGG_SARON_CRUSH_RANGE &&
                   YoggSaronHeadingGap(bearing, wedge.GetOrientation()) <= arc;
        });
}

std::vector<Position> GetYoggSaronCrusherReaches(Player* bot, float searchRadius)
{
    bool const melee = PlayerbotAI::IsMelee(bot);
    std::vector<Position> reaches;
    for (Creature* crusher : CrushersAround(bot, searchRadius))
        if (!melee || (crusher->HasAura(SPELL_SHATTERED_ILLUSION) && !YoggSaronCrusherStunHolds(bot, crusher)))
            reaches.push_back(crusher->GetPosition());

    return reaches;
}

bool YoggSaronInCrusherReach(Player* bot, float radius)
{
    return std::ranges::any_of(GetYoggSaronCrusherReaches(bot, radius),
                               [&](Position const& reach) { return reach.GetExactDist2d(bot) <= radius; });
}

bool YoggSaronInSwingingCrusherReach(Player* bot, float slack)
{
    return std::ranges::any_of(CrushersAround(bot, ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS + slack),
                               [&](Creature* crusher)
                               {
                                   return bot->GetExactDist2d(crusher) <= crusher->GetMeleeRange(bot) + slack &&
                                          !YoggSaronCrusherStunHolds(bot, crusher);
                               });
}

bool JudgementDue(Player* bot)
{
    return Judge(bot, [](Player* self, char const* spell, Unit* crusher)
                 { return AiOf(self)->CanCastSpell(spell, crusher); });
}

bool JudgeCrusher(Player* bot) { return Judge(bot, TryCast); }

void UpdateYoggSaronPowerBreak(YoggSaronEncounterState& state, Player* bot)
{
    if (auto const own = state.powerBreaks.find(bot->GetGUID()); own != state.powerBreaks.end())
    {
        PowerBreak& held = own->second;
        Creature* crusher = HeldCrusher(bot, held);
        if (StepOf(bot, held, crusher) != BreakStep::None)
            return;

        if (crusher && !held.out && InReach(bot, crusher))
        {
            held.out = true;
            held.outMs = getMSTime();
            held.exit = BreakExit(bot, crusher);
            return;
        }

        state.powerBreaks.erase(own);
    }

    if (!YoggSaronInPhase2(bot) || !MayBreak(bot, bot))
        return;

    if (Creature* crusher = CrusherToClaim(state, bot))
    {
        PowerBreak claim;
        claim.crusher = crusher->GetGUID();
        claim.spot = BreakSpot(bot, crusher);
        state.powerBreaks[bot->GetGUID()] = claim;
    }
}

bool PowerBreakDue(Player* bot)
{
    return PlayerbotAI::IsTank(bot) && AiOf(bot)->CanMove() && PlanBreak(bot).crusher;
}

bool BreakPower(YoggSaronFighter& legs, Player* bot)
{
    BreakPlan const plan = PlanBreak(bot);
    Creature* const crusher = plan.crusher;
    if (!crusher)
        return false;

    if (plan.step == BreakStep::Out)
    {
        if (bot->GetVictim() == crusher)
            bot->AttackStop();

        if (CurrentTargetOf(bot) == crusher)
            ClearTarget(bot);

        legs.GoTo(plan.spot);
        return true;
    }

    bool const walking =
        plan.step == BreakStep::Walk && YoggSaronWalkMakingProgress(bot, "powerbreak", plan.spot);
    if (walking)
        legs.GoTo(YoggSaronBodyRoute(bot, plan.spot));

    if (!bot->IsWithinMeleeRange(crusher))
        return walking;

    if (CurrentTargetOf(bot) != crusher || bot->GetVictim() != crusher)
        legs.Attack(crusher);

    for (char const* strike : Strikes(bot))
        if (TryCast(bot, strike, crusher))
            break;

    return true;
}

bool SqueezeEscapeDue(Player* bot)
{
    return (bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_MAGE) && YoggSaronEncounterActive(bot) &&
           bot->HasAura(SqueezeSpell(bot));
}

bool EscapeSqueeze(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_MAGE:
            return TryCast(bot, "ice block", bot);
        case CLASS_PALADIN:
            return TryCast(bot, "divine shield", bot);
        default:
            return false;
    }
}

bool SqueezeRescueDue(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && YoggSaronEncounterActive(bot) && !YoggSaronAreaTauntReserves(bot) &&
           !bot->HasAura(SqueezeSpell(bot)) && SqueezedRaider(bot);
}

bool RescueSqueezed(Player* bot)
{
    Player* victim = SqueezedRaider(bot);
    if (!victim || victim->HasAura(SPELL_FORBEARANCE) || !AiOf(bot)->CanCastSpell("hand of protection", victim) ||
        !ClaimYoggSaronSqueezeRescue(bot, victim))
        return false;

    return AiOf(bot)->CastSpell("hand of protection", victim);
}
}
