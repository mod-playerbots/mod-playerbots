/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyPunch.h"
#include "IronAssemblyHazards.h"
#include "IronAssemblyState.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "RaidPredictiveHealing.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Timer.h"
#include <algorithm>

namespace UldIronAssembly
{
namespace
{
Spell* PunchCast(Unit* steelbreaker)
{
    Spell* cast = steelbreaker ? steelbreaker->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    uint32 const id = cast ? cast->GetSpellInfo()->Id : 0;
    return id == SPELL_FUSION_PUNCH_10_MAN || id == SPELL_FUSION_PUNCH_25_MAN ? cast : nullptr;
}

float ExpectedPunch(Unit* steelbreaker, Player* tank, SpellInfo const* punch)
{
    SpellEffectInfo const& hit = punch->Effects[EFFECT_0];
    float const raw = static_cast<float>(hit.BasePoints + std::max(hit.DieSides, 1));
    float const done =
        steelbreaker->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, SPELL_SCHOOL_MASK_NATURE);
    float const taken =
        tank->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, SPELL_SCHOOL_MASK_NATURE);
    return raw * done * (1.0f - Unit::GetEffectiveResistChance(steelbreaker, SPELL_SCHOOL_MASK_NATURE, tank, punch)) *
           taken;
}

uint32 DeadlyPunchMs(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.tank || !view.active)
        return 0;

    Spell* punch = PunchCast(view.members.steelbreaker);
    if (!punch || punch->m_targets.GetUnitTarget() != bot)
        return 0;

    uint32 const remainingMs = static_cast<uint32>(std::max(punch->GetCastTimeRemaining(), 1));
    if (remainingMs > ULDUAR_IRON_ASSEMBLY_FUSION_PUNCH_DECIDE_MS)
        return 0;

    float const expected = ExpectedPunch(view.members.steelbreaker, bot, punch->GetSpellInfo());
    float const floor = bot->GetMaxHealth() * RAID_DEFENSIVE_FLOOR_PCT / 100.0f;
    return static_cast<float>(bot->GetHealth()) - expected < floor ? remainingMs : 0;
}

PredictiveHealing::SpikeAnswer const* SpikeOf(Player* bot)
{
    IronAssemblyEncounterState const* state = bot->IsAlive() ? IronAssemblyStateOf(bot) : nullptr;
    return state ? PredictiveHealing::DueSpike(state->prediction, bot) : nullptr;
}
}

uint32 PunchDefensive(Player* bot)
{
    uint32 const needMs = DeadlyPunchMs(bot);
    return needMs ? NextMagicDefensive(AiOf(bot), bot, needMs) : 0;
}

void TickPrediction(IronAssemblyEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!PredictiveHealing::BeginRun(state.prediction, now))
        return;

    Unit* steelbreaker = ViewOf(bot).members.steelbreaker;
    Spell* punch = bot->GetGroup() ? PunchCast(steelbreaker) : nullptr;
    Unit* target = punch ? ObjectAccessor::GetUnit(*steelbreaker, punch->m_targets.GetUnitTargetGUID()) : nullptr;
    Player* tank = target ? target->ToPlayer() : nullptr;
    uint32 const inMs = punch ? static_cast<uint32>(std::max(punch->GetCastTimeRemaining(), 0)) : 0;
    uint32 const meltdownMs = tank ? PowerLeftMs(tank) : 0;
    if (!tank || !tank->IsAlive() || !tank->IsInMap(bot) || (meltdownMs && meltdownMs <= inMs))
    {
        PredictiveHealing::Stop(state.prediction);
        return;
    }

    PredictiveHealing::Fight fight;
    fight.members = Raid(bot);
    for (Player* member : fight.members)
        if (PlayerbotAI::IsHeal(member) && AiOf(member))
            fight.healers.push_back({member, false});

    fight.tanks.push_back(tank);
    PredictiveHealing::AddCast(fight, steelbreaker, tank, punch->GetSpellInfo(), inMs);
    fight.busy = [](Player* healer) { return MustMove(healer, healer); };
    PredictiveHealing::Run(state.prediction, bot, fight, now);
}

Player* SpikeTank(Player* bot)
{
    PredictiveHealing::SpikeAnswer const* due = SpikeOf(bot);
    Player* tank = due ? ObjectAccessor::GetPlayer(*bot, due->tank) : nullptr;
    return tank && tank->IsAlive() && PredictiveHealing::InHealReach(bot, tank) ? tank : nullptr;
}

bool HealSpike(Player* bot)
{
    Player* tank = SpikeTank(bot);
    if (!tank)
        return false;

    PredictiveHealing::SpikeAnswer const answer = *SpikeOf(bot);
    if (!PredictiveHealing::CastSpike(AiOf(bot), answer, tank))
        return false;

    NoteSpikeHeal(bot);
    return true;
}
}
