/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionRealm.h"

#include "EncounterHelpers.h"
#include "GameObject.h"
#include "Group.h"
#include "GroupReference.h"
#include "OSShared.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "SartharionDrakes.h"
#include "SartharionHealing.h"
#include "SartharionState.h"
#include "SartharionTsunami.h"
#include "SartharionWindows.h"
#include "SharedDefines.h"
#include "Timer.h"

#include <algorithm>

namespace OsSartharion
{
namespace
{
constexpr std::size_t PLATFORM_HEALERS = 2;
constexpr float REALM_RETREAT_PCT = 30.0f;
constexpr float REALM_RETREAT_PCT_PER_YARD = 1.5f;
constexpr float REALM_RETREAT_RELEASE_PCT = 80.0f;
constexpr float REALM_FINISH_PCT = 6.0f;
constexpr float REALM_GIVE_UP_PCT = 20.0f;
constexpr float SHADRON_FINISH_PCT = 25.0f;
constexpr float REALM_ENTER_PCT = 60.0f;
constexpr float FRESH_VESPERON_LEAD_PCT = 10.0f;
constexpr float TENEBRON_WAIT_PCT = 15.0f;
constexpr uint32 TENEBRON_WAIT_MS = 15000;

bool AnyoneShifted(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsInMap(bot) && HasTwilightShift(member))
            return true;
    }
    return false;
}

bool TooHurtForRealm(Player* bot)
{
    float const enterPct = PlayerbotAI::IsHeal(bot) ? REALM_RETREAT_PCT : REALM_ENTER_PCT;
    return LoneOffTankRaid(bot) && bot->GetHealthPct() < enterPct;
}

bool SquadLostMember(SartharionEncounterState const& state, Player* bot)
{
    bool sentHealer = false;
    bool livingHealer = false;
    for (ObjectGuid const& guid : state.portalSquad)
    {
        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        bool const healer = member && PlayerbotAI::IsHeal(member);
        if (!healer && (!member || !member->IsAlive()))
            return true;

        sentHealer = sentHealer || healer;
        livingHealer = livingHealer || (healer && member->IsAlive());
    }
    return sentHealer && !livingHealer;
}

float RealmRetreatPct(Player* bot)
{
    GameObject* exit = bot->FindNearestGameObject(GoId::NormalPortal, 100.0f);
    float const walk = exit ? std::max(bot->GetExactDist2d(exit) - PortalUseReach(bot, exit), 0.0f) : 0.0f;
    return REALM_RETREAT_PCT + REALM_RETREAT_PCT_PER_YARD * walk;
}

bool LeavesRealmEarly(SartharionEncounterState const& state, Player* bot, bool leaving)
{
    float const health = bot->GetHealthPct();
    bool const hurt = health < REALM_RETREAT_RELEASE_PCT && (leaving || health < RealmRetreatPct(bot));
    bool const givesUp = state.squadShort && UnderTwilightTorment(bot) && ShadronGone(bot);
    if (!hurt && !givesUp)
        return false;

    Unit* focus = NearestDeathInRealm(bot);
    return !focus || focus->GetHealthPct() > (hurt ? REALM_FINISH_PCT : REALM_GIVE_UP_PCT);
}

ObjectGuid PlatformDealerOf(Player* bot)
{
    Player* pick = nullptr;
    for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMapId() != OS_MAP_ID || !IsOsDutyBot(member) ||
            !IsRaidDpsBot(member) || !PlayerbotAI::IsCaster(member))
        {
            continue;
        }

        bool const mage = member->getClass() == CLASS_MAGE;
        bool const pickMage = pick && pick->getClass() == CLASS_MAGE;
        if (!pick || (mage != pickMage ? mage : member->GetGUID() < pick->GetGUID()))
            pick = member;
    }
    return pick ? pick->GetGUID() : ObjectGuid::Empty;
}
}

bool AcolyteUp(Player* bot) { return SartharionDamageImmune(bot) || UnderTwilightTorment(bot); }

bool TwilightRealmWorthEntering(Player* bot)
{
    if (SartharionDamageImmune(bot) && !ShadronTripDone(bot))
        return true;

    if (!UnderTwilightTorment(bot) || SquadFinishesShadron(bot))
        return false;

    return !SquadShort(bot) || !ShadronGone(bot);
}

GameObject* TwilightPortalFor(Player* bot)
{
    if (!SartharionEncounterActive(bot) || HasTwilightShift(bot) || !PortalSquadMember(bot))
        return nullptr;

    if (!TwilightRealmWorthEntering(bot) || SquadWaitsForTenebron(bot) || LastPlatformHealer(bot) ||
        TooHurtForRealm(bot))
    {
        return nullptr;
    }

    return bot->FindNearestGameObject(GoId::TwilightPortal, 100.0f);
}

bool RetreatsFromRealm(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && HasTwilightShift(bot) && state->realmRetreat.count(bot->GetGUID()) != 0;
}

std::vector<uint32> const& RealmAddsWorthKilling(Player* bot)
{
    static std::vector<uint32> const shadronAdds = {NpcId::AcolyteOfShadron, NpcId::DiscipleOfShadron};
    static std::vector<uint32> const vesperonAdds = {NpcId::AcolyteOfVesperon, NpcId::DiscipleOfVesperon};
    static std::vector<uint32> const none;

    if (!LoneOffTankRaid(bot))
        return TWILIGHT_ADD_ENTRIES;

    bool const shadron = !ShadronGone(bot) && !ShadronTripDone(bot);
    bool const vesperon = !VesperonGone(bot) && !SquadFinishesShadron(bot);
    if (shadron && vesperon)
        return TWILIGHT_ADD_ENTRIES;

    if (shadron)
        return shadronAdds;

    return vesperon ? vesperonAdds : none;
}

Unit* NearestDeathInRealm(Player* bot)
{
    Unit* focus = nullptr;
    float best = 0.0f;
    for (uint32 const entry : RealmAddsWorthKilling(bot))
    {
        Unit* add = FindUnitByEntries(bot, {entry}, ROOM_SEARCH_RADIUS);
        if (!add)
            continue;

        float const left = add->GetHealthPct() - (entry == NpcId::AcolyteOfVesperon ? FRESH_VESPERON_LEAD_PCT : 0.0f);
        if (!focus || left < best)
        {
            focus = add;
            best = left;
        }
    }
    return focus;
}

bool PortalSquadMember(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->portalSquad.count(bot->GetGUID()) != 0;
}

bool PlatformDealer(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->platformDealer.count(bot->GetGUID()) != 0;
}

bool PlatformHealer(Player* member)
{
    return member && member->IsAlive() && OnThePlatform(member) && InsideRoom(member) && PlayerbotAI::IsHeal(member);
}

bool LastPlatformHealer(Player* bot)
{
    Group* group = bot && PlatformHealer(bot) ? bot->GetGroup() : nullptr;
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member != bot && PlatformHealer(member))
            return false;
    }
    return true;
}

bool TwilightAddsAlive(Player* bot)
{
    std::vector<uint32> const& adds = RealmAddsWorthKilling(bot);
    return !adds.empty() && FindUnitByEntries(bot, adds, ROOM_SEARCH_RADIUS) != nullptr;
}

bool TwilightRealmWaveWait(Player* bot)
{
    if (!bot || bot->GetMapId() != OS_MAP_ID || !HasTwilightShift(bot))
        return false;

    return !TwilightAddsAlive(bot) && ClassifyTsunamiWave(bot) != TsunamiWave::None;
}

void UpdateTenebronWait(SartharionEncounterState& state, Player* bot)
{
    state.tenebronWait = bool(state.tenebronWait);
    if (!state.loneOffTank || state.tenebronWaitOver || !OnThePlatform(bot) || !SartharionDamageImmune(bot))
        return;

    uint32 const now = getMSTime();
    bool const timedOut = state.tenebronWait && getMSTimeDiff(state.tenebronWaitStartMs, now) >= TENEBRON_WAIT_MS;
    if (timedOut || TenebronGone(bot) || AnyoneShifted(bot))
    {
        state.tenebronWait = false;
        state.tenebronWaitOver = true;
        return;
    }

    Unit* tenebron = LandedTenebron(bot);
    if (state.tenebronWait || !tenebron || tenebron->GetHealthPct() > TENEBRON_WAIT_PCT)
        return;

    state.tenebronWait = true;
    state.tenebronWaitStartMs = now;
}

void UpdateShadronTrip(SartharionEncounterState& state, Player* bot)
{
    bool const wasUp = state.giftUp;
    state.giftUp = OnThePlatform(bot) && GetSartharion(bot) ? SartharionDamageImmune(bot) : wasUp;

    bool const fell = wasUp && !state.giftUp;
    state.shadronTripDone = state.shadronTripDone || (state.loneOffTank && fell);
}

void UpdateVesperonTrip(SartharionEncounterState& state, Player* bot)
{
    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    bool const wasUp = state.tormentUp;
    if (OnThePlatform(bot) && tank && tank->IsAlive() && tank->IsInMap(bot))
        state.tormentUp = UnderTwilightTorment(tank);

    bool const rose = !wasUp && state.tormentUp;
    bool const fell = wasUp && !state.tormentUp;
    if (rose && state.loneOffTank && state.vesperonTripDone)
    {
        Unit* shadron = LandedShadron(bot);
        state.finishShadron = shadron && shadron->GetHealthPct() <= SHADRON_FINISH_PCT;
    }
    else
        state.finishShadron = state.finishShadron && !fell && !ShadronGone(bot);

    state.vesperonTripDone = state.vesperonTripDone || (state.loneOffTank && fell);
}

void UpdateSquadShort(SartharionEncounterState& state, Player* bot)
{
    state.squadShort = state.loneOffTank && SquadLostMember(state, bot);
}

void UpdateRealmRetreat(SartharionEncounterState& state, Player* bot)
{
    bool const leaving = state.realmRetreat.count(bot->GetGUID()) != 0;
    bool const leaves = state.loneOffTank && HasTwilightShift(bot) && LeavesRealmEarly(state, bot, leaving);
    if (leaves && !leaving)
        state.realmRetreat.insert(bot->GetGUID());
    else if (!leaves && leaving)
        state.realmRetreat.erase(bot->GetGUID());
}

float PortalUseReach(Player* bot, GameObject* portal)
{
    return portal->GetInteractionDistance() + portal->GetObjectSize() + bot->GetObjectSize();
}

void ElectPortalSquad(SartharionEncounterState& state, Player* bot)
{
    if (!bot->GetGroup())
        return;

    Player const* beacon = BeaconDutyBot(bot);
    ObjectGuid const beaconGuid = beacon ? beacon->GetGUID() : ObjectGuid::Empty;
    ObjectGuid const dealer = state.loneOffTank ? PlatformDealerOf(bot) : ObjectGuid::Empty;
    if (dealer)
        state.platformDealer.insert(dealer);

    for (ObjectGuid const& member : OsPortalSquadOf(bot, beaconGuid, PLATFORM_HEALERS))
        if (member != dealer)
            state.portalSquad.insert(member);

    state.portalSquadElected = true;
}
}
