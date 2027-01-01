/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPredict.h"
#include "ObjectAccessor.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Trigger.h"
#include "YoggSaronState.h"
#include "YoggSaronTankSaves.h"
#include <algorithm>
#include <utility>

namespace UldYoggSaron
{
namespace
{
using PredictiveHealing::HealAhead;
using PredictiveHealing::SpikeAnswer;

constexpr float AHEAD_FLOOR_PCT = 40.0f;
constexpr float COUNTED_GUARDIAN_PCT = 50.0f;
constexpr std::size_t HEALERS_FOR_ONE_AHEAD = 2;
constexpr std::size_t HEALERS_FOR_TWO_AHEAD = 4;

struct AheadCall
{
    HealAhead plan;
    Player* target = nullptr;
    bool hold = false;
};

struct SpikeCall
{
    SpikeAnswer answer;
    Player* tank = nullptr;
};

bool SaneOnPlatform(Player* member)
{
    return member && member->IsAlive() && !member->IsCharmed() && OnPlatformLevel(member);
}

bool SpellHeld(Player* bot, uint32 spellId)
{
    return YoggSaronSaveManaShort(bot) && YoggSaronOverdrawsSave(bot, spellId);
}

uint8 AheadRank(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PALADIN:
            return 0;
        case CLASS_SHAMAN:
            return 1;
        case CLASS_DRUID:
            return 2;
        default:
            return 3;
    }
}

std::vector<PredictiveHealing::Healer> PredictedHealers(std::vector<Player*> const& members)
{
    std::vector<Player*> bots = members;
    std::erase_if(bots, [](Player* member) { return !PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member); });
    std::size_t const places = bots.size() >= HEALERS_FOR_TWO_AHEAD   ? 2
                               : bots.size() >= HEALERS_FOR_ONE_AHEAD ? 1
                                                                      : 0;
    std::erase_if(bots, [](Player* member) { return !IsYoggSaronBot(member); });
    std::ranges::sort(
        bots, {}, [](Player* healer) { return std::make_pair(AheadRank(healer), healer->GetGUID().GetRawValue()); });

    std::vector<PredictiveHealing::Healer> healers;
    for (Player* healer : bots)
        healers.push_back({healer, healers.size() < places});

    return healers;
}

void AddGuardians(PredictiveHealing::Fight& fight, Player* tank)
{
    for (Unit* attacker : tank->getAttackers())
        if (attacker->IsAlive() && attacker->GetVictim() == tank && IsImmortalGuardian(attacker) &&
            attacker->GetHealthPct() >= COUNTED_GUARDIAN_PCT)
            fight.attackers.push_back({attacker->ToCreature(), 0.0f});
}

Player* LowestHurt(std::vector<Player*> const& members, Player* healer)
{
    return Lowest(
        members,
        [healer](Player* member)
        {
            return member->GetHealthPct() < sPlayerbotAIConfig.AlmostFullHealth &&
                   !PredictiveHealing::HoldsBeacon(healer, member) && PredictiveHealing::InHealReach(healer, member);
        },
        [](Player* member) { return member->GetHealthPct(); });
}

bool BeaconFirst(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN)
        return false;

    Trigger* beacon = AiOf(bot)->GetAiObjectContext()->GetTrigger("beacon of light on main tank");
    return beacon && beacon->IsActive() && !SpellHeld(bot, SpellIdOf(bot, "beacon of light"));
}

AheadCall NextHealAhead(Player* bot)
{
    AheadCall call;
    YoggSaronEncounterState const* state = SaneOnPlatform(bot) && !bot->isMoving() ? YoggSaronStateOf(bot) : nullptr;
    HealAhead const* due = state ? PredictiveHealing::DueAhead(state->prediction, bot, call.hold) : nullptr;
    if (!due || !YoggSaronInPhase3(bot) || BeaconFirst(bot))
        return call;

    call.plan = *due;
    Player* target = ObjectAccessor::GetPlayer(*bot, due->target);
    call.target = SaneOnPlatform(target) ? target : nullptr;
    return call;
}

SpikeCall NextSpikeHeal(Player* bot)
{
    YoggSaronEncounterState const* state = SaneOnPlatform(bot) ? YoggSaronStateOf(bot) : nullptr;
    SpikeAnswer const* due = state ? PredictiveHealing::DueSpike(state->prediction, bot) : nullptr;
    if (!due || !YoggSaronInPhase3(bot))
        return {};

    Player* tank = ObjectAccessor::GetPlayer(*bot, due->tank);
    return {*due, SaneOnPlatform(tank) && PredictiveHealing::InHealReach(bot, tank) ? tank : nullptr};
}
}

void YoggSaronTickPrediction(YoggSaronEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!OnPlatformLevel(bot) || !PredictiveHealing::BeginRun(state.prediction, now))
        return;

    if (!bot->GetGroup() || !YoggSaronInPhase3(bot))
    {
        PredictiveHealing::Stop(state.prediction);
        return;
    }

    PredictiveHealing::Fight fight;
    fight.members = LivingRaiders(bot);
    std::erase_if(fight.members, [](Player* member) { return !SaneOnPlatform(member); });
    for (Player* member : fight.members)
        if (PlayerbotAI::IsTank(member))
        {
            fight.tanks.push_back(member);
            AddGuardians(fight, member);
        }

    fight.healers = PredictedHealers(fight.members);
    fight.floorPct = AHEAD_FLOOR_PCT;
    fight.spellHeld = &SpellHeld;
    fight.beaconFeed = [&fight](Player* healer) { return LowestHurt(fight.members, healer); };
    fight.dying = [](Player* member)
    { return member->GetHealthPct() < sPlayerbotAIConfig.CriticalHealth && !PlayerbotAI::IsTank(member); };
    PredictiveHealing::Run(state.prediction, bot, fight, now);
}

bool SpikeHealDue(Player* bot) { return NextSpikeHeal(bot).tank != nullptr; }

bool CastSpikeHeal(Player* bot)
{
    SpikeCall const call = NextSpikeHeal(bot);
    if (!call.tank || !PredictiveHealing::CastSpike(AiOf(bot), call.answer, call.tank, false,
                                                    [bot](uint32 spellId) { return SpellHeld(bot, spellId); }))
        return false;

    NoteYoggSaronSpikeHeal(bot);
    return true;
}

bool HealAheadDue(Player* bot) { return NextHealAhead(bot).target != nullptr; }

bool CastHealAhead(Player* bot)
{
    AheadCall const call = NextHealAhead(bot);
    if (!call.target || call.hold)
        return call.target != nullptr;

    if (!PredictiveHealing::CastAhead(AiOf(bot), call.plan, call.target))
        return false;

    NoteYoggSaronHealAhead(bot, call.plan);
    return true;
}

bool HealerEngineDue(Player* bot)
{
    return AiOf(bot)->GetState() == BOT_STATE_NON_COMBAT && bot->IsAlive() && bot->IsInCombat() &&
           PlayerbotAI::IsHeal(bot) && YoggSaronEncounterActive(bot);
}

bool EnterCombatEngine(Player* bot)
{
    AiOf(bot)->ChangeEngine(BOT_STATE_COMBAT);
    return true;
}
}
