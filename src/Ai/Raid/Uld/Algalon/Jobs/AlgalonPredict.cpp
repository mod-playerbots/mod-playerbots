/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonPredict.h"
#include "AlgalonDodge.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "Timer.h"
#include <tuple>

namespace UldAlgalon
{
namespace
{
constexpr float AHEAD_FLOOR_PCT = 25.0f;
constexpr float LATER_SWING_SHARE = 0.6f;
constexpr size_t HEALERS_FOR_ONE_AHEAD = 2;

uint8 AheadRank(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PALADIN:
            return 0;
        case CLASS_DRUID:
            return 1;
        case CLASS_SHAMAN:
            return 2;
        default:
            return 3;
    }
}

bool PredictionOpen(AlgalonEncounterState const& state, Creature* boss, uint32 now)
{
    AlgalonPhase const phase = state.phase;
    return state.engaged && (phase == AlgalonPhase::One || phase == AlgalonPhase::Two) && !state.bigBangCasting &&
           !CurrentBigBang(boss) && !BossStillAfterBigBang(state, now);
}

std::vector<PredictiveHealing::Healer> PredictedHealers(AlgalonEncounterState const& state, Group* group)
{
    std::vector<Player*> bots;
    size_t count = 0;
    for (Player* member : Unphased(group))
    {
        if (!PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member))
            continue;

        ++count;
        if (IsBot(member))
            bots.push_back(member);
    }

    auto const order = [&state](Player* healer)
    { return std::make_tuple(!state.tankHealers.count(healer->GetGUID()), AheadRank(healer), healer->GetGUID()); };
    SortBy(bots, order);

    std::vector<PredictiveHealing::Healer> healers;
    for (Player* healer : bots)
        healers.push_back({healer, healers.empty() && count >= HEALERS_FOR_ONE_AHEAD});

    return healers;
}

bool RunsFromHazard(Player* healer)
{
    return AlgalonCosmicSmashThreatens(healer) || AlgalonDyingStarThreatens(healer) ||
           IsAlgalonLeaveBlackHoleDue(healer);
}

struct AheadPlan
{
    Player* target = nullptr;
    PredictiveHealing::HealAhead plan;
    bool hold = false;
};

AheadPlan PlannedAhead(Player* bot)
{
    AheadPlan ahead;
    AlgalonEncounterState const* state = CanStayOut(bot) && !bot->isMoving() ? FindState(bot) : nullptr;
    PredictiveHealing::HealAhead const* due =
        state ? PredictiveHealing::DueAhead(state->prediction, bot, ahead.hold) : nullptr;
    if (!due)
        return ahead;

    ahead.plan = *due;
    Player* target = ObjectAccessor::GetPlayer(*bot, due->target);
    ahead.target = CanStayOut(target) ? target : nullptr;
    return ahead;
}

struct SpikePlan
{
    Player* tank = nullptr;
    PredictiveHealing::SpikeAnswer answer;
};

SpikePlan PlannedSpike(Player* bot)
{
    SpikePlan spike;
    AlgalonEncounterState const* state = CanStayOut(bot) ? FindState(bot) : nullptr;
    PredictiveHealing::SpikeAnswer const* due = state ? PredictiveHealing::DueSpike(state->prediction, bot) : nullptr;
    if (!due)
        return spike;

    spike.answer = *due;
    Player* tank = ObjectAccessor::GetPlayer(*bot, due->tank);
    spike.tank = CanStayOut(tank) && PredictiveHealing::InHealReach(bot, tank) ? tank : nullptr;
    return spike;
}
}

void AlgalonTickPrediction(AlgalonEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!PredictiveHealing::BeginRun(state.prediction, now))
        return;

    Group* group = bot->GetGroup();
    Creature* boss = group ? FindAlgalon(bot) : nullptr;
    if (!boss || !boss->IsInCombat() || !PredictionOpen(state, boss, now))
    {
        PredictiveHealing::Stop(state.prediction);
        return;
    }

    PredictiveHealing::Fight fight;
    for (Player* member : Fighters(group))
        fight.members.push_back(member);

    Player* holder = BossHolder(boss);
    if (CanStayOut(holder))
        fight.tanks.push_back(holder);

    for (Player* tank : PairTanks(group, state))
        if (tank != holder && CanStayOut(tank))
            fight.tanks.push_back(tank);

    fight.attackers.push_back({boss, LATER_SWING_SHARE});
    fight.healers = PredictedHealers(state, group);
    fight.floorPct = AHEAD_FLOOR_PCT;
    fight.busy = &RunsFromHazard;
    PredictiveHealing::Run(state.prediction, bot, fight, now);
}

bool IsAlgalonHealAheadDue(Player* bot) { return PlannedAhead(bot).target; }

bool HealAheadOfHit(Player* bot)
{
    AheadPlan const ahead = PlannedAhead(bot);
    if (!ahead.target || ahead.hold)
        return ahead.target;

    if (!PredictiveHealing::CastAhead(AiOf(bot), ahead.plan, ahead.target))
        return false;

    AlgalonNoteHealAhead(bot, ahead.plan);
    return true;
}

bool IsAlgalonSpikeHealDue(Player* bot) { return PlannedSpike(bot).tank; }

bool AnswerSpike(Player* bot)
{
    SpikePlan const spike = PlannedSpike(bot);
    if (!spike.tank || !PredictiveHealing::CastSpike(AiOf(bot), spike.answer, spike.tank))
        return false;

    AlgalonNoteSpikeHeal(bot);
    return true;
}
}
