/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionDefensives.h"
#include "BossAuraTriggers.h"
#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SartharionHealing.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "Spell.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <string>

namespace OsSartharion
{
namespace
{
constexpr uint32 SPELL_SHIELD_WALL = 871;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_ARDENT_DEFENDER = 31850;
constexpr uint32 SPELL_ARDENT_DEFENDER_SPENT = 66233;

constexpr float MAIN_TANK_PANIC_PCT = 25.0f;
constexpr float OFF_TANK_COOLDOWN_PCT = 40.0f;
constexpr float REALM_DEFENSIVE_PCT = 80.0f;
constexpr int32 BREATH_BUTTON_LEAD_MS = 1300;

constexpr float TENEBRON_BURST_PCT = 95.0f;
constexpr float SARTHARION_ENRAGE_PCT = 30.0f;

constexpr uint32 FIRE_AURA_FROM_MS = 60000;
constexpr float FIRE_AURA_LOST_RANGE = 39.0f;
constexpr float FIRE_AURA_BACK_RANGE = 36.5f;

struct TankWindow
{
    char const* textKey;
    char const* text;
};

constexpr TankWindow LOW = {"os_tank_call_low", "you are low"};
constexpr TankWindow GIFT_WAVE = {"os_tank_call_gift_wave", "a wave under Gift of Twilight"};
constexpr TankWindow TORMENT_WAVE = {"os_tank_call_torment_wave", "a wave under Twilight Torment"};
constexpr TankWindow GIFT_AND_TORMENT = {"os_tank_call_gift_and_torment", "Gift of Twilight and Twilight Torment"};

TankWindow const* WindowOf(Player* tank)
{
    if (tank->GetHealthPct() < MAIN_TANK_PANIC_PCT)
        return &LOW;

    if (UnderGiftAndTorment(tank))
        return &GIFT_AND_TORMENT;

    if (ViewOf(tank).wave == Wave::None)
        return nullptr;

    if (DamageImmune(tank))
        return &GIFT_WAVE;

    return UnderTorment(tank) ? &TORMENT_WAVE : nullptr;
}

bool WindowHeld(Player* tank, TankWindow const* window)
{
    if (window != &LOW && window != &GIFT_WAVE)
        return false;

    if (!SartharionStateOf(tank).loneOffTank)
        return LastTankDefensiveHeld(tank);

    return window == &LOW ? DivineProtectionKeptForTorment(tank) : !DrakeGone(tank, OS_DATA_VESPERON);
}

TankWindow const* DueWindow(Player* tank)
{
    TankWindow const* window = WindowOf(tank);
    if (!window || WindowHeld(tank, window))
        return nullptr;

    int32 const breath = FlameBreathLeftMs(tank);
    bool const breathLands = breath >= 0 && breath <= BREATH_BUTTON_LEAD_MS;
    return window == &LOW || !SartharionStateOf(tank).loneOffTank || breathLands ? window : nullptr;
}

bool OffTankWindowOpen(Player* tank)
{
    if (!HoldsDrakeBesides(tank, nullptr))
        return false;

    SartharionEncounterState const& state = SartharionStateOf(tank);
    std::vector<Unit*> const& drakes = ViewOf(tank).landed;
    bool const two = std::count_if(drakes.begin(), drakes.end(),
                                   [tank](Unit* drake) { return drake->GetVictim() == tank; }) >= 2;
    return tank->GetHealthPct() < (two ? SartharionTacticsOf(state).twoDrakesCooldownPct : OFF_TANK_COOLDOWN_PCT);
}

bool IsHumanTank(Player* tank) { return tank && tank->IsAlive() && !IsDutyBot(tank); }

uint32 ReadyMainTankButton(Player* tank)
{
    if (!UnderGiftAndTorment(tank) || !tank->HasSpell(SPELL_SHIELD_WALL))
        return ReadyTankDefensiveSpell(tank, false, 0, 0);

    if (tank->HasAura(SPELL_SHIELD_WALL))
        return 0;

    return tank->GetSpellHistory()->HasCooldown(SPELL_SHIELD_WALL) ? ReadyTankDefensiveSpell(tank, false, 0, 0)
                                                                    : SPELL_SHIELD_WALL;
}

bool HoldsFireAura(Player* player)
{
    return player->GetAuraOfRankedSpell(SPELL_FIRE_RESISTANCE_AURA_RANK_1, player->GetGUID()) != nullptr;
}

bool OtherFireAuraReaches(Player* bot, float range)
{
    std::vector<Player*> const raiders = LivingRaiders(bot);
    return std::any_of(raiders.begin(), raiders.end(),
                       [=](Player* member)
                       {
                           return member != bot && member->getClass() == CLASS_PALADIN && OnThePlatform(member) &&
                                  HoldsFireAura(member) && bot->GetExactDist2d(member) <= range;
                       });
}

bool TenebronOnOffTank(Player* bot)
{
    Unit* tenebron = LandedDrake(bot, NpcId::Tenebron);
    Player* offTank = OffTankOf(bot);
    return tenebron && offTank && tenebron->GetVictim() == offTank && tenebron->GetHealthPct() <= TENEBRON_BURST_PCT;
}

bool TormentWaveOnMainTank(Player* bot)
{
    Player* tank = MainTankOf(bot);
    return tank && OnThePlatform(tank) && UnderTorment(tank) && ViewOf(tank).wave != Wave::None;
}
}

Spell* FlameBreathCast(Unit* boss)
{
    Spell* cast = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    bool const breath =
        cast && cast->GetSpellInfo()->Id == sSpellMgr->GetSpellIdForDifficulty(SpellId::SartharionFlameBreath, boss);
    return breath ? cast : nullptr;
}

int32 FlameBreathLeftMs(Player* bot)
{
    Spell* cast = FlameBreathCast(ViewOf(bot).boss);
    return cast ? std::max(cast->GetCastTimeRemaining(), 0) : -1;
}

bool UnderGiftAndTorment(Player* bot)
{
    return SartharionStateOf(bot).loneOffTank && DamageImmune(bot) && UnderTorment(bot);
}

bool ArdentDefenderReady(Player* tank)
{
    return tank->GetAuraOfRankedSpell(SPELL_ARDENT_DEFENDER) && !tank->HasAura(SPELL_ARDENT_DEFENDER_SPENT);
}

bool LastTankDefensiveHeld(Player* tank)
{
    SartharionEncounterState const& state = SartharionStateOf(tank);
    return state.fightStartMs && !state.tormentWaveReached && !DrakeGone(tank, OS_DATA_VESPERON) &&
           ReadyTankDefensiveCount(tank, false) == 1;
}

bool DivineProtectionKeptForTorment(Player* tank)
{
    SartharionEncounterState const& state = SartharionStateOf(tank);
    return state.loneOffTank && tank->getClass() == CLASS_PALADIN && !DrakeGone(tank, OS_DATA_VESPERON) &&
           !state.tormentUp && !state.vesperonTripDone && !UnderTorment(tank) && ArdentDefenderReady(tank) &&
           ReadyTankDefensiveSpell(tank, false, 0, 0) == SPELL_DIVINE_PROTECTION;
}

uint32 MainTankButton(Player* bot)
{
    if (!MainTankHolds(bot) || !DueWindow(bot))
        return 0;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    bool const wallUp = bot->HasAura(SPELL_SHIELD_WALL);
    if (!UnderGiftAndTorment(bot) || (!wallUp && !botAI->CanCastSpell(SPELL_SHIELD_WALL, bot)))
        return NextTankDefensive(botAI, bot);

    return wallUp ? 0 : SPELL_SHIELD_WALL;
}

uint32 OffTankButton(Player* bot)
{
    bool const open = IsOffTank(bot) && Fighting(bot) && OffTankWindowOpen(bot);
    return open ? NextTankDefensive(GET_PLAYERBOT_AI(bot), bot) : 0;
}

uint32 RealmButton(Player* bot)
{
    bool const open = HasTwilightShift(bot) && UnderTorment(bot) && SartharionStateOf(bot).loneOffTank &&
                      IsRaidDpsBot(bot) && bot->GetHealthPct() < REALM_DEFENSIVE_PCT;
    return open ? NextMagicDefensive(GET_PLAYERBOT_AI(bot), bot, 0) : 0;
}

void CallHumanTanks(Player* sender)
{
    Player* mainTank = MainTankOf(sender);
    if (IsHumanTank(mainTank) && OnThePlatform(mainTank))
    {
        TankWindow const* window = DueWindow(mainTank);
        if (uint32 const spellId = window ? ReadyMainTankButton(mainTank) : 0)
            CallHumanTankDefensive(sender, mainTank, spellId, 0, OsTankCallReason(window->textKey, window->text));
    }

    Player* offTank = OffTankOf(sender);
    if (IsHumanTank(offTank) && offTank != mainTank && OffTankWindowOpen(offTank))
        if (uint32 const spellId = ReadyTankDefensiveSpell(offTank, false, 0, 0))
            CallHumanTankDefensive(sender, offTank, spellId, 0,
                                   OsTankCallReason("os_tank_call_low_on_drake", "you are low on a drake"));
}

uint8 SartharionResistSchools(PlayerbotAI* botAI, uint8 /*previous*/)
{
    Player* bot = botAI->GetBot();
    return SartharionStateOf(bot).loneOffTank && BeaconDutyBot(bot) ? RAID_RESIST_FIRE : 0;
}

bool SartharionResistPaladinHolding(PlayerbotAI* botAI)
{
    return IsRaidResistPaladinHolding(botAI, SARTHARION_RESIST_AURA);
}

bool MainTankFireAuraDuty(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && SartharionStateOf(bot).loneOffTank && IsDutyBot(bot) &&
           EncounterElapsedMs(bot) >= FIRE_AURA_FROM_MS && PlayerbotAI::IsMainTank(bot) &&
           !DrakeGone(bot, OS_DATA_SHADRON) &&
           !OtherFireAuraReaches(bot, HoldsFireAura(bot) ? FIRE_AURA_BACK_RANGE : FIRE_AURA_LOST_RANGE);
}

bool MainTankFireAuraMissing(Player* bot)
{
    return MainTankFireAuraDuty(bot) && !HoldsFireAura(bot) &&
           GET_PLAYERBOT_AI(bot)->CanCastSpell("fire resistance aura", bot);
}

RaidBurstWindow SartharionBurstWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    FightView const& view = ViewOf(bot);
    if (!view.active)
        return RaidBurstWindow();

    bool const immune = DamageImmune(bot);
    if (immune && view.landed.empty())
        return RaidBurstWindow{false, false};

    SartharionEncounterState const& state = SartharionStateOf(bot);
    bool const late =
        view.boss->HasAura(SpellId::SartharionBerserk) || view.boss->GetHealthPct() <= SARTHARION_ENRAGE_PCT;
    bool const lustHeld = immune && !state.loneOffTank;
    Unit* braked = BrakedDrake(bot);
    bool const burstHeld = braked && braked == bot->GetVictim();
    return RaidBurstWindow{!burstHeld && (late || state.burstWindowOpen), !lustHeld && (late || state.lustWindowOpen)};
}

bool ArmyHeldForWhelps(Player* bot)
{
    return SartharionStateOf(bot).loneOffTank && ViewOf(bot).active && !DrakeGone(bot, OS_DATA_TENEBRON) &&
           !NearestTarget(bot, {NpcId::TwilightWhelp}, ROOM_SEARCH_RADIUS);
}

void UpdateSartharionWindows(SartharionEncounterState& state, Player* bot)
{
    bool const sees = OnThePlatform(bot);
    bool const shadronDown = sees && (LandedDrake(bot, NpcId::Shadron) || DrakeGone(bot, OS_DATA_SHADRON));
    state.burstWindowOpen = state.burstWindowOpen || shadronDown || (sees && TenebronOnOffTank(bot));
    state.lustWindowOpen =
        state.lustWindowOpen || shadronDown || (sees && state.loneOffTank && state.burstWindowOpen);
    state.tormentWaveReached = state.tormentWaveReached || (sees && TormentWaveOnMainTank(bot));
}
}
