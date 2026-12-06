/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionWindows.h"

#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidTankDefensive.h"
#include "SartharionDrakes.h"
#include "SartharionState.h"
#include "SartharionTsunami.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

#include <algorithm>

namespace OsSartharion
{
namespace
{
constexpr float TENEBRON_BURST_PCT = 95.0f;
constexpr int32 BREATH_BUTTON_LEAD_MS = 1300;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_ARDENT_DEFENDER = 31850;
constexpr uint32 SPELL_ARDENT_DEFENDER_SPENT = 66233;

TankCooldownWindow ComputeMainTankCooldownWindow(Player* bot)
{
    if (bot->GetHealthPct() < MAIN_TANK_COOLDOWN_PANIC_PCT)
        return TankCooldownWindow::Low;

    if (UnderGiftAndTorment(bot))
        return TankCooldownWindow::GiftAndTorment;

    if (ClassifyTsunamiWave(bot) == TsunamiWave::None)
        return TankCooldownWindow::Closed;

    if (SartharionDamageImmune(bot))
        return TankCooldownWindow::GiftWave;

    return UnderTwilightTorment(bot) ? TankCooldownWindow::TormentWave : TankCooldownWindow::Closed;
}

bool WindowHeld(Player* bot, TankCooldownWindow window)
{
    bool const lone = LoneOffTankRaid(bot);
    switch (window)
    {
        case TankCooldownWindow::GiftWave:
            return lone ? !VesperonGone(bot) : LastTankDefensiveHeld(bot);
        case TankCooldownWindow::Low:
            return lone ? DivineProtectionKeptForTorment(bot) : LastTankDefensiveHeld(bot);
        default:
            return false;
    }
}

bool FlameBreathLanding(Player* bot)
{
    int32 const left = FlameBreathLeftMs(bot);
    return left >= 0 && left <= BREATH_BUTTON_LEAD_MS;
}

bool TenebronOnOffTank(Player* bot)
{
    Unit* tenebron = LandedTenebron(bot);
    Player* offTank = tenebron ? GetOffTank(bot) : nullptr;
    return offTank && tenebron->GetVictim() == offTank && tenebron->GetHealthPct() <= TENEBRON_BURST_PCT;
}

bool TormentWaveOnMainTank(Player* bot)
{
    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    return tank && OnThePlatform(tank) && UnderTwilightTorment(tank) &&
           ClassifyTsunamiWave(tank) != TsunamiWave::None;
}
}

int32 FlameBreathLeftMs(Player* bot)
{
    Unit* boss = GetSartharion(bot);
    Spell* cast = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!cast || cast->GetSpellInfo()->Id != sSpellMgr->GetSpellIdForDifficulty(SpellId::SartharionFlameBreath, boss))
        return -1;

    return std::max(cast->GetCastTimeRemaining(), 0);
}

bool SartharionDamageImmune(Player* bot)
{
    Unit* boss = GetSartharion(bot);
    return boss && boss->HasAura(SpellId::GiftOfTwilightFire);
}

bool UnderTwilightTorment(Player* bot)
{
    return bot &&
           (bot->HasAura(SpellId::TwilightTormentSartharion) || bot->HasAura(SpellId::TwilightTormentVesperon));
}

bool UnderGiftAndTorment(Player* bot)
{
    return LoneOffTankRaid(bot) && SartharionDamageImmune(bot) && UnderTwilightTorment(bot);
}

bool SartharionBurstWindowOpen(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->burstWindowOpen;
}

bool ArdentDefenderReady(Player* tank)
{
    return tank->GetAuraOfRankedSpell(SPELL_ARDENT_DEFENDER) && !tank->HasAura(SPELL_ARDENT_DEFENDER_SPENT);
}

bool LastTankDefensiveHeld(Player* tank)
{
    SartharionEncounterState const* state = SartharionStateOf(tank);
    return state && !state->tormentWaveReached && !VesperonGone(tank) && ReadyTankDefensiveCount(tank, false) == 1;
}

bool DivineProtectionKeptForTorment(Player* tank)
{
    SartharionEncounterState const* state = SartharionStateOf(tank);
    if (!state || !LoneOffTankRaid(tank) || tank->getClass() != CLASS_PALADIN || VesperonGone(tank))
        return false;

    if (state->tormentUp || state->vesperonTripDone || UnderTwilightTorment(tank))
        return false;

    return ArdentDefenderReady(tank) && ReadyTankDefensiveSpell(tank, false, 0, 0) == SPELL_DIVINE_PROTECTION;
}

TankCooldownWindow MainTankCooldownWindow(Player* bot)
{
    TankCooldownWindow const window = ComputeMainTankCooldownWindow(bot);
    return WindowHeld(bot, window) ? TankCooldownWindow::Closed : window;
}

bool MainTankButtonDue(Player* bot, TankCooldownWindow window)
{
    if (window == TankCooldownWindow::Closed)
        return false;

    return window == TankCooldownWindow::Low || !LoneOffTankRaid(bot) || FlameBreathLanding(bot);
}

RaidBurstWindow SartharionBurstWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* boss = GetSartharion(bot);
    if (!boss || !boss->IsInCombat())
        return RaidBurstWindow();

    bool const bossIsTarget = !LoneOffTankRaid(bot) || LandedDrakes(bot).empty();
    if (bossIsTarget && SartharionDamageImmune(bot))
        return RaidBurstWindow{false, false};

    if (boss->HasAura(SpellId::SartharionBerserk) || boss->GetHealthPct() <= SARTHARION_ENRAGE_PCT)
        return RaidBurstWindow();

    bool const open = SartharionBurstWindowOpen(bot);
    return RaidBurstWindow{open, open};
}

std::vector<uint32> const& SartharionOpenerBosses(PlayerbotAI* /*botAI*/)
{
    static std::vector<uint32> const bosses = {NpcId::Sartharion};
    return bosses;
}

bool ArmyHeldForWhelps(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    return LoneOffTankRaid(bot) && SartharionEncounterActive(bot) && !TenebronGone(bot) &&
           !FindUnitByEntries(bot, {NpcId::TwilightWhelp}, ROOM_SEARCH_RADIUS);
}

void UpdateSartharionWindows(SartharionEncounterState& state, Player* bot)
{
    state.burstWindowOpen = state.burstWindowOpen || LandedShadron(bot) || ShadronGone(bot) ||
                            (state.loneOffTank && TenebronOnOffTank(bot));
    state.tormentWaveReached = state.tormentWaveReached || TormentWaveOnMainTank(bot);
}
}
