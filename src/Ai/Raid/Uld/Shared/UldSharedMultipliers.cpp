/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldSharedMultipliers.h"
#include "AttackersValue.h"
#include "EncounterHelpers.h"
#include "Freya.h"
#include "HunterActions.h"
#include "InstanceScript.h"
#include "Mimiron.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Razorscale.h"
#include "RogueActions.h"
#include "Thorim.h"
#include "Timer.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"
#include "YoggSaron.h"
#include <string>

namespace
{
Creature* NearUnit(Player* bot, uint32 data)
{
    InstanceScript* instance = bot->GetInstanceScript();
    Creature* unit = instance ? instance->GetCreature(data) : nullptr;
    bool const inSight = unit && unit->IsAlive() && bot->IsWithinDistInMap(unit, sPlayerbotAIConfig.SightDistance);
    return inSight ? unit : nullptr;
}

Creature* NearTarget(Player* bot, uint32 data)
{
    Creature* unit = NearUnit(bot, data);
    return unit && AttackersValue::IsPossibleTarget(unit, bot) ? unit : nullptr;
}

Unit* RazorscaleFor(Player* bot)
{
    if (Unit* target = NearTarget(bot, ULD_BOSS_RAZORSCALE))
        return target;

    InstanceScript* instance = bot->GetInstanceScript();
    Creature* boss = instance ? instance->GetCreature(ULD_BOSS_RAZORSCALE) : nullptr;
    return boss && bot->GetThreatMgr().GetThreatenedByMeList().contains(boss->GetGUID()) ? boss : nullptr;
}
}

float UldThreatRedirectMultiplier::GetValue(Action* action)
{
    auto const redirects = [action]
    {
        return dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
               dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action);
    };
    if (!_redirects.Get(action, redirects) || bot->GetMapId() != ULDUAR_MAP_ID)
        return 1.0f;

    for (uint32 const data : {uint32(ULD_BOSS_FREYA), uint32(ULD_DATA_MIMIRON_MKII), uint32(ULD_DATA_MIMIRON_VX001),
                              uint32(ULD_DATA_MIMIRON_ACU), uint32(ULD_BOSS_THORIM), uint32(ULD_BOSS_ALGALON)})
        if (NearTarget(bot, data))
            return 0.0f;

    Unit* razorscale = NearTarget(bot, ULD_BOSS_RAZORSCALE);
    return razorscale && RazorscaleBossHelper::IsFlyingPhaseFor(razorscale) ? 0.0f : 1.0f;
}

float UlduarBurstWindowMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    auto const classify = [this, action]
    {
        std::string const name = action->getName();
        ActionFacts facts;
        facts.burst = EncounterHelpers::IsDpsCooldownAction(bot, action);
        facts.lust = name == "bloodlust" || name == "heroism";
        return facts;
    };

    ActionFacts const& facts = _actionFacts.Get(action, classify);
    if (!facts.burst)
        return 1.0f;

    if (!bot->IsInCombat())
        return 1.0f;

    uint32 const now = getMSTime();
    if (now != _cachedAtMs || !_cachedAtMs)
    {
        _cachedAtMs = now;
        _cachedValue = EvaluateWindow();
    }

    bool const allowed = facts.lust ? _cachedValue.allowLust : _cachedValue.allowAll;

    return allowed ? 1.0f : 0.0f;
}

UlduarBurstWindowMultiplier::BurstWindow UlduarBurstWindowMultiplier::EvaluateWindow()
{
    if (bot->GetMapId() != ULDUAR_MAP_ID)
        return {};

    if (Unit* razorscale = RazorscaleFor(bot))
    {
        bool const grounded = razorscale->GetPositionZ() <= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD;

        return {grounded, RazorscaleBossHelper::IsGroundPhaseFor(razorscale)};
    }

    Unit* leviathanMkII = NearUnit(bot, ULD_DATA_MIMIRON_MKII);
    Unit* vx001 = NearUnit(bot, ULD_DATA_MIMIRON_VX001);
    Unit* aerialCommandUnit = NearUnit(bot, ULD_DATA_MIMIRON_ACU);
    auto const fighting = [](Unit const* mech) { return mech && !mech->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); };
    if (leviathanMkII || vx001 || aerialCommandUnit)
    {
        bool const phase4 = fighting(leviathanMkII) && fighting(vx001) && fighting(aerialCommandUnit) &&
                            vx001->GetVehicleBase();
        if (!phase4)
            _mimironPhase4LiveMs = 0;
        else if (!_mimironPhase4LiveMs)
            _mimironPhase4LiveMs = getMSTime();

        return {true, phase4 && GetMSTimeDiffToNow(_mimironPhase4LiveMs) >= ULDUAR_MIMIRON_PHASE4_LUST_DELAY_MS};
    }

    int assembly = 0;
    for (uint32 const data : {ULD_DATA_STEELBREAKER, ULD_DATA_MOLGEIM, ULD_DATA_BRUNDIR})
        assembly += NearTarget(bot, data) != nullptr;

    if (assembly)
        return {true, assembly == 1};

    if (Unit* freya = NearTarget(bot, ULD_BOSS_FREYA))
    {
        bool const burn = !freya->HasAura(SPELL_ATTUNED_TO_NATURE) ||
                          freya->GetHealthPct() <= FREYA_LUST_FALLBACK_PCT || IsFreyaBurn(botAI);

        return {burn, burn};
    }

    Unit* thorim = NearTarget(bot, ULD_BOSS_THORIM);
    if (!thorim && NearThorimEncounter(bot))
        thorim = GetThorim(botAI);

    if (thorim)
    {
        bool const onArenaFloor = thorim->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;

        return {onArenaFloor, onArenaFloor};
    }

    if (BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
    {
        uint32 const phase = YoggSaronPhase(botAI);

        bool onBrain = false;
        if (phase == 2)
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            onBrain = target && target->GetEntry() == NPC_BRAIN;
        }

        return {onBrain || phase == 3, false};
    }

    return {};
}
