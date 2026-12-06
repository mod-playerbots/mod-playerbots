/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirStorm.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "HodirCommon.h"
#include "HodirState.h"
#include "HodirThreat.h"
#include "UldTargets.h"

using namespace EncounterHelpers;

namespace UldHodir
{
static Aura* HodirStormCloudOn(Unit* unit)
{
    return unit->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_HODIR_STORM_CLOUD, unit));
}

static bool HoldsHodirStormPower(Unit* unit)
{
    return unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_HODIR_STORM_POWER, unit));
}

static bool IsHodirStormDealer(Player* member) { return !PlayerbotAI::IsTank(member) && !PlayerbotAI::IsHeal(member); }

static bool HodirStormWillBoost(Player* bot, float dist)
{
    return dist > ULDUAR_HODIR_NITRO_MIN_WALK && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) &&
           !bot->HasUnitState(UNIT_STATE_ROOT) && NitroBoostsReady(bot);
}

static int32 HodirStormWalkMs(Player* bot, float dist)
{
    float const walk = std::max(0.0f, dist - ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK);
    float const speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
    if (!HodirStormWillBoost(bot, dist))
        return static_cast<int32>(walk / speed * IN_MILLISECONDS);

    float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
    float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    if (walk <= boosted)
        return static_cast<int32>(walk / fast * IN_MILLISECONDS);

    return static_cast<int32>(NITRO_BOOSTS_DURATION_MS + (walk - boosted) / speed * IN_MILLISECONDS);
}

bool UseHodirStormNitroBoosts(Player* bot, float dist)
{
    return HodirStormWillBoost(bot, dist) && UseNitroBoosts(bot);
}

Position const* SeedHodirStormRally(HodirState& state, Player* bot, Player* carrier)
{
    if (!bot || !carrier)
        return nullptr;

    Aura* cloud = HodirStormCloudOn(carrier);
    if (!cloud)
        return nullptr;

    HodirStormRally& entry = state.stormRally[carrier->GetGUID()];

    time_t const applied = cloud->GetApplyTime();
    if (entry.applied != applied)
    {
        entry.applied = applied;

        entry.rally = ValidateStaticFloorPoint(bot, carrier->GetPosition());
    }

    return &entry.rally;
}

void PushHodirStormRallyOutOfReach(HodirState& state, PlayerbotAI* botAI, Player* bot)
{
    Aura* cloud = HodirStormCloudOn(bot);
    Unit* hodir = cloud ? GetHodir(botAI) : nullptr;
    if (!hodir)
        return;

    auto const entry = state.stormRally.find(bot->GetGUID());
    if (entry == state.stormRally.end() || entry->second.applied != cloud->GetApplyTime() ||
        !IsHodirThreatKeptOut(botAI, bot, entry->second.rally))
        return;

    Position const rally = entry->second.rally;
    Position const from =
        hodir->GetExactDist2d(&rally) < ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK ? bot->GetPosition() : rally;
    float const bearing =
        std::atan2(from.GetPositionY() - hodir->GetPositionY(), from.GetPositionX() - hodir->GetPositionX());

    float const out = hodir->GetMeleeRange(bot) + ULDUAR_HODIR_THREAT_STEP_OUT_CLEAR;
    entry->second.rally = ValidateStaticFloorPoint(
        bot, Position(hodir->GetPositionX() + std::cos(bearing) * out, hodir->GetPositionY() + std::sin(bearing) * out,
                      rally.GetPositionZ()));
}

bool GetHodirStormCloudRally(Player* bot, Player* carrier, Position& out)
{
    if (!bot || !carrier)
        return false;

    Aura* cloud = HodirStormCloudOn(carrier);
    HodirState const* state = cloud ? HodirStateOf(bot) : nullptr;
    if (!state)
        return false;

    auto const entry = state->stormRally.find(carrier->GetGUID());
    if (entry == state->stormRally.end() || entry->second.applied != cloud->GetApplyTime())
        return false;

    out = entry->second.rally;
    return true;
}

static Player* GetHodirStormReceiverCarrier(HodirState const& state, Player* member)
{
    auto const latch = state.stormReceiver.find(member->GetGUID());
    if (latch == state.stormReceiver.end())
        return nullptr;

    Player* carrier = ObjectAccessor::GetPlayer(*member, latch->second.carrier);
    Aura const* cloud = carrier && carrier->IsAlive() ? HodirStormCloudOn(carrier) : nullptr;
    return cloud && cloud->GetApplyTime() == latch->second.applied ? carrier : nullptr;
}

struct HodirLandedCloud
{
    Player* carrier = nullptr;
    Position rally;
    int32 open = 0;
};

static void LatchHodirStormReceiver(HodirState& state, Player* member, HodirLandedCloud const& cloud)
{
    state.stormReceiver[member->GetGUID()] =
        HodirStormReceiver{cloud.carrier->GetGUID(), HodirStormCloudOn(cloud.carrier)->GetApplyTime()};
}

void LatchHodirStormReceivers(HodirState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    std::vector<HodirLandedCloud> landed;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
            continue;

        Aura const* cloud = HodirStormCloudOn(member);
        if (!cloud || PlayerbotAI::IsTank(member))
            continue;

        time_t& taken = state.stormLanding[member->GetGUID()];
        if (taken == cloud->GetApplyTime())
            continue;

        taken = cloud->GetApplyTime();

        if (Position const* rally = SeedHodirStormRally(state, bot, member))
            landed.push_back(HodirLandedCloud{member, *rally, static_cast<int32>(cloud->GetStackAmount())});
    }

    if (landed.empty())
        return;

    std::vector<Player*> unlatched;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != bot->GetMapId() ||
            !IsHodirStormDealer(member) || HodirStormCloudOn(member))
            continue;

        bool const holds = HoldsHodirStormPower(member);
        if (!holds)
        {
            if (GetHodirStormReceiverCarrier(state, member))
                continue;

            state.stormReceiver.erase(member->GetGUID());
        }

        HodirLandedCloud* nearest = nullptr;
        float nearestDist = ULDUAR_HODIR_STORM_CLOUD_COLLECT_LEASH;
        for (HodirLandedCloud& cloud : landed)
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
            LatchHodirStormReceiver(state, member, *nearest);
            if (!holds)
                --nearest->open;
        }
        else if (!holds)
            unlatched.push_back(member);
    }

    for (HodirLandedCloud const& cloud : landed)
    {
        for (int32 open = cloud.open; open > 0 && !unlatched.empty(); --open)
        {
            auto const nearest = std::min_element(unlatched.begin(), unlatched.end(),
                                                  [&cloud](Player* left, Player* right)
                                                  {
                                                      return left->GetExactDist2d(&cloud.rally) <
                                                             right->GetExactDist2d(&cloud.rally);
                                                  });
            if ((*nearest)->GetExactDist2d(&cloud.rally) > ULDUAR_HODIR_STORM_CLOUD_COLLECT_FILL_LEASH)
                break;

            LatchHodirStormReceiver(state, *nearest, cloud);
            unlatched.erase(nearest);
        }
    }
}

bool GetHodirStormGather(PlayerbotAI* botAI, Player* bot, HodirStormGather& out)
{
    if (!bot || !GetHodir(botAI))
        return false;

    if (!IsHodirStormDealer(bot) || HoldsHodirStormPower(bot) || HodirStormCloudOn(bot))
        return false;

    HodirState const* state = HodirStateOf(bot);
    Player* carrier = state ? GetHodirStormReceiverCarrier(*state, bot) : nullptr;
    if (!carrier || !GetHodirStormCloudRally(bot, carrier, out.rally))
        return false;

    out.carrier = carrier->GetGUID();
    out.dist = bot->GetExactDist2d(&out.rally);

    Aura const* cloud = HodirStormCloudOn(carrier);
    AuraEffect const* pulse = cloud ? cloud->GetEffect(EFFECT_0) : nullptr;
    if (!pulse || pulse->GetAmplitude() <= 0)
        return false;

    int32 const period = pulse->GetAmplitude();
    out.msToPulse = (static_cast<int32>(ULDUAR_HODIR_STORM_GATHER_TICK) - static_cast<int32>(pulse->GetTickNumber()) - 1) *
                        period +
                    std::clamp(pulse->GetPeriodicTimer(), 0, period);

    out.msToWalk = out.msToPulse - HodirStormWalkMs(bot, out.dist) - ULDUAR_HODIR_STORM_GATHER_LEAD_MS;
    return true;
}

bool IsHodirStormGatherHeld(PlayerbotAI* botAI)
{
    UldTargetReadScope const share(botAI);
    HodirStormGather gather;
    return IsHodirEngaged(botAI) && GetHodirStormGather(botAI, botAI->GetBot(), gather) && gather.msToWalk <= 0 &&
           gather.msToPulse > -ULDUAR_HODIR_STORM_GATHER_HOLD_MS &&
           gather.dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE;
}

int32 GetHodirStormGatherCastSlackMs(PlayerbotAI* botAI, Player* bot)
{
    UldTargetReadScope const share(botAI);
    HodirStormGather gather;
    if (!GetHodirStormGather(botAI, bot, gather) || gather.dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE ||
        gather.msToPulse <= -ULDUAR_HODIR_STORM_GATHER_HOLD_MS || bot->HasUnitState(UNIT_STATE_ROOT) ||
        IsHodirFlashFreezeIncoming(botAI) || IsHodirThreatKeptOut(botAI, bot, gather.rally))
        return std::numeric_limits<int32>::max();

    return std::max(gather.msToWalk, 0);
}

bool IsHodirStormCloudSpreadDue(PlayerbotAI* botAI, Player* bot)
{
    if (!GetHodir(botAI))
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    return bot->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_HODIR_STORM_CLOUD, bot));
}

bool IsHodirStormCollectDue(PlayerbotAI* botAI, Player* bot)
{
    HodirStormGather gather;
    bool const receiver = GetHodirStormGather(botAI, bot, gather);
    bool const in = receiver && gather.dist <= ULDUAR_HODIR_STORM_CLOUD_COLLECT_RELEASE;
    bool const keptOut = receiver && !in && IsHodirThreatKeptOut(botAI, bot, gather.rally);

    if (!receiver || in || keptOut || gather.msToWalk > 0)
        return false;

    return !IsHodirWalkThroughLiveIcicle(bot, gather.rally,
                                         ULDUAR_HODIR_ICE_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN,
                                         ULDUAR_HODIR_BIG_SHARDS_RADIUS + ULDUAR_HODIR_DODGE_TRIGGER_MARGIN);
}
}
