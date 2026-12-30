/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionRealm.h"
#include "Creature.h"
#include "GameObject.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidCombatHelpers.h"
#include "SartharionHealing.h"
#include "SartharionState.h"
#include "SartharionWaves.h"
#include "Timer.h"
#include <algorithm>

namespace OsSartharion
{
namespace
{
constexpr std::size_t PLATFORM_HEALERS = 2;
constexpr float PORTAL_SEARCH_RANGE = 100.0f;
constexpr float REALM_RETREAT_PCT = 30.0f;
constexpr float REALM_RETREAT_PCT_PER_YARD = 1.5f;
constexpr float REALM_RETREAT_RELEASE_PCT = 80.0f;
constexpr float REALM_FINISH_PCT = 6.0f;
constexpr float REALM_GIVE_UP_PCT = 20.0f;
constexpr float SHADRON_FINISH_PCT = 25.0f;
constexpr float VESPERON_FINISH_PCT = 35.0f;
constexpr float FRESH_VESPERON_LEAD_PCT = 10.0f;
constexpr float TENEBRON_WAIT_PCT = 15.0f;
constexpr uint32 TENEBRON_WAIT_MS = 15000;
constexpr uint32 REALM_REENGAGE_MS = 10000;

bool EntersForShadron(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    return state.loneOffTank && !state.shadronTripDone;
}

bool LastPlatformHealer(Player* bot)
{
    std::vector<Player*> const raiders = Raiders(bot);
    return PlatformHealer(bot) && !raiders.empty() &&
           std::none_of(raiders.begin(), raiders.end(),
                        [bot](Player* member) { return member != bot && PlatformHealer(member); });
}

bool StaysOut(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    if (!RealmWorthEntering(bot) || state.tenebronWait || LastPlatformHealer(bot))
        return true;

    SartharionTactics const& tactics = SartharionTacticsOf(state);
    return bot->GetHealthPct() < (PlayerbotAI::IsHeal(bot) ? tactics.realmEnterHealerPct : tactics.realmEnterPct);
}

std::vector<uint32> RealmAddsWorthKilling(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    bool const shadron = !DrakeGone(bot, OS_DATA_SHADRON) && EntersForShadron(bot);
    bool const vesperon = !DrakeGone(bot, OS_DATA_VESPERON) && !state.finishShadron && !state.finishVesperon;

    std::vector<uint32> adds = TWILIGHT_ADD_ENTRIES;
    std::erase_if(adds, [=](uint32 entry)
                  { return entry == NpcId::AcolyteOfShadron || entry == NpcId::DiscipleOfShadron ? !shadron
                                                                                                 : !vesperon; });
    return adds;
}

bool RealmAddsAlive(Player* bot) { return NearestTarget(bot, RealmAddsWorthKilling(bot), ROOM_SEARCH_RADIUS); }

bool SquadLostMember(SartharionEncounterState const& state, Player* bot)
{
    bool healed = state.squadHealers.empty();
    for (ObjectGuid const& guid : state.portalSquad)
    {
        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        bool const lives = member && member->IsAlive();
        if (state.squadHealers.count(guid))
            healed = healed || lives;
        else if (!lives)
            return true;
    }
    return !healed;
}

float RealmRetreatPct(Player* bot)
{
    GameObject* exit = bot->FindNearestGameObject(GoId::NormalPortal, PORTAL_SEARCH_RANGE);
    float const walk = exit ? std::max(bot->GetExactDist2d(exit) - PortalUseReach(bot, exit), 0.0f) : 0.0f;
    return REALM_RETREAT_PCT + REALM_RETREAT_PCT_PER_YARD * walk;
}

bool LeavesRealmEarly(SartharionEncounterState const& state, Player* bot)
{
    float const health = bot->GetHealthPct();
    bool const leaving = state.realmRetreat.count(bot->GetGUID()) != 0;
    bool const hurt = health < REALM_RETREAT_RELEASE_PCT && (leaving || health < RealmRetreatPct(bot));
    bool const givesUp = state.squadShort && UnderTorment(bot) && DrakeGone(bot, OS_DATA_SHADRON);
    if (!hurt && !givesUp)
        return false;

    Unit* focus = NearestDeathInRealm(bot);
    return !focus || focus->GetHealthPct() > (hurt ? REALM_FINISH_PCT : REALM_GIVE_UP_PCT);
}

ObjectGuid PlatformDealerOf(Player* bot)
{
    auto const deals = [](Player* member)
    { return IsDutyBot(member) && IsRaidDpsBot(member) && PlayerbotAI::IsCaster(member); };
    Player* dealer = Lowest(LivingRaiders(bot), deals, [](Player* member)
                            { return std::make_pair(member->getClass() != CLASS_MAGE, member->GetGUID()); });
    return dealer ? dealer->GetGUID() : ObjectGuid::Empty;
}

bool FinishesDrake(Unit* drake, float pct) { return drake && drake->GetHealthPct() <= pct; }
}

bool RealmWorthEntering(Player* bot)
{
    if (DamageImmune(bot) && EntersForShadron(bot))
        return true;

    SartharionEncounterState const& state = SartharionStateOf(bot);
    return UnderTorment(bot) && !state.finishShadron && !state.finishVesperon &&
           (!state.squadShort || !DrakeGone(bot, OS_DATA_SHADRON));
}

Unit* NearestDeathInRealm(Player* bot)
{
    std::vector<Unit*> adds;
    for (uint32 const entry : RealmAddsWorthKilling(bot))
        if (Unit* add = NearestTarget(bot, {entry}, ROOM_SEARCH_RADIUS))
            adds.push_back(add);

    return Lowest(adds, [](Unit*) { return true; },
                  [](Unit* add)
                  {
                      bool const vesperons = add->GetEntry() == NpcId::AcolyteOfVesperon;
                      return add->GetHealthPct() - (vesperons ? FRESH_VESPERON_LEAD_PCT : 0.0f);
                  });
}

bool PortalSquadMember(Player* bot) { return SartharionStateOf(bot).portalSquad.count(bot->GetGUID()) != 0; }

bool PlatformDealer(Player* bot) { return SartharionStateOf(bot).platformDealer.count(bot->GetGUID()) != 0; }

bool PlatformHealer(Player* member)
{
    return member->IsAlive() && OnThePlatform(member) && InsideRoom(member) && PlayerbotAI::IsHeal(member);
}

GameObject* TwilightPortalFor(Player* bot)
{
    if (!ViewOf(bot).active || HasTwilightShift(bot) || !PortalSquadMember(bot) || StaysOut(bot))
        return nullptr;

    return bot->FindNearestGameObject(GoId::TwilightPortal, PORTAL_SEARCH_RANGE);
}

GameObject* DryEntryPortal(Player* bot)
{
    GameObject* portal = bot->FindNearestGameObject(GoId::TwilightPortal, PORTAL_SEARCH_RANGE);
    return portal && WaveClears(portal->GetPositionY(), ViewOf(bot).wave) ? portal : nullptr;
}

GameObject* DryExitPortal(Player* bot)
{
    GameObject* portal = bot->FindNearestGameObject(GoId::NormalPortal, PORTAL_SEARCH_RANGE);
    bool const dry =
        portal && (WaveClears(portal->GetPositionY(), ViewOf(bot).wave) || OutrunsLeftWave(bot, portal));
    return dry ? portal : nullptr;
}

float PortalUseReach(Player* bot, GameObject* portal)
{
    return portal->GetInteractionDistance() + portal->GetObjectSize() + bot->GetObjectSize();
}

bool LeavesRealm(Player* bot)
{
    return HasTwilightShift(bot) &&
           (SartharionStateOf(bot).realmRetreat.count(bot->GetGUID()) != 0 || !RealmAddsAlive(bot));
}

bool RealmWaveWait(Player* bot)
{
    return bot->GetMapId() == OS_MAP_ID && HasTwilightShift(bot) && !RealmAddsAlive(bot) &&
           ViewOf(bot).wave != Wave::None;
}

bool LeftRealmRecently(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    auto const shifted = state.shiftedMs.find(bot->GetGUID());
    return !HasTwilightShift(bot) && shifted != state.shiftedMs.end() &&
           getMSTimeDiff(shifted->second, getMSTime()) <= REALM_REENGAGE_MS;
}

void UpdateTenebronWait(SartharionEncounterState& state, Player* bot)
{
    if (!state.loneOffTank || state.tenebronWaitOver || !OnThePlatform(bot) || !DamageImmune(bot))
        return;

    uint32 const now = getMSTime();
    std::vector<Player*> const raiders = Raiders(bot);
    bool const timedOut = state.tenebronWait && getMSTimeDiff(state.tenebronWaitStartMs, now) >= TENEBRON_WAIT_MS;
    if (timedOut || DrakeGone(bot, OS_DATA_TENEBRON) ||
        std::any_of(raiders.begin(), raiders.end(),
                    [bot](Player* member) { return member->IsInMap(bot) && HasTwilightShift(member); }))
    {
        state.tenebronWait = false;
        state.tenebronWaitOver = true;
        return;
    }

    if (state.tenebronWait || !FinishesDrake(LandedDrake(bot, NpcId::Tenebron), TENEBRON_WAIT_PCT))
        return;

    state.tenebronWait = true;
    state.tenebronWaitStartMs = now;
}

void UpdateShadronTrip(SartharionEncounterState& state, Player* bot)
{
    bool const wasUp = state.giftUp;
    state.giftUp = OnThePlatform(bot) && ViewOf(bot).boss ? DamageImmune(bot) : wasUp;
    state.shadronTripDone = state.shadronTripDone || (state.loneOffTank && wasUp && !state.giftUp);
}

void UpdateVesperonTrip(SartharionEncounterState& state, Player* bot)
{
    Player* tank = MainTankOf(bot);
    bool const wasUp = state.tormentUp;
    if (OnThePlatform(bot) && tank && tank->IsAlive() && tank->IsInMap(bot))
        state.tormentUp = UnderTorment(tank);

    bool const rose = !wasUp && state.tormentUp;
    bool const fell = wasUp && !state.tormentUp;
    bool const shadronGone = DrakeGone(bot, OS_DATA_SHADRON);
    if (rose && state.loneOffTank && state.vesperonTripDone)
        state.finishShadron = FinishesDrake(LandedDrake(bot, NpcId::Shadron), SHADRON_FINISH_PCT);
    else
        state.finishShadron = state.finishShadron && !fell && !shadronGone;

    if (rose && !state.loneOffTank)
        state.finishVesperon = shadronGone && DrakeGone(bot, OS_DATA_TENEBRON) &&
                               FinishesDrake(LandedDrake(bot, NpcId::Vesperon), VESPERON_FINISH_PCT);
    else
        state.finishVesperon = state.finishVesperon && !fell && !DrakeGone(bot, OS_DATA_VESPERON);

    state.vesperonTripDone = state.vesperonTripDone || (state.loneOffTank && fell);
}

void UpdateRealmRetreat(SartharionEncounterState& state, Player* bot)
{
    state.squadShort = state.loneOffTank && SquadLostMember(state, bot);
    Mark(state.realmRetreat, bot, state.loneOffTank && HasTwilightShift(bot) && LeavesRealmEarly(state, bot));
}

void ElectPortalSquad(SartharionEncounterState& state, Player* bot)
{
    if (!bot->GetGroup())
        return;

    Player const* beacon = BeaconDutyBot(bot);
    ObjectGuid const dealer = state.loneOffTank ? PlatformDealerOf(bot) : ObjectGuid::Empty;
    if (dealer)
        state.platformDealer.insert(dealer);

    for (ObjectGuid const& member :
         OsPortalSquadOf(bot, beacon ? beacon->GetGUID() : ObjectGuid::Empty, PLATFORM_HEALERS))
    {
        if (member == dealer)
            continue;

        state.portalSquad.insert(member);
        Player* player = ObjectAccessor::GetPlayer(*bot, member);
        if (player && PlayerbotAI::IsHeal(player))
            state.squadHealers.insert(member);
    }

    state.portalSquadElected = true;
}
}
