/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldSharedMultipliers.h"

#include "AttackAction.h"
#include "BurstCooldowns.h"
#include "CellImpl.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "PaladinActions.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "RaidEncounter.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "UldActions.h"
#include "Algalon.h"
#include "UldEncounterGate.h"
#include "Freya.h"
#include "UldHardMode.h"
#include "Mimiron.h"
#include "Razorscale.h"
#include "UldScripts.h"
#include "Thorim.h"
#include "UldTriggers.h"
#include "YoggSaron.h"
#include "VehicleActions.h"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <string_view>

using namespace EncounterHelpers;

namespace
{
// keep in step with FindTargetValue's name match, or the "find target" read gets skipped when it would find her
bool ThreatensRazorscaleByName(Player* bot)
{
    constexpr std::string_view razorscale = "razorscale";
    for (auto const& threatened : bot->GetThreatMgr().GetThreatenedByMeList())
    {
        Unit* unit = threatened.second->GetOwner();
        if (!unit)
            continue;

        std::string const& name = unit->GetName();
        auto const sameLetter = [](char c, char lower) { return (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c) == lower; };
        if (name.size() == razorscale.size() && std::equal(name.begin(), name.end(), razorscale.begin(), sameLetter))
            return true;
    }

    return false;
}

using MechCheck = Acore::NearestCreatureEntryWithLiveStateInObjectRangeCheck;
using MechSearcher = Acore::CreatureLastSearcher<MechCheck>;

struct MechSweep
{
    std::array<MechSearcher*, 3> searchers;

    void Visit(CreatureMapType& creatures)
    {
        for (MechSearcher* searcher : searchers)
            if (searcher)
                searcher->Visit(creatures);
    }

    template <class NotInterested>
    void Visit(GridRefMgr<NotInterested>&)
    {
    }
};

void FindNearestMechs(Player* bot, Unit*& leviathanMkII, Unit*& vx001, Unit*& aerialCommandUnit)
{
    if (leviathanMkII && vx001 && aerialCommandUnit)
        return;

    float const range = sPlayerbotAIConfig.SightDistance;
    Creature* nearest[3] = {nullptr, nullptr, nullptr};
    MechCheck leviathanCheck(*bot, NPC_LEVIATHAN_MKII, true, range);
    MechCheck vx001Check(*bot, NPC_VX001, true, range);
    MechCheck aerialCheck(*bot, NPC_AERIAL_COMMAND_UNIT, true, range);
    MechSearcher leviathanSearcher(bot, nearest[0], leviathanCheck);
    MechSearcher vx001Searcher(bot, nearest[1], vx001Check);
    MechSearcher aerialSearcher(bot, nearest[2], aerialCheck);

    MechSweep sweep{{leviathanMkII ? nullptr : &leviathanSearcher, vx001 ? nullptr : &vx001Searcher,
                     aerialCommandUnit ? nullptr : &aerialSearcher}};
    Cell::VisitObjects(bot, sweep, range);

    if (!leviathanMkII)
        leviathanMkII = nearest[0];
    if (!vx001)
        vx001 = nearest[1];
    if (!aerialCommandUnit)
        aerialCommandUnit = nearest[2];
}
}

float UldThreatRedirectMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<CastMisdirectionOnMainTankAction*>(action) &&
        !dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action))
        return 1.0f;

    Unit* razorscale = nullptr;
    GuidVector const targets = AI_VALUE(GuidVector, "possible targets no los");
    for (ObjectGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_FREYA:
            case NPC_LEVIATHAN_MKII:
            case NPC_VX001:
            case NPC_AERIAL_COMMAND_UNIT:
            case NPC_THORIM:
            case PB_NPC_ALGALON:
                return 0.0f;
            case NPC_RAZORSCALE:
                if (!razorscale)
                    razorscale = unit;
                break;
            default:
                break;
        }
    }

    if (razorscale)
        return RazorscaleBossHelper::IsFlyingPhaseFor(razorscale) ? 0.0f : 1.0f;

    return 1.0f;
}

float UlduarBurstWindowMultiplier::GetValue(Action* action)
{
    if (!action)
        return 1.0f;

    auto const classify = [this, action]
    {
        std::string const name = action->getName();
        ActionFacts facts;
        facts.burst = IsBurstCooldownAction(name) && !IsManaReturnCooldown(bot, name);
        facts.lust = name == "bloodlust" || name == "heroism";
        return facts;
    };

    ActionFacts const& facts = _actionFacts.Get(action, classify);
    if (!facts.burst)
        return 1.0f;

    if (!bot->IsInCombat())
        return 1.0f;

    uint32 now = getMSTime();
    if (now != cachedAtMs || !cachedAtMs)
    {
        cachedAtMs = now;
        cachedValue = EvaluateWindow();
    }

    bool const allowed = facts.lust ? cachedValue.allowLust : cachedValue.allowAll;

    return allowed ? 1.0f : 0.0f;
}

UlduarBurstWindowMultiplier::BurstWindow UlduarBurstWindowMultiplier::EvaluateWindow()
{
    Unit* razorscale = nullptr;
    Unit* leviathanMkII = nullptr;
    Unit* vx001 = nullptr;
    Unit* aerialCommandUnit = nullptr;
    Unit* steelbreaker = nullptr;
    Unit* molgeim = nullptr;
    Unit* brundir = nullptr;
    Unit* freya = nullptr;
    Unit* thorim = nullptr;

    GuidVector targets = AI_VALUE(GuidVector, "possible targets no los");
    for (ObjectGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_RAZORSCALE: razorscale = unit; break;
            case NPC_LEVIATHAN_MKII: leviathanMkII = unit; break;
            case NPC_VX001: vx001 = unit; break;
            case NPC_AERIAL_COMMAND_UNIT: aerialCommandUnit = unit; break;
            case NPC_STEELBREAKER: steelbreaker = unit; break;
            case NPC_MOLGEIM: molgeim = unit; break;
            case NPC_BRUNDIR: brundir = unit; break;
            case NPC_FREYA: freya = unit; break;
            case NPC_THORIM: thorim = unit; break;
            default: break;
        }
    }

    FindNearestMechs(bot, leviathanMkII, vx001, aerialCommandUnit);

    if (!razorscale && ThreatensRazorscaleByName(bot))
        razorscale = AI_VALUE2(Unit*, "find target", "razorscale");

    if (!thorim && NearThorimEncounter(bot))
        thorim = GetThorim(botAI);

    if (razorscale)
    {
        bool const grounded = razorscale->GetPositionZ() <= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD;

        return {grounded, RazorscaleBossHelper::IsGroundPhaseFor(razorscale)};
    }

    auto const fighting = [](Unit const* mech) { return mech && !mech->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); };
    if (leviathanMkII || vx001 || aerialCommandUnit)
    {
        bool const phase4 = fighting(leviathanMkII) && fighting(vx001) && fighting(aerialCommandUnit) &&
                            vx001->GetVehicleBase();
        if (!phase4)
            mimironPhase4LiveMs = 0;
        else if (!mimironPhase4LiveMs)
            mimironPhase4LiveMs = getMSTime();

        return {true, phase4 && GetMSTimeDiffToNow(mimironPhase4LiveMs) >= ULDUAR_MIMIRON_PHASE4_LUST_DELAY_MS};
    }

    if (steelbreaker || molgeim || brundir)
    {
        uint32 const aliveCount = (steelbreaker ? 1u : 0u) + (molgeim ? 1u : 0u) + (brundir ? 1u : 0u);

        return {true, aliveCount == 1};
    }

    if (freya)
    {
        bool const finalPhase =
            !freya->HasAura(SPELL_ATTUNED_TO_NATURE) || freya->GetHealthPct() <= FREYA_LUST_FALLBACK_PCT;

        return {finalPhase, finalPhase};
    }

    if (thorim)
    {
        bool const onArenaFloor = thorim->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD;

        return {onArenaFloor, onArenaFloor};
    }

    if (bot->GetMapId() == ULDUAR_MAP_ID && BossStateGateLive(botAI, ULD_BOSS_YOGGSARON))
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
