/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTargets.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidDirectTargeting.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "Spell.h"
#include "Timer.h"
#include <algorithm>
#include <array>

namespace OsSartharion
{
namespace
{
constexpr std::array<uint32, 5> PLATFORM_PRIORITY = {NpcId::Tenebron, NpcId::Shadron, NpcId::Vesperon,
                                                     NpcId::LavaBlaze, NpcId::Sartharion};

constexpr float PLATFORM_ADD_RANGE = 30.0f;
constexpr float WHELP_SPLASH_REACH = 12.0f;
constexpr float TRANQUILIZING_SHOT_RANGE = 35.0f;
constexpr float TRICKS_RANGE = 20.0f;
constexpr uint32 LOOSE_BLAZE_MS = 2000;

constexpr float THREAT_CAP = 0.9f;
constexpr float THREAT_RELEASE = 0.8f;
constexpr float DRAG_THREAT_CAP = 0.5f;
constexpr float DRAKE_THREAT_FLOOR = 8000.0f;
constexpr float DRAKE_THREAT_END_PCT = 80.0f;

template <class Entries>
bool Listed(Entries const& entries, uint32 entry)
{
    return std::find(entries.begin(), entries.end(), entry) != entries.end();
}

bool IsFightUnit(Unit* unit)
{
    return unit && InsideRoom(unit) &&
           (unit->GetEntry() == NpcId::TwilightWhelp || Listed(PLATFORM_PRIORITY, unit->GetEntry()) ||
            Listed(TWILIGHT_ADD_ENTRIES, unit->GetEntry()));
}

bool IsBlaze(Unit const* unit) { return unit && unit->GetEntry() == NpcId::LavaBlaze; }

Unit* PlatformDealerAdd(Player* bot)
{
    if (!PlatformDealer(bot) || !OnThePlatform(bot) || !RealmWorthEntering(bot) || SartharionStateOf(bot).tenebronWait)
        return nullptr;

    return Lowest(TargetsNear(bot, OFFTANK_PICKUP_ENTRIES, PLATFORM_ADD_RANGE),
                  [bot](Creature* add) { return bot->GetExactDist2d(add) <= PLATFORM_ADD_RANGE; },
                  [](Creature* add) { return std::make_pair(!IsBlaze(add), add->GetHealth()); });
}

bool OnHealerOrRanged(Creature const* blaze)
{
    Player* victim = HeldBy(blaze);
    return victim && (PlayerbotAI::IsHeal(victim) || PlayerbotAI::IsRanged(victim));
}

Unit* LooseBlazeFor(Player* bot)
{
    float const reach = GET_PLAYERBOT_AI(bot)->GetRange("spell");
    uint32 const now = getMSTime();
    std::vector<Creature*> blazes;
    for (auto const& [guid, sinceMs] : SartharionStateOf(bot).looseBlazes)
        if (getMSTimeDiff(sinceMs, now) >= LOOSE_BLAZE_MS)
            blazes.push_back(ObjectAccessor::GetCreature(*bot, guid));

    return NearestTo(bot, blazes,
                     [=](Creature* blaze) {
                         return blaze && blaze->IsAlive() && OnHealerOrRanged(blaze) &&
                                bot->IsWithinCombatRange(blaze, reach);
                     });
}

Unit* PlatformTarget(Player* bot)
{
    Unit* boss = SartharionStateOf(bot).drakesGone ? ViewOf(bot).boss : nullptr;
    Unit* blaze = boss && PlayerbotAI::IsRanged(bot) ? LooseBlazeFor(bot) : nullptr;
    if (boss)
        return blaze ? blaze : boss;

    for (uint32 const entry : PLATFORM_PRIORITY)
    {
        Unit* target = entry == NpcId::LavaBlaze    ? NearestTarget(bot, {entry}, ROOM_SEARCH_RADIUS)
                       : entry == NpcId::Sartharion ? ViewOf(bot).boss
                                                    : LandedDrake(bot, entry);
        if (target)
            return target;
    }
    return nullptr;
}

Unit* PriorityTarget(Player* bot)
{
    return Once(ViewOf(bot).pick,
                [bot]
                {
                    Unit* pick = NearestDeathInRealm(bot);
                    pick = pick ? pick : PlatformDealerAdd(bot);
                    return pick ? pick : PlatformTarget(bot);
                });
}

Player* BlazeTankFor(Player* bot)
{
    Unit* shot = bot->GetVictim();
    if (!IsBlaze(shot) || !shot->IsAlive())
        return nullptr;

    auto const takes = [bot](Player* member)
    { return member != bot && PlayerbotAI::IsAssistTank(member) && OnThePlatform(member); };
    Player* holder = HeldBy(shot);
    return holder && takes(holder) ? holder : NearestTo(shot, LivingRaiders(bot), takes);
}

Player* HunterRedirectTank(Player* bot)
{
    Player* offTank = OffTankOf(bot);
    if (EncounterElapsedMs(bot) < PULL_FALLBACK_MS || !offTank)
        return MainTankOf(bot);

    if (SartharionStateOf(bot).drakesGone)
        return BlazeTankFor(bot);

    FightView const& view = ViewOf(bot);
    bool const addsOnly = !view.inbound && NearestTarget(bot, OFFTANK_PICKUP_ENTRIES, ROOM_SEARCH_RADIUS);
    return !view.landed.empty() || addsOnly ? offTank : nullptr;
}

Player* RogueRedirectTank(Player* bot)
{
    Player* mainTank = MainTankOf(bot);
    uint32 const elapsed = EncounterElapsedMs(bot);
    if (elapsed < PULL_WINDOW_MS)
        return mainTank && bot->GetDistance(mainTank) <= TRICKS_RANGE ? mainTank : nullptr;

    Unit* victim = bot->GetVictim();
    if (IsDrake(victim))
        return OffTankOf(bot);

    bool const onBoss = victim && victim == ViewOf(bot).boss;
    return onBoss && (SartharionStateOf(bot).drakesGone || elapsed < PULL_FALLBACK_MS) ? mainTank : nullptr;
}

void HoldSwings(Player* bot, Unit* target)
{
    if (bot->GetVictim() == target && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        bot->Attack(target, false);
}

void HoldShots(Player* bot, Unit* target)
{
    Spell* repeat = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL);
    if (repeat && repeat->m_targets.GetUnitTarget() == target)
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
}

void ResumeSwings(Player* bot, Unit* target)
{
    if (target && PlayerbotAI::IsMelee(bot) && bot->GetVictim() == target &&
        !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        bot->Attack(target, true);
}

bool PullHoldsDealer(SartharionEncounterState const& state, Player* bot, Unit* boss, Player* tank)
{
    if (!IsRaidDpsBot(bot) || OsRedirectRunning(bot) ||
        getMSTimeDiff(state.fightStartMs, getMSTime()) >= PULL_FALLBACK_MS)
        return false;

    if (Player* human = HumanTankOn(boss))
        tank = human;

    return boss->GetVictim() != tank ||
           boss->GetThreatMgr().GetThreat(tank) < SartharionTacticsOf(state).pullThreatFloor;
}

bool DragHolds(Player* bot, Unit* boss, Player* tank)
{
    if (!PullDragOpen(bot))
        return false;

    if (PlayerbotAI::IsAssistTank(bot))
        return true;

    if (Player* human = HumanTankOn(boss))
        tank = human;

    float const own = boss->GetThreatMgr().GetThreat(bot);
    return own > 0.0f && !tank->IsWithinMeleeRange(boss) &&
           own >= DRAG_THREAT_CAP * boss->GetThreatMgr().GetThreat(tank);
}

bool OverDrakeShare(Player* bot, Unit* drake, bool held)
{
    Player* human = HumanTankOn(drake);
    Player* tank = human && PlayerbotAI::IsAssistTank(human) ? human : OffTankOf(bot);
    if (!tank || !tank->IsAlive() || !OnThePlatform(tank))
        return false;

    float const top = drake->GetThreatMgr().GetThreat(tank);
    return top < DRAKE_THREAT_FLOOR ||
           drake->GetThreatMgr().GetThreat(bot) >= (held ? THREAT_RELEASE : THREAT_CAP) * top;
}
}

Unit* SartharionTarget(Player* bot)
{
    if (!IsRaidDpsBot(bot) || (!ViewOf(bot).active && !HasTwilightShift(bot)))
        return nullptr;

    Unit* skull = GetRaidHumanSkull(GET_PLAYERBOT_AI(bot), &IsFightUnit);
    return skull ? skull : PriorityTarget(bot);
}

Unit* ReengageTarget(Player* bot)
{
    Unit* pick = LeftRealmRecently(bot) && OnThePlatform(bot) ? SartharionTarget(bot) : nullptr;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    AiObjectContext* context = botAI->GetAiObjectContext();
    bool const lost = pick && (botAI->GetState() != BOT_STATE_COMBAT ||
                               (AI_VALUE(Unit*, "current target") != pick &&
                                AI_VALUE2(bool, "invalid target", "current target")));
    return lost ? pick : nullptr;
}

bool Reengage(Player* bot)
{
    Unit* pick = SartharionTarget(bot);
    return pick && EncounterHelpers::SelectTarget(GET_PLAYERBOT_AI(bot), pick);
}

Unit* TranquilizeTarget(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER || !Fighting(bot))
        return nullptr;

    std::vector<Player*> hunters = LivingRaiders(bot);
    std::erase_if(hunters, [](Player* member) { return member->getClass() != CLASS_HUNTER || !IsDutyBot(member); });
    auto const own = std::find(hunters.begin(), hunters.end(), bot);

    std::vector<Creature*> enraged = TargetsNear(bot, {NpcId::LavaBlaze}, TRANQUILIZING_SHOT_RANGE);
    std::erase_if(enraged, [](Creature* blaze) { return !blaze->HasAura(SpellId::MoltenFury); });
    if (own == hunters.end() || enraged.empty())
        return nullptr;

    std::sort(enraged.begin(), enraged.end(),
              [](Creature* lhs, Creature* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
    Creature* pick = enraged[(own - hunters.begin()) % enraged.size()];
    return GET_PLAYERBOT_AI(bot)->CanCastSpell("tranquilizing shot", pick) ? pick : nullptr;
}

bool SplashSparesWhelps(Player* bot)
{
    return SartharionStateOf(bot).loneOffTank && IsRaidDpsBot(bot) && PlayerbotAI::IsRanged(bot) &&
           OnThePlatform(bot) && (!DrakeGone(bot, OS_DATA_TENEBRON) || DamageImmune(bot) || UnderTorment(bot));
}

bool WhelpInSplash(Player* bot, Unit* aimed)
{
    std::vector<Creature*> const whelps = OsCreaturesNear(bot, {NpcId::TwilightWhelp}, ROOM_SEARCH_RADIUS);
    return std::any_of(whelps.begin(), whelps.end(),
                       [=](Creature* whelp)
                       {
                           Player* victim = HeldBy(whelp);
                           return Selectable(whelp) && !(victim && PlayerbotAI::IsTank(victim)) &&
                                  (bot->GetExactDist2d(whelp) <= WHELP_SPLASH_REACH ||
                                   (aimed && aimed->GetExactDist2d(whelp) <= WHELP_SPLASH_REACH));
                       });
}

Player* RedirectTank(Player* bot)
{
    return bot->getClass() == CLASS_ROGUE ? RogueRedirectTank(bot) : HunterRedirectTank(bot);
}

Unit* RedirectDump(Player* bot)
{
    if (!SartharionStateOf(bot).drakesGone)
        return PriorityTarget(bot);

    return IsBlaze(bot->GetVictim()) ? bot->GetVictim() : nullptr;
}

bool RedirectDue(Player* bot)
{
    if ((bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE) || !Fighting(bot))
        return false;

    Player* tank = RedirectTank(bot);
    return tank && tank != bot;
}

bool BossThreatBraked(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    return state.threatBrake.count(bot->GetGUID()) != 0 || state.pullHold.count(bot->GetGUID()) != 0;
}

Unit* BrakedDrake(Player* bot)
{
    SartharionEncounterState const& state = SartharionStateOf(bot);
    auto const held = state.drakeBrake.find(bot->GetGUID());
    return held == state.drakeBrake.end() ? nullptr : ObjectAccessor::GetUnit(*bot, held->second);
}

void HoldSwingsWhenBraked(Player* bot, Unit* target)
{
    bool const pullHeld =
        target->GetEntry() == NpcId::Sartharion && SartharionStateOf(bot).pullHold.count(bot->GetGUID());
    if (pullHeld || target == BrakedDrake(bot))
        HoldSwings(bot, target);
}

void UpdateLooseBlazes(SartharionEncounterState& state, Player* bot)
{
    if (!state.drakesGone || !OnThePlatform(bot))
        return;

    std::unordered_map<ObjectGuid, uint32> loose;
    for (Creature* blaze : TargetsNear(bot, {NpcId::LavaBlaze}, ROOM_SEARCH_RADIUS))
    {
        auto const since = state.looseBlazes.find(blaze->GetGUID());
        if (OnHealerOrRanged(blaze))
            loose[blaze->GetGUID()] = since == state.looseBlazes.end() ? getMSTime() : since->second;
    }
    state.looseBlazes.swap(loose);
}

void UpdateBossThreatBrake(SartharionEncounterState& state, Player* bot)
{
    bool const wasPullHeld = state.pullHold.count(bot->GetGUID()) != 0;
    bool const minds = (IsRaidDpsBot(bot) || PlayerbotAI::IsAssistTank(bot)) && OnThePlatform(bot);
    Unit* boss = minds ? ViewOf(bot).boss : nullptr;
    Player* tank = MainTankOf(bot);
    bool braked = false;
    bool pullHeld = false;
    if (boss && tank && tank != bot && tank->IsAlive())
    {
        float const top = boss->GetThreatMgr().GetThreat(tank);
        float const own = boss->GetThreatMgr().GetThreat(bot);
        float const share = state.threatBrake.count(bot->GetGUID()) ? THREAT_RELEASE : THREAT_CAP;
        braked = top > 0.0f && own > 0.0f && own >= share * top;
        pullHeld = PullHoldsDealer(state, bot, boss, tank) || DragHolds(bot, boss, tank);
    }

    Mark(state.threatBrake, bot, braked);
    Mark(state.pullHold, bot, pullHeld);
    if (wasPullHeld && !pullHeld)
        ResumeSwings(bot, boss);
    if (braked || pullHeld)
        HoldShots(bot, boss);
    if (pullHeld)
        HoldSwings(bot, boss);
}

void UpdateDrakeThreatBrake(SartharionEncounterState& state, Player* bot)
{
    auto const known = state.drakeBrake.find(bot->GetGUID());
    ObjectGuid const held = known == state.drakeBrake.end() ? ObjectGuid::Empty : known->second;

    Unit* braked = nullptr;
    if (IsRaidDpsBot(bot) && OnThePlatform(bot))
    {
        bool const redirecting = OsRedirectRunning(bot);
        for (Unit* drake : ViewOf(bot).landed)
        {
            ObjectGuid const guid = drake->GetGUID();
            if (drake->GetHealthPct() < DRAKE_THREAT_END_PCT)
                state.drakeBrakeOver.insert(guid);

            bool const free =
                redirecting || state.drakeBrakeOver.count(guid) || !OverDrakeShare(bot, drake, guid == held);
            if (!free && (!braked || drake == bot->GetVictim()))
                braked = drake;
        }
    }

    ObjectGuid const next = braked ? braked->GetGUID() : ObjectGuid::Empty;
    if (next != held)
    {
        if (braked)
            state.drakeBrake[bot->GetGUID()] = next;
        else
            state.drakeBrake.erase(bot->GetGUID());

        if (held)
            ResumeSwings(bot, ObjectAccessor::GetUnit(*bot, held));
    }

    if (braked)
    {
        HoldShots(bot, braked);
        HoldSwings(bot, braked);
    }
}
}
