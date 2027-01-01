/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronAreaTaunt.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "YoggSaronArmy.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronPile.h"
#include "YoggSaronRoar.h"
#include "YoggSaronState.h"
#include "YoggSaronTankSaves.h"
#include <algorithm>
#include <tuple>
#include <unordered_map>

namespace UldYoggSaron
{
namespace
{
using YoggSaronShoutTurn::Moment;
using YoggSaronShoutTurn::Pile;
using YoggSaronShoutTurn::Step;

constexpr char const* HAND_OF_PROTECTION = "hand of protection";
constexpr uint32 HAND_OF_PROTECTION_RANKS[] = {1022, 5599, 10278};
constexpr uint32 SPELL_CHALLENGING_SHOUT = 1161;
constexpr uint32 SPELL_CHALLENGING_ROAR = 5209;
constexpr uint32 SPELL_FORBEARANCE = 25771;
constexpr uint32 SPELL_DRUID_ENRAGE = 5229;
constexpr uint32 SCAN_MS = 250;
constexpr uint32 COVER_GIVE_UP_MS = 4000;
constexpr uint32 COVER_EXPECTED_MS = 2000;
constexpr uint32 PASSED_MS = 5000;
constexpr float LOOSE_REACH_YD = 20.0f;
constexpr float STAGE_FAR_YD = 15.0f;

bool OnPlatform(Player* player) { return player && player->IsAlive() && OnPlatformLevel(player); }

uint32 ProtectedMs(Player* player)
{
    int32 left = 0;
    for (uint32 const rank : HAND_OF_PROTECTION_RANKS)
        if (Aura const* aura = player->GetAura(rank))
            left = std::max(left, aura->GetDuration());

    return static_cast<uint32>(left);
}

uint32 RunningMs(YoggSaronEncounterState::AreaTaunt const& area, Player* holder)
{
    uint32 const passed = getMSTimeDiff(area.shoutMs, getMSTime());
    return OnPlatform(holder) && passed < YoggSaronShoutTurn::RUN_MS ? YoggSaronShoutTurn::RUN_MS - passed : 0;
}

uint32 WeightOf(Unit* guardian)
{
    if (!guardian->IsAlive() || !IsImmortalGuardian(guardian) || guardian->HasAura(SPELL_WEAKENED))
        return 0;

    return static_cast<uint32>(YoggSaronPile::Weight(static_cast<int>(guardian->GetAuraCount(SPELL_EMPOWERED))));
}

uint32 ShoutSpellId(Player* member)
{
    if (member->getClass() == CLASS_WARRIOR)
        return SPELL_CHALLENGING_SHOUT;

    return member->getClass() == CLASS_DRUID ? SPELL_CHALLENGING_ROAR : 0;
}

bool Ready(Player* member, uint32 spellId)
{
    return spellId && member->HasSpell(spellId) && !member->GetSpellHistory()->HasCooldown(spellId);
}

bool CanPayShout(Player* member)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(ShoutSpellId(member));
    return info && (member->getClass() != CLASS_DRUID || YoggSaronInBearForm(member)) && PowerCovers(member, info);
}

bool CanShout(Player* member)
{
    if (!IsYoggSaronBot(member) || PlayerbotAI::IsTank(member) || PlayerbotAI::IsHeal(member) ||
        !Ready(member, ShoutSpellId(member)) || YoggSaronHelpless(member) || YoggSaronBeaconBusy(member) ||
        (member->HasAura(SPELL_FORBEARANCE) && !ProtectedMs(member)))
        return false;

    return member->getClass() != CLASS_DRUID || CanPayShout(member) ||
           (YoggSaronBearReady(member) && Ready(member, SPELL_DRUID_ENRAGE));
}

bool CanProtect(Player* member, Player* taunter)
{
    if (!IsYoggSaronBot(member) || member == taunter || member->getClass() != CLASS_PALADIN ||
        YoggSaronHelpless(member) || !AiOf(member))
        return false;

    uint32 const spellId = SpellIdOf(member, HAND_OF_PROTECTION);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && Ready(member, spellId) && PowerCovers(member, info);
}

bool InProtectReach(Player* paladin, Player* taunter)
{
    return paladin->IsWithinDistInMap(taunter, ULDUAR_YOGG_SARON_HAND_OF_PROTECTION_RANGE) &&
           paladin->IsWithinLOSInMap(taunter);
}

bool StageFar(Player* member)
{
    return member->GetExactDist2d(ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT) > STAGE_FAR_YD;
}

// the bot's cast check refuses bear form and Enrage under Hand of Protection, a druid needs both first
bool ReadyForCover(Player* taunter) { return !StageFar(taunter) && CanPayShout(taunter); }

Player* PickTaunter(std::vector<Player*> const& members, YoggSaronEncounterState::AreaTaunt const& area)
{
    return Lowest(
        members, [&area](Player* member) { return member->GetGUID() != area.holder && CanShout(member); },
        [&area](Player* member)
        {
            return std::make_tuple(StageFar(member), area.taunter != member->GetGUID(),
                                   member->getClass() != CLASS_WARRIOR, PlayerbotAI::IsRanged(member),
                                   member->GetGUID());
        });
}

Player* PickProtector(std::vector<Player*> const& members, Player* taunter, YoggSaronEncounterState const& state)
{
    auto const passed = [&state](Player* member)
    {
        auto const pass = state.areaCoverPassed.find(member->GetGUID());
        return pass != state.areaCoverPassed.end() && getMSTimeDiff(pass->second, getMSTime()) < PASSED_MS;
    };

    return Lowest(
        members, [&](Player* member) { return CanProtect(member, taunter) && !passed(member); },
        [&](Player* member)
        {
            return std::make_tuple(!InProtectReach(member, taunter), PlayerbotAI::IsTank(member),
                                   state.areaTaunt.protector != member->GetGUID(), YoggSaronBeaconBusy(member),
                                   PlayerbotAI::IsHeal(member), member->GetGUID());
        });
}

void JudgePiles(Moment& moment, std::vector<Player*> const& members, YoggSaronEncounterState const& state,
                bool underLine)
{
    std::unordered_map<Player*, uint32> onTank;
    uint32 loose = 0;
    for (Player* member : members)
    {
        bool const tank = PlayerbotAI::IsTank(member);
        for (Unit* attacker : member->getAttackers())
        {
            uint32 const weight = attacker->GetVictim() == member && !state.beaconDrags.count(attacker->GetGUID())
                                      ? WeightOf(attacker)
                                      : 0;
            if (!weight)
                continue;

            if (Player* owner = tank                             ? member
                                : YoggSaronAreaTaunted(attacker) ? YoggSaronAreaTauntOwner(attacker)
                                                                 : nullptr)
                onTank[owner] += weight;
            else if (attacker->GetExactDist2d(ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT) <= LOOSE_REACH_YD)
                loose += weight;
        }
    }

    auto const judge = [&moment](Pile const& pile)
    {
        moment.soon = moment.soon || YoggSaronShoutTurn::Soon(pile);
        moment.deadly = moment.deadly || YoggSaronShoutTurn::Deadly(pile);
    };
    for (Player* member : members)
        if (auto const pile = onTank.find(member); pile != onTank.end())
            judge({member->GetHealthPct(), pile->second, YoggSaronTankCutMs(member), underLine});

    judge({0.0f, loose, 0, underLine});
}

void EndRun(Player* holder)
{
    if (!holder)
        return;

    if (IsYoggSaronBot(holder))
        for (uint32 const rank : HAND_OF_PROTECTION_RANKS)
            holder->RemoveAurasDueToSpell(rank);
}

YoggSaronEncounterState const* StateWithRun(Player* player)
{
    YoggSaronEncounterState const* state = player ? YoggSaronStateOf(player) : nullptr;
    bool const runs = state && state->areaTaunt.holder &&
                      RunningMs(state->areaTaunt, ObjectAccessor::GetPlayer(*player, state->areaTaunt.holder));
    return runs ? state : nullptr;
}

Player* CoverTarget(Player* bot)
{
    YoggSaronEncounterState const* state = bot->getClass() == CLASS_PALADIN ? YoggSaronStateOf(bot) : nullptr;
    if (!state || state->areaTaunt.step != Step::Cover || state->areaTaunt.protector != bot->GetGUID())
        return nullptr;

    Player* taunter = ObjectAccessor::GetPlayer(*bot, state->areaTaunt.taunter);
    bool const due = OnPlatform(taunter) && !ProtectedMs(taunter) && ReadyForCover(taunter) &&
                     AiOf(bot)->CanCastSpell(HAND_OF_PROTECTION, taunter);
    return due ? taunter : nullptr;
}

char const* NextShoutSpell(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || state->areaTaunt.step < Step::Cover || state->areaTaunt.taunter != bot->GetGUID())
        return nullptr;

    bool const druid = bot->getClass() == CLASS_DRUID;
    if (CanPayShout(bot))
    {
        if (state->areaTaunt.step != Step::Shout || ProtectedMs(bot) < YoggSaronShoutTurn::RUN_MS ||
            YoggSaronHelpless(bot))
            return nullptr;

        // don't ask CanCastSpell here, players are immune to taunts so it always refuses the shout
        return druid ? "challenging roar" : "challenging shout";
    }

    if (!druid)
        return nullptr;

    if (YoggSaronInBearForm(bot))
        return AiOf(bot)->CanCastSpell("enrage", bot) ? "enrage" : nullptr;

    for (char const* form : {"dire bear form", "bear form"})
        if (AiOf(bot)->CanCastSpell(form, bot))
            return form;

    return nullptr;
}
}

void YoggSaronTickAreaTaunt(YoggSaronEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !OnPlatform(bot) || !ScanDue(state.areaScanMs, SCAN_MS))
        return;

    YoggSaronEncounterState::AreaTaunt& area = state.areaTaunt;
    if (YoggSaronBeforePhase3(bot))
    {
        area = {};
        state.areaCoverPassed.clear();
        state.army = {};
    }

    if (!YoggSaronInPhase3(bot))
        return;

    Moment moment;
    if (area.holder)
    {
        Player* holder = ObjectAccessor::GetPlayer(*bot, area.holder);
        moment.runningMs = RunningMs(area, holder);
        if (!moment.runningMs)
        {
            EndRun(holder);
            area.holder.Clear();
            area.shoutMs = 0;
        }
    }

    std::vector<Player*> members = LivingRaiders(bot);
    std::erase_if(members, [](Player* member) { return !OnPlatformLevel(member); });
    Creature* yogg = LivingYogg(bot);
    JudgePiles(moment, members, state, yogg && yogg->GetHealthPct() < ULDUAR_YOGG_SARON_SAVE_LINE_PCT);

    uint32 const now = getMSTime();
    Player* const before = area.taunter ? ObjectAccessor::GetPlayer(*bot, area.taunter) : nullptr;
    if (area.step == Step::Cover && before && !ProtectedMs(before) &&
        getMSTimeDiff(area.coverMs, now) >= COVER_GIVE_UP_MS)
    {
        state.areaCoverPassed[area.protector] = now;
        area.coverMs = now;
    }

    bool const wanted = moment.soon || moment.runningMs || (before && ProtectedMs(before));
    Player* const taunter = wanted ? PickTaunter(members, area) : nullptr;
    moment.protectedMs = taunter ? ProtectedMs(taunter) : 0;
    Player* const protector = taunter && !moment.protectedMs ? PickProtector(members, taunter, state) : nullptr;

    Step step = protector || moment.protectedMs ? StepOf(moment) : Step::None;
    if (step >= Step::Cover &&
        (state.markWindow || (!moment.protectedMs && (YoggSaronRoarCasting(bot) || StageFar(taunter) ||
                                                      !InProtectReach(protector, taunter)))))
        step = Step::Stage;

    if (step == Step::Cover)
    {
        bool const begins = area.step != Step::Cover;
        if (begins)
            YoggSaronCancelAbilityLock(taunter);

        if (begins || !ReadyForCover(taunter))
            area.coverMs = now;
    }

    area.taunter = taunter ? taunter->GetGUID() : ObjectGuid::Empty;
    if (!moment.protectedMs)
        area.protector = protector ? protector->GetGUID() : ObjectGuid::Empty;

    area.step = step;

    YoggSaronArmyTurn::Moment army;
    army.yoggPct = yogg ? yogg->GetHealthPct() : 100.0f;
    army.deadly = moment.deadly;
    army.areaTaunt = step >= Step::Cover || moment.runningMs;
    army.markWindow = state.markWindow;
    YoggSaronElectArmy(state, members, army);
}

bool YoggSaronAreaTauntRunning(Player* bot) { return StateWithRun(bot) != nullptr; }

bool YoggSaronAreaTaunted(Unit* guardian)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(guardian);
    return state && state->areaTaunt.holder &&
           (guardian->HasAura(SPELL_CHALLENGING_SHOUT, state->areaTaunt.holder) ||
            guardian->HasAura(SPELL_CHALLENGING_ROAR, state->areaTaunt.holder));
}

bool YoggSaronAreaTauntHolder(Player* player)
{
    YoggSaronEncounterState const* state = StateWithRun(player);
    return state && state->areaTaunt.holder == player->GetGUID();
}

Player* YoggSaronAreaTauntOwner(Unit* guardian)
{
    Player* owner = nullptr;
    float most = 0.0f;
    for (ThreatReference const* ref : guardian->GetThreatMgr().GetUnsortedThreatList())
    {
        Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
        if (!OnPlatform(player) || !PlayerbotAI::IsTank(player) || (owner && ref->GetThreat() <= most))
            continue;

        owner = player;
        most = ref->GetThreat();
    }

    return owner;
}

bool YoggSaronTankLeavesAreaTaunt(Player* bot, Unit* target)
{
    return target && target->IsAlive() && PlayerbotAI::IsTank(bot) && !YoggSaronBeaconDragging(bot) &&
           YoggSaronAreaTaunted(target);
}

bool YoggSaronAreaTauntStarting(Player* tank)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(tank);
    Player* taunter = state && state->areaTaunt.step >= Step::Cover
                          ? ObjectAccessor::GetPlayer(*tank, state->areaTaunt.taunter)
                          : nullptr;
    return taunter && (ProtectedMs(taunter) ||
                       (ReadyForCover(taunter) &&
                        getMSTimeDiff(state->areaTaunt.coverMs, getMSTime()) < COVER_EXPECTED_MS));
}

bool YoggSaronAreaTauntElected(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->areaTaunt.step != Step::None && state->areaTaunt.taunter == bot->GetGUID();
}

bool YoggSaronAreaTauntReserves(Player* paladin)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(paladin);
    return state && state->areaTaunt.step != Step::None && state->areaTaunt.protector == paladin->GetGUID();
}

bool YoggSaronAreaTauntFormHeld(Player* bot)
{
    if (bot->getClass() != CLASS_DRUID)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && ((state->areaTaunt.step >= Step::Cover && state->areaTaunt.taunter == bot->GetGUID()) ||
                     YoggSaronAreaTauntHolder(bot));
}

bool AreaStageDue(Player* bot)
{
    return YoggSaronAreaTauntElected(bot) && AiOf(bot)->CanMove() &&
           bot->GetExactDist2d(ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT) > ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT_RADIUS;
}

bool WalkToAreaStage(YoggSaronWalker& legs, Player* bot)
{
    Position const& spot = ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT;
    return YoggSaronWalkMakingProgress(bot, "areataunt", spot) && legs.GoTo(YoggSaronBodyRoute(bot, spot));
}

bool AreaCoverDue(Player* bot) { return CoverTarget(bot) != nullptr; }

bool CastAreaCover(Player* bot)
{
    Player* taunter = CoverTarget(bot);
    return taunter && AiOf(bot)->CastSpell(HAND_OF_PROTECTION, taunter);
}

bool AreaShoutDue(Player* bot) { return NextShoutSpell(bot) != nullptr; }

bool CastAreaShout(Player* bot)
{
    char const* spell = NextShoutSpell(bot);
    if (!spell)
        return false;

    std::string const name = spell;
    if (name.ends_with("bear form") && bot->GetShapeshiftForm() != FORM_NONE)
        AiOf(bot)->RemoveShapeshift();

    if (!AiOf(bot)->CastSpell(name, bot))
        return false;

    if (!name.starts_with("challenging"))
        return true;

    if (YoggSaronEncounterState const* state = YoggSaronStateOf(bot); state && state->areaTaunt.holder)
        EndRun(ObjectAccessor::GetPlayer(*bot, state->areaTaunt.holder));

    NoteYoggSaronAreaShout(bot);
    return true;
}
}
