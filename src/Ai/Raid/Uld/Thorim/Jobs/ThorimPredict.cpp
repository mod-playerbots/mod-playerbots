/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimPredict.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimState.h"
#include "Timer.h"
#include "Trigger.h"
#include <algorithm>
#include <tuple>
#include <vector>

namespace UldThorim
{
namespace
{
constexpr float LATER_SWING_SHARE = 0.4f;
constexpr size_t HEALERS_FOR_ONE_AHEAD = 2;
constexpr size_t HEALERS_FOR_TWO_AHEAD = 4;
constexpr uint8 RANK_SHAMAN = 1;
constexpr char const* BEACON = "beacon of light";
constexpr char const* BEACON_TRIGGER = "beacon of light on main tank";

struct AheadHeal
{
    Player* target = nullptr;
    PredictiveHealing::HealAhead plan;
    bool hold = false;
};

struct SpikeHeal
{
    Player* tank = nullptr;
    PredictiveHealing::SpikeAnswer answer;
};

uint8 AheadRank(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PALADIN:
            return 0;
        case CLASS_SHAMAN:
            return RANK_SHAMAN;
        case CLASS_DRUID:
            return 2;
        default:
            return 3;
    }
}

std::vector<PredictiveHealing::Healer> PredictedHealers(std::vector<Player*> const& members)
{
    std::vector<Player*> bots;
    size_t count = 0;
    for (Player* member : members)
    {
        if (!PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member))
            continue;

        ++count;
        if (IsBotPlayer(member) && AiOf(member))
            bots.push_back(member);
    }

    std::ranges::sort(bots, {}, [](Player* healer) { return std::make_tuple(AheadRank(healer), healer->GetGUID()); });

    size_t const places = count >= HEALERS_FOR_TWO_AHEAD ? 2 : count >= HEALERS_FOR_ONE_AHEAD ? 1 : 0;
    std::vector<PredictiveHealing::Healer> healers;
    for (size_t i = 0; i < bots.size(); ++i)
    {
        bool const named = i < places && (!i || AheadRank(bots[i]) <= RANK_SHAMAN);
        healers.push_back({bots[i], named && !ThorimHealHeldForChain(bots[i])});
    }

    return healers;
}

void AddLightningCharge(PredictiveHealing::Fight& fight, Player* bot, Creature* boss)
{
    Unit* orb = ThorimLitOrb(bot);
    AuraEffect const* lit = orb ? orb->GetAuraEffect(SPELL_THORIM_LIGHTNING_ORB_VISUAL, EFFECT_0) : nullptr;
    SpellInfo const* charge = lit ? sSpellMgr->GetSpellInfo(SPELL_THORIM_LIGHTNING_CHARGE) : nullptr;
    if (!charge)
        return;

    uint32 const inMs = static_cast<uint32>(std::max(lit->GetPeriodicTimer(), 0));
    for (Player* tank : fight.tanks)
        if (InCampCone(boss, orb, *tank))
            PredictiveHealing::AddCast(fight, boss, tank, charge, inMs);
}

Player* LowestHurt(std::vector<Player*> const& members, Player* healer, Unit* holder)
{
    Player* lowest = nullptr;
    float below = sPlayerbotAIConfig.AlmostFullHealth;
    for (Player* member : members)
    {
        float const health = member->GetHealthPct();
        if (member == holder || health >= below || !PredictiveHealing::InHealReach(healer, member))
            continue;

        lowest = member;
        below = health;
    }

    return lowest;
}

bool BeaconFirst(Player* bot)
{
    Trigger* beacon = bot->getClass() == CLASS_PALADIN
                          ? AiOf(bot)->GetAiObjectContext()->GetTrigger(BEACON_TRIGGER)
                          : nullptr;
    return beacon && beacon->IsActive() && !ThorimOverdrawsExternal(bot, SpellIdOf(bot, BEACON));
}

AheadHeal AheadHealOf(Player* bot)
{
    AheadHeal heal;
    ThorimEncounterState const* state = bot->IsAlive() && !bot->isMoving() ? ThorimStateOf(bot) : nullptr;
    PredictiveHealing::HealAhead const* due =
        state ? PredictiveHealing::DueAhead(state->prediction, bot, heal.hold) : nullptr;
    if (!due || !ThorimPhase2Active(bot) || ThorimHealHeldForChain(bot) || BeaconFirst(bot))
        return heal;

    heal.plan = *due;
    Player* target = ObjectAccessor::GetPlayer(*bot, heal.plan.target);
    heal.target = target && target->IsAlive() ? target : nullptr;
    return heal;
}

SpikeHeal SpikeHealOf(Player* bot)
{
    SpikeHeal heal;
    ThorimEncounterState const* state = bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    PredictiveHealing::SpikeAnswer const* due = state ? PredictiveHealing::DueSpike(state->prediction, bot) : nullptr;
    if (!due || !ThorimPhase2Active(bot))
        return heal;

    heal.answer = *due;
    Player* tank = ObjectAccessor::GetPlayer(*bot, heal.answer.tank);
    heal.tank = tank && tank->IsAlive() && PredictiveHealing::InHealReach(bot, tank) ? tank : nullptr;
    return heal;
}
}

void ThorimTickPrediction(ThorimEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!PredictiveHealing::BeginRun(state.prediction, now))
        return;

    Unit* unit = bot->GetGroup() && ThorimPhase2Active(bot) ? GetThorim(bot) : nullptr;
    Creature* boss = unit && unit->IsAlive() && unit->IsInCombat() ? unit->ToCreature() : nullptr;
    if (!boss)
    {
        PredictiveHealing::Stop(state.prediction);
        return;
    }

    PredictiveHealing::Fight fight;
    for (Player* member : LivingMembers(bot))
    {
        fight.members.push_back(member);
        if (PlayerbotAI::IsTank(member) && !member->GetVehicle())
            fight.tanks.push_back(member);
    }

    Unit* holder = boss->GetVictim();
    std::stable_partition(fight.tanks.begin(), fight.tanks.end(), [holder](Player* tank) { return tank == holder; });
    fight.attackers.push_back({boss, LATER_SWING_SHARE});
    AddLightningCharge(fight, bot, boss);
    fight.healers = PredictedHealers(fight.members);
    fight.instantsOnly = &ThorimHealHeldForChain;
    fight.spellHeld = &ThorimOverdrawsExternal;
    fight.beaconFeed = [&fight, holder](Player* healer) { return LowestHurt(fight.members, healer, holder); };
    fight.dying = [](Player* member)
    { return member->GetHealthPct() < sPlayerbotAIConfig.CriticalHealth && !PlayerbotAI::IsTank(member); };
    PredictiveHealing::Run(state.prediction, bot, fight, now);
}

bool ThorimHealAheadDue(Player* bot) { return AheadHealOf(bot).target; }

bool CastThorimHealAhead(Player* bot)
{
    AheadHeal const heal = AheadHealOf(bot);
    if (!heal.target || heal.hold)
        return heal.target;

    if (!PredictiveHealing::CastAhead(AiOf(bot), heal.plan, heal.target))
        return false;

    PredictiveHealing::NoteAheadCast(WriteThorimState(bot).prediction, bot, heal.plan);
    return true;
}

bool ThorimSpikeHealDue(Player* bot) { return SpikeHealOf(bot).tank; }

bool CastThorimSpikeHeal(Player* bot)
{
    SpikeHeal const heal = SpikeHealOf(bot);
    auto const spellHeld = [bot](uint32 spellId) { return ThorimOverdrawsExternal(bot, spellId); };
    if (!heal.tank ||
        !PredictiveHealing::CastSpike(AiOf(bot), heal.answer, heal.tank, ThorimHealHeldForChain(bot), spellHeld))
        return false;

    PredictiveHealing::NoteSpikeCast(WriteThorimState(bot).prediction, bot);
    return true;
}
}
