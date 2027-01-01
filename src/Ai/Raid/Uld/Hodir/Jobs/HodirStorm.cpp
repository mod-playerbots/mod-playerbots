/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirStorm.h"
#include "HodirIcicles.h"
#include "HodirThreat.h"
#include "ObjectAccessor.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>

using namespace EncounterHelpers;

namespace UldHodir
{
namespace
{
struct LandedCloud
{
    HodirStormReceiver receiver;
    Position rally;
    int32 open = 0;
};

Aura* StormCloudOn(Unit* unit)
{
    return unit->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_HODIR_STORM_CLOUD, unit));
}

bool HoldsStormPower(Unit* unit)
{
    return unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_HODIR_STORM_POWER, unit));
}

bool WillBoost(Player* bot, float dist)
{
    return dist > ULDUAR_HODIR_NITRO_MIN_WALK && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) &&
           !bot->HasUnitState(UNIT_STATE_ROOT) && NitroBoostsReady(bot);
}

void BoostWalk(Player* bot, float dist)
{
    if (WillBoost(bot, dist))
        UseNitroBoosts(bot);
}

int32 WalkMs(Player* bot, float dist)
{
    float const walk = std::max(0.0f, dist - ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK);
    float const speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
    if (!WillBoost(bot, dist))
        return static_cast<int32>(walk / speed * IN_MILLISECONDS);

    float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
    float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    if (walk <= boosted)
        return static_cast<int32>(walk / fast * IN_MILLISECONDS);

    return static_cast<int32>(NITRO_BOOSTS_DURATION_MS + (walk - boosted) / speed * IN_MILLISECONDS);
}

Position const* StormRallyOf(Player* carrier)
{
    Aura const* cloud = StormCloudOn(carrier);
    HodirState const& state = StateOf(carrier);
    auto const entry = state.stormRally.find(carrier->GetGUID());
    return cloud && entry != state.stormRally.end() && entry->second.applied == cloud->GetApplyTime()
               ? &entry->second.rally
               : nullptr;
}

Player* StormCarrierFor(HodirState const& state, Player* member)
{
    auto const latch = state.stormReceiver.find(member->GetGUID());
    Player* carrier =
        latch != state.stormReceiver.end() ? ObjectAccessor::GetPlayer(*member, latch->second.carrier) : nullptr;
    Aura const* cloud = carrier && carrier->IsAlive() ? StormCloudOn(carrier) : nullptr;
    return cloud && cloud->GetApplyTime() == latch->second.applied ? carrier : nullptr;
}

std::optional<HodirStormGather> FindStormGather(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.hodir || view.tank || view.heal || HoldsStormPower(bot) || StormCloudOn(bot))
        return std::nullopt;

    Player* carrier = StormCarrierFor(StateOf(bot), bot);
    Position const* rally = carrier ? StormRallyOf(carrier) : nullptr;
    AuraEffect const* pulse = rally ? StormCloudOn(carrier)->GetEffect(EFFECT_0) : nullptr;
    if (!pulse || pulse->GetAmplitude() <= 0)
        return std::nullopt;

    int32 const period = pulse->GetAmplitude();
    int32 const ticksLeft =
        static_cast<int32>(ULDUAR_HODIR_STORM_GATHER_TICK) - static_cast<int32>(pulse->GetTickNumber()) - 1;
    int32 const msToPulse = ticksLeft * period + std::clamp(pulse->GetPeriodicTimer(), 0, period);
    float const dist = bot->GetExactDist2d(rally);
    return HodirStormGather{carrier->GetGUID(), *rally, dist, msToPulse,
                            msToPulse - WalkMs(bot, dist) - ULDUAR_HODIR_STORM_GATHER_LEAD_MS};
}
}

void LatchStormReceivers(HodirState& state, Player* bot)
{
    if (state.stormReadTick == WorldTick())
        return;

    state.stormReadTick = WorldTick();
    std::vector<Player*> const raiders = LivingRaiders(bot);
    std::vector<LandedCloud> landed;
    for (Player* member : raiders)
    {
        Aura const* cloud = PlayerbotAI::IsTank(member) ? nullptr : StormCloudOn(member);
        if (!cloud || state.stormRally[member->GetGUID()].applied == cloud->GetApplyTime())
            continue;

        HodirStormRally const rally = {cloud->GetApplyTime(), ValidateStaticFloorPoint(bot, member->GetPosition())};
        state.stormRally[member->GetGUID()] = rally;
        landed.push_back(
            {{member->GetGUID(), rally.applied}, rally.rally, static_cast<int32>(cloud->GetStackAmount())});
    }

    if (landed.empty())
        return;

    std::vector<Player*> unlatched;
    for (Player* member : raiders)
    {
        if (PlayerbotAI::IsTank(member) || PlayerbotAI::IsHeal(member) || StormCloudOn(member))
            continue;

        bool const holds = HoldsStormPower(member);
        if (!holds)
        {
            if (StormCarrierFor(state, member))
                continue;

            state.stormReceiver.erase(member->GetGUID());
        }

        LandedCloud* nearest = nullptr;
        float nearestDist = ULDUAR_HODIR_STORM_CLOUD_COLLECT_LEASH;
        for (LandedCloud& cloud : landed)
        {
            float const dist = member->GetExactDist2d(&cloud.rally);
            if (dist <= nearestDist)
            {
                nearest = &cloud;
                nearestDist = dist;
            }
        }

        if (nearest)
        {
            state.stormReceiver[member->GetGUID()] = nearest->receiver;
            nearest->open -= holds ? 0 : 1;
        }
        else if (!holds)
            unlatched.push_back(member);
    }

    for (LandedCloud const& cloud : landed)
    {
        auto const walk = [&cloud](Player* member) { return member->GetExactDist2d(&cloud.rally); };
        for (int32 open = cloud.open; open > 0 && !unlatched.empty(); --open)
        {
            auto const nearest = std::ranges::min_element(unlatched, {}, walk);
            if (walk(*nearest) > ULDUAR_HODIR_STORM_CLOUD_COLLECT_FILL_LEASH)
                break;

            state.stormReceiver[(*nearest)->GetGUID()] = cloud.receiver;
            unlatched.erase(nearest);
        }
    }
}

void PushStormRallyOutOfReach(HodirState& state, Player* bot)
{
    Aura const* cloud = StormCloudOn(bot);
    auto const entry = state.stormRally.find(bot->GetGUID());
    if (!cloud || entry == state.stormRally.end() || entry->second.applied != cloud->GetApplyTime() ||
        !ThreatKeptOut(bot, entry->second.rally))
        return;

    Unit* hodir = ViewOf(bot).hodir;
    Position& rally = entry->second.rally;
    Position const from =
        hodir->GetExactDist2d(&rally) < ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK ? bot->GetPosition() : rally;
    Position const centre(hodir->GetPositionX(), hodir->GetPositionY(), rally.GetPositionZ());
    for (float const turn : {0.0f, RAID_PI / 3.0f, -RAID_PI / 3.0f})
    {
        Position const spot = FloorAhead(bot, centre, BearingTo(*hodir, from) + turn,
                                         hodir->GetMeleeRange(bot) + ULDUAR_HODIR_THREAT_STEP_OUT_CLEAR);
        if (!ThreatKeptOut(bot, spot))
        {
            rally = spot;
            return;
        }
    }
}

bool StormCloudSpreadDue(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    return view.hodir && !view.tank && StormCloudOn(bot);
}

bool CarryStormCloud(RaidWalkAction& act, Player* bot)
{
    Position const* rally = StormRallyOf(bot);
    if (!rally)
        return false;

    float const dist = bot->GetExactDist2d(rally);
    if (dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK || WalkCrossesIcicle(bot, *rally, OUT_OF_ICICLES))
        return false;

    BoostWalk(bot, dist);
    return act.WalkTo(*rally);
}

std::optional<HodirStormGather> const& StormGatherOf(Player* bot)
{
    return Once(ViewOf(bot).gather, [bot] { return FindStormGather(bot); });
}

bool StormGatherDue(Player* bot)
{
    std::optional<HodirStormGather> const& gather = StormGatherOf(bot);
    return gather && gather->dist > ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE && gather->msToWalk <= 0 &&
           !ThreatKeptOut(bot, gather->rally) && !WalkCrossesIcicle(bot, gather->rally, OUT_OF_ICICLES);
}

bool WalkToStormGather(RaidWalkAction& act, Player* bot)
{
    std::optional<HodirStormGather> const& gather = StormGatherOf(bot);
    if (!gather || gather->dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK)
        return false;

    act.BreakPinningCast();
    ReleaseWalkElsewhere(act, gather->rally);
    BoostWalk(bot, gather->dist);
    return act.WalkTo(gather->rally);
}

bool StormGatherHeld(Player* bot)
{
    std::optional<HodirStormGather> const& gather = StormGatherOf(bot);
    return gather && ViewOf(bot).engaged && gather->msToWalk <= 0 &&
           gather->msToPulse > -ULDUAR_HODIR_STORM_GATHER_HOLD_MS &&
           gather->dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE;
}

bool VetoCastPastGather(Player* bot, Action* action, RaidSplashCache& splash)
{
    std::optional<HodirStormGather> const& gather = StormGatherOf(bot);
    if (!gather || gather->dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE ||
        gather->msToPulse <= -ULDUAR_HODIR_STORM_GATHER_HOLD_MS || bot->HasUnitState(UNIT_STATE_ROOT) ||
        ViewOf(bot).freezing || ThreatKeptOut(bot, gather->rally))
        return false;

    RaidSplashCache::Facts& facts = splash.Of(action);
    uint32 const spellId = facts.cast ? facts.spellId.Get(AiOf(bot), facts.cast) : 0;
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    int32 const castMs = info && !info->IsChanneled() ? static_cast<int32>(info->CalcCastTime(bot)) : 0;
    return castMs > 0 && castMs + ULDUAR_HODIR_STORM_GATHER_CAST_SLACK_MS > std::max(gather->msToWalk, 0);
}
}
