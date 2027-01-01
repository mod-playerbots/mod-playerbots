/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionHealing.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SartharionDefensives.h"
#include "SartharionState.h"
#include "SartharionWaves.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "Timer.h"
#include <algorithm>
#include <tuple>

namespace OsSartharion
{
namespace
{
constexpr int32 BEACON_REFRESH_MS = 15000;

constexpr int32 WAVE_HOT_LEAD_MS = 7000;
constexpr int32 WAVE_HOT_LEAVE_MS = 3000;
constexpr int32 WAVE_HOT_KEEP_MS = 6000;
constexpr float WAVE_HOT_REACH = 40.0f;
constexpr float WAVE_HOT_MIN_MANA_PCT = 35.0f;

constexpr float GUARDIAN_SPIRIT_REACH = 40.0f;
constexpr int32 GUARDIAN_SPIRIT_REACT_MS = 500;

constexpr float AHEAD_FLOOR_PCT = 25.0f;
constexpr float LATER_SWING_SHARE = 0.6f;
constexpr std::size_t HEALERS_FOR_ONE_AHEAD = 2;

struct WaveHot
{
    char const* name;
    int32 leadMs;
    int32 keepMs;
    uint8 charges;
};

struct WaveHotCast
{
    Player* tank = nullptr;
    uint32 spellId = 0;
};

struct AheadCall
{
    Player* target = nullptr;
    PredictiveHealing::HealAhead plan;
    bool hold = false;
};

struct SpikeCall
{
    Player* tank = nullptr;
    PredictiveHealing::SpikeAnswer answer;
};

bool HolyPaladin(Player* player)
{
    return player->getClass() == CLASS_PALADIN && player->HasSpell(SPELL_BEACON_OF_LIGHT) &&
           PlayerbotAI::IsHeal(player);
}

bool HoldsBeaconDuty(Player* bot) { return HolyPaladin(bot) && BeaconDutyBot(bot) == bot; }

Player* BeaconTank(Player* bot)
{
    Player* tank = SartharionStateOf(bot).fightStartMs ? MainTankOf(bot) : nullptr;
    return tank && tank != bot && tank->IsInMap(bot) ? tank : nullptr;
}

std::vector<WaveHot> const& WaveHotsOf(Player* bot)
{
    static std::vector<WaveHot> const none;
    static std::vector<WaveHot> const druid = {{"rejuvenation", 6000, WAVE_HOT_KEEP_MS, 0},
                                               {"lifebloom", 1500, 4000, 0},
                                               {"wild growth", 0, 4000, 0},
                                               {"regrowth", WAVE_HOT_LEAD_MS, WAVE_HOT_KEEP_MS, 0}};
    static std::vector<WaveHot> const priest = {{"renew", 4000, WAVE_HOT_KEEP_MS, 0},
                                                {"prayer of mending", 1000, 0, 0}};
    static std::vector<WaveHot> const shaman = {{"earth shield", 6000, WAVE_HOT_KEEP_MS, 4},
                                                {"riptide", 4000, WAVE_HOT_KEEP_MS, 0}};

    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return druid;
        case CLASS_PRIEST:
            return priest;
        case CLASS_SHAMAN:
            return shaman;
        default:
            return none;
    }
}

bool HotRunsOut(PlayerbotAI* botAI, Player* tank, WaveHot const& hot, WaveForecast const& wave)
{
    if (wave.side == Wave::None && wave.dueMs >= hot.leadMs)
        return false;

    if (Aura const* own = botAI->GetAura(hot.name, tank, true))
        return own->GetDuration() < wave.dueMs + hot.keepMs || own->GetCharges() < hot.charges;

    return !hot.charges || !botAI->GetAura(hot.name, tank);
}

WaveHotCast WaveHotFor(Player* bot)
{
    std::vector<WaveHot> const& hots = WaveHotsOf(bot);
    if (hots.empty() || !PlayerbotAI::IsHeal(bot))
        return {};

    WaveForecast const wave = ForecastFor(bot);
    bool const open = wave.side == Wave::None ? wave.dueMs <= WAVE_HOT_LEAD_MS
                                              : wave.side == Wave::Right && wave.dueMs >= -WAVE_HOT_LEAVE_MS;
    Player* tank = open ? MainTankOf(bot) : nullptr;
    if (!tank || tank == bot || !tank->IsInMap(bot) || !OnThePlatform(bot) || !OnThePlatform(tank) ||
        bot->GetPowerPct(POWER_MANA) < WAVE_HOT_MIN_MANA_PCT || !bot->IsWithinCombatRange(tank, WAVE_HOT_REACH))
        return {};

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    for (WaveHot const& hot : hots)
    {
        if (!HotRunsOut(botAI, tank, hot, wave))
            continue;

        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", hot.name)->Get();
        if (botAI->CanCastSpell(spellId, tank))
            return {tank, spellId};
    }
    return {};
}

Player* GuardianSpiritTank(Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot) || !IsDutyBot(bot) || !bot->HasSpell(SPELL_GUARDIAN_SPIRIT) || !OnThePlatform(bot))
        return nullptr;

    Player* tank = MainTankOf(bot);
    return tank && tank != bot && tank->IsAlive() && tank->IsInMap(bot) && OnThePlatform(tank) ? tank : nullptr;
}

bool HasButton(Player* tank, uint32 forMs)
{
    return RunningTankDefensive(tank, false, forMs) || ReadyTankDefensiveSpell(tank, false, 0, 0);
}

bool NeedsGuardianSpirit(Player* bot, Player* tank)
{
    int32 const left = FlameBreathLeftMs(bot);
    return left >= 0 && UnderGiftAndTorment(tank) && !tank->HasAura(SPELL_GUARDIAN_SPIRIT) &&
           !HasButton(tank, static_cast<uint32>(left)) && !ArdentDefenderReady(tank) &&
           bot->IsWithinCombatRange(tank, GUARDIAN_SPIRIT_REACH) && bot->IsWithinLOSInMap(tank);
}

bool GuardianSpiritYieldsToOffTank(Player* bot)
{
    Player* tank = MainTankOf(bot);
    Player* offTank = OffTankOf(bot);
    if (!tank || !offTank || offTank == tank || !tank->IsAlive() || !offTank->IsAlive() ||
        offTank->GetHealthPct() >= static_cast<float>(sPlayerbotAIConfig.CriticalHealth))
        return false;

    AiObjectContext* context = GET_PLAYERBOT_AI(bot)->GetAiObjectContext();
    return AI_VALUE(Unit*, "party member to heal") == offTank && HasButton(tank, 0) && ArdentDefenderReady(tank);
}

bool CastOutlastsBreath(Player* bot, int32 breathLeftMs)
{
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        return true;

    Spell* cast = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return cast && cast->getState() == SPELL_STATE_PREPARING &&
           cast->GetCastTimeRemaining() + GUARDIAN_SPIRIT_REACT_MS >= breathLeftMs;
}

uint8 AheadRank(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PALADIN:
            return 0;
        case CLASS_SHAMAN:
            return 1;
        case CLASS_DRUID:
            return 2;
        default:
            return 3;
    }
}

bool Dodges(Player* healer) { return !GET_PLAYERBOT_AI(healer) || MechanicOf(healer) != SartharionMechanic::None; }

std::vector<PredictiveHealing::Healer> PredictedHealers(std::vector<Player*> const& members, Player* kept)
{
    std::vector<Player*> bots = members;
    std::erase_if(bots, [](Player* member) { return !PlayerbotAI::IsHeal(member) || PlayerbotAI::IsTank(member); });
    bool open = kept && bots.size() >= HEALERS_FOR_ONE_AHEAD;
    std::erase_if(bots, [](Player* member) { return !IsDutyBot(member); });

    auto const order = [kept](Player* healer)
    {
        bool const beacon = kept && PredictiveHealing::HoldsBeacon(healer, kept);
        return std::make_tuple(!beacon, AheadRank(healer), healer->GetGUID());
    };
    std::sort(bots.begin(), bots.end(), [&order](Player* a, Player* b) { return order(a) < order(b); });

    std::vector<PredictiveHealing::Healer> healers;
    for (Player* healer : bots)
    {
        bool const ahead =
            open && !Dodges(healer) &&
            (PredictiveHealing::HoldsBeacon(healer, kept) || PredictiveHealing::InHealReach(healer, kept));
        open = open && !ahead;
        healers.push_back({healer, ahead});
    }
    return healers;
}

void AddFlameBreath(PredictiveHealing::Fight& fight, Unit* boss)
{
    Spell* cast = FlameBreathCast(boss);
    if (!cast)
        return;

    uint32 const inMs = static_cast<uint32>(std::max(cast->GetCastTimeRemaining(), 0));
    for (Player* tank : fight.tanks)
        if (InFrontArc(StanceOf(boss), At(tank), 0.0f))
            PredictiveHealing::AddCast(fight, boss, tank, cast->GetSpellInfo(), inMs);
}

bool IsDying(Player* member)
{
    return !PlayerbotAI::IsTank(member) && member->GetHealthPct() < sPlayerbotAIConfig.CriticalHealth;
}

bool FreeToHeal(Player* bot) { return bot->IsAlive() && OnThePlatform(bot) && !Dodges(bot); }

Player* LiveOnPlatform(Player* bot, ObjectGuid guid)
{
    Player* member = ObjectAccessor::GetPlayer(*bot, guid);
    return member && member->IsAlive() && OnThePlatform(member) ? member : nullptr;
}

AheadCall AheadFor(Player* bot)
{
    AheadCall call;
    if (bot->isMoving() || !FreeToHeal(bot))
        return call;

    if (PredictiveHealing::HealAhead const* due =
            PredictiveHealing::DueAhead(SartharionStateOf(bot).prediction, bot, call.hold))
    {
        call.plan = *due;
        call.target = LiveOnPlatform(bot, due->target);
    }
    return call;
}

SpikeCall SpikeFor(Player* bot)
{
    SpikeCall call;
    PredictiveHealing::SpikeAnswer const* due =
        FreeToHeal(bot) ? PredictiveHealing::DueSpike(SartharionStateOf(bot).prediction, bot) : nullptr;
    Player* tank = due ? LiveOnPlatform(bot, due->tank) : nullptr;
    if (tank && PredictiveHealing::InHealReach(bot, tank))
        call = {tank, *due};

    return call;
}
}

Player* BeaconDutyBot(Player* bot)
{
    return Lowest(LivingRaiders(bot), [](Player* member) { return IsDutyBot(member) && HolyPaladin(member); },
                  [](Player* member) { return member->GetGUID(); });
}

bool BeaconOnMainTank(Player* bot) { return HoldsBeaconDuty(bot) && BeaconTank(bot); }

Player* BeaconDue(Player* bot)
{
    Player* tank = OnThePlatform(bot) && HoldsBeaconDuty(bot) ? BeaconTank(bot) : nullptr;
    Aura const* beacon = tank ? tank->GetAura(SPELL_BEACON_OF_LIGHT, bot->GetGUID()) : nullptr;
    if (!tank || (beacon && beacon->GetDuration() >= BEACON_REFRESH_MS))
        return nullptr;

    return GET_PLAYERBOT_AI(bot)->CanCastSpell(SPELL_BEACON_OF_LIGHT, tank) ? tank : nullptr;
}

bool GuardianSpiritKept(Player* bot)
{
    return IsDutyBot(bot) && bot->HasSpell(SPELL_GUARDIAN_SPIRIT) && SartharionStateOf(bot).loneOffTank &&
           !DrakeGone(bot, OS_DATA_SHADRON) && !DrakeGone(bot, OS_DATA_VESPERON) &&
           !GuardianSpiritYieldsToOffTank(bot);
}

Player* GuardianSpiritDue(Player* bot)
{
    Player* tank = GuardianSpiritTank(bot);
    bool const due = tank && NeedsGuardianSpirit(bot, tank) &&
                     GET_PLAYERBOT_AI(bot)->CanCastSpell(SPELL_GUARDIAN_SPIRIT, tank);
    return due ? tank : nullptr;
}

void InterruptForGuardianSpirit(Player* bot)
{
    int32 const left = SartharionStateOf(bot).loneOffTank ? FlameBreathLeftMs(bot) : -1;
    if (left < 0)
        return;

    for (Player* member : LivingRaiders(bot))
    {
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        Player* tank = memberAI ? GuardianSpiritTank(member) : nullptr;
        if (tank && !member->GetSpellHistory()->HasCooldown(SPELL_GUARDIAN_SPIRIT) &&
            CastOutlastsBreath(member, left) && NeedsGuardianSpirit(member, tank))
            memberAI->RequestSpellInterrupt();
    }
}

bool WaveHotDue(Player* bot) { return WaveHotFor(bot).spellId != 0; }

bool CastWaveHot(Player* bot)
{
    WaveHotCast const cast = WaveHotFor(bot);
    return cast.spellId && GET_PLAYERBOT_AI(bot)->CastSpell(cast.spellId, cast.tank);
}

void UpdatePrediction(SartharionEncounterState& state, Player* bot)
{
    uint32 const now = getMSTime();
    if (!PredictiveHealing::BeginRun(state.prediction, now))
        return;

    FightView const& view = ViewOf(bot);
    if (!view.active)
    {
        PredictiveHealing::Stop(state.prediction);
        return;
    }

    PredictiveHealing::Fight fight;
    fight.members = LivingRaiders(bot);
    std::erase_if(fight.members, [](Player* member) { return !OnThePlatform(member); });
    for (Player* tank : {MainTankOf(bot), OffTankOf(bot)})
        if (tank && std::find(fight.members.begin(), fight.members.end(), tank) != fight.members.end())
            fight.tanks.push_back(tank);

    Player* const kept = fight.tanks.empty() ? nullptr : fight.tanks.front();
    fight.attackers.push_back({view.boss->ToCreature(), LATER_SWING_SHARE});
    AddFlameBreath(fight, view.boss);
    fight.healers = PredictedHealers(fight.members, kept);
    fight.floorPct = AHEAD_FLOOR_PCT;
    fight.busy = &Dodges;
    fight.dying = &IsDying;
    fight.beaconFeed = [&fight, kept](Player* healer)
    {
        Player* lowest = nullptr;
        for (Player* member : fight.members)
            if (member != kept && (!lowest || member->GetHealthPct() < lowest->GetHealthPct()) &&
                PredictiveHealing::InHealReach(healer, member))
                lowest = member;

        return lowest;
    };
    PredictiveHealing::Run(state.prediction, bot, fight, now);
}

bool SpikeHealDue(Player* bot) { return SpikeFor(bot).tank; }

bool CastSpikeHeal(Player* bot)
{
    SpikeCall const call = SpikeFor(bot);
    if (!call.tank || !PredictiveHealing::CastSpike(GET_PLAYERBOT_AI(bot), call.answer, call.tank))
        return false;

    SartharionNoteSpikeHeal(bot);
    return true;
}

bool HealAheadDue(Player* bot) { return AheadFor(bot).target; }

bool CastHealAhead(Player* bot)
{
    AheadCall const call = AheadFor(bot);
    if (!call.target || call.hold)
        return call.target;

    if (!PredictiveHealing::CastAhead(GET_PLAYERBOT_AI(bot), call.plan, call.target))
        return false;

    SartharionNoteHealAhead(bot, call.plan);
    return true;
}
}
