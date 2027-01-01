/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidPrePullSteps.h"
#include "AiFactory.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "RaidPrePull.h"
#include "RaidWaitingPlaces.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <iterator>
#include <string>
#include <unordered_set>

using namespace RaidPrePullSchedule;

namespace
{
constexpr float BOSS_AGGRO_RANGE = 23.0f;
constexpr float RUN_ALONG_BEHIND = 4.0f;
constexpr float RUN_STOP_DISTANCE = 3.0f;
constexpr uint32 LATE_TAUNT_MS = 1500;
constexpr uint32 THREAT_SPELL_MS = 2500;
constexpr uint32 WALK_STALL_MS = 500;
constexpr uint32 SPELL_LIFE_TAP_GLYPH = 63320;

enum class CastOn : uint8
{
    Self,
    Tank,
    Boss
};

enum class Who : uint8
{
    Any,
    Healer,
    Tank
};

enum class SkipWhen : uint8
{
    Never,
    OwnUp,
    AnyUp
};

struct StepRow
{
    Step step;
    uint8 playerClass;
    Who who;
    char const* spell;
    CastOn on;
    SkipWhen skip;
    Window window = {};
    uint32 needsAura = 0;
};

constexpr StepRow STEP_ROWS[] = {
    {Step::Army, CLASS_DEATH_KNIGHT, Who::Any, "army of the dead", CastOn::Self, SkipWhen::Never},
    {Step::Totems, CLASS_SHAMAN, Who::Any, "call of the elements", CastOn::Self, SkipWhen::Never},
    {Step::TankCare, CLASS_PRIEST, Who::Healer, "prayer of mending", CastOn::Tank, SkipWhen::OwnUp},
    {Step::TankCare, CLASS_PRIEST, Who::Healer, "power word: shield", CastOn::Tank, SkipWhen::AnyUp},
    {Step::TankCare, CLASS_SHAMAN, Who::Healer, "earth shield", CastOn::Tank, SkipWhen::AnyUp},
    {Step::TankCare, CLASS_PALADIN, Who::Healer, "beacon of light", CastOn::Tank, SkipWhen::AnyUp},
    {Step::TankCare, CLASS_PALADIN, Who::Healer, "sacred shield", CastOn::Tank, SkipWhen::AnyUp},
    {Step::TankCare, CLASS_DRUID, Who::Healer, "rejuvenation", CastOn::Tank, SkipWhen::OwnUp},
    {Step::TankCare, CLASS_DRUID, Who::Healer, "lifebloom", CastOn::Tank, SkipWhen::OwnUp},
    {Step::MirrorImage, CLASS_MAGE, Who::Any, "mirror image", CastOn::Self, SkipWhen::Never},
    {Step::Redirect, CLASS_HUNTER, Who::Any, "misdirection", CastOn::Tank, SkipWhen::Never},
    {Step::Redirect, CLASS_ROGUE, Who::Any, "tricks of the trade", CastOn::Tank, SkipWhen::Never},
    {Step::OwnBuff, CLASS_WARRIOR, Who::Any, "bloodrage", CastOn::Self, SkipWhen::Never, {10000, 4000}},
    {Step::OwnBuff, CLASS_WARRIOR, Who::Tank, "commanding shout", CastOn::Self, SkipWhen::Never, {8000, 3000}},
    {Step::OwnBuff, CLASS_DRUID, Who::Tank, "enrage", CastOn::Self, SkipWhen::Never, {10000, 8500}},
    {Step::OwnBuff, CLASS_DEATH_KNIGHT, Who::Any, "ghoul frenzy", CastOn::Self, SkipWhen::Never, {8000, 3000}},
    {Step::OwnBuff, CLASS_DEATH_KNIGHT, Who::Any, "horn of winter", CastOn::Self, SkipWhen::Never, {1500, 200}},
    {Step::OwnBuff, CLASS_WARLOCK, Who::Any, "life tap", CastOn::Self, SkipWhen::Never, {5000, 1000},
     SPELL_LIFE_TAP_GLYPH},
    {Step::OwnBuff, CLASS_PALADIN, Who::Tank, "holy shield", CastOn::Self, SkipWhen::OwnUp, {3000, 1600}},
    {Step::OwnBuff, CLASS_PALADIN, Who::Tank, "divine plea", CastOn::Self, SkipWhen::OwnUp, {1500, 0}},
    {Step::OwnBuff, CLASS_HUNTER, Who::Any, "hunter's mark", CastOn::Boss, SkipWhen::AnyUp, {2000, 300}},
};

constexpr uint32 ROW_COUNT = static_cast<uint32>(std::size(STEP_ROWS));
constexpr uint32 POTION_DONE = 1u << ROW_COUNT;
constexpr uint32 LONG_CAST_DONE = 1u << (ROW_COUNT + 1);
static_assert(ROW_COUNT + 2 <= 32, "one bit per step row");

bool StepOff(RaidPrePullJob const& job, Step step) { return job.stepsOff & StepBit(step); }

char const* LongCastSpell(Player* bot)
{
    uint8 const tab = AiFactory::GetPlayerSpecTab(bot);
    switch (bot->getClass())
    {
        case CLASS_MAGE:
            return tab == MAGE_TAB_ARCANE ? "arcane blast" : tab == MAGE_TAB_FIRE ? "pyroblast" : "frostbolt";
        case CLASS_WARLOCK:
            return tab == WARLOCK_TAB_DESTRUCTION ? "soul fire" : "shadow bolt";
        case CLASS_DRUID:
            return tab == DRUID_TAB_BALANCE ? "wrath" : nullptr;
        case CLASS_SHAMAN:
            return tab == SHAMAN_TAB_ELEMENTAL ? "lightning bolt" : nullptr;
        case CLASS_PRIEST:
            return tab == PRIEST_TAB_SHADOW ? "vampiric touch" : nullptr;
        case CLASS_HUNTER:
            return "steady shot";
        default:
            return nullptr;
    }
}

struct DamageForm
{
    char const* spell = nullptr;
    ShapeshiftForm form = FORM_NONE;
};

DamageForm DamageFormOf(Player* bot)
{
    uint8 const tab = AiFactory::GetPlayerSpecTab(bot);
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return tab == WARRIOR_TAB_FURY ? DamageForm{"berserker stance", FORM_BERSERKERSTANCE}
                                           : DamageForm{"battle stance", FORM_BATTLESTANCE};
        case CLASS_DRUID:
            return tab == DRUID_TAB_BALANCE ? DamageForm{"moonkin form", FORM_MOONKIN}
                                            : DamageForm{"cat form", FORM_CAT};
        case CLASS_PRIEST:
            return {"shadowform", FORM_SHADOW};
        default:
            return {};
    }
}

char const* FormSpell(PlayerbotAI* botAI, int32 untilZeroMs)
{
    Player* bot = botAI->GetBot();
    if (PlayerbotAI::IsTank(bot))
        return EncounterHelpers::TankFormSpell(botAI);

    if (untilZeroMs > REST_ENDS_MS || !PlayerbotAI::IsDps(bot))
        return nullptr;

    DamageForm const wanted = DamageFormOf(bot);
    bool const due = wanted.spell && bot->GetShapeshiftForm() != wanted.form && botAI->CanCastSpell(wanted.spell, bot);
    return due ? wanted.spell : nullptr;
}

struct LongCast
{
    char const* spell = nullptr;
    uint32 spellId = 0;
    uint32 castMs = 0;
    Unit* boss = nullptr;
};

LongCast ReadLongCast(PlayerbotAI* botAI, RaidPrePullState const& state, RaidPrePullJob const& job)
{
    Player* bot = botAI->GetBot();
    if (state.scripted || StepOff(job, Step::LongCast) || !PlayerbotAI::IsRangedDps(bot))
        return {};

    LongCast cast;
    cast.spell = LongCastSpell(bot);
    cast.boss = cast.spell ? botAI->GetUnit(job.boss) : nullptr;
    cast.spellId =
        cast.boss ? botAI->GetAiObjectContext()->GetValue<uint32>("spell id", cast.spell)->Get() : 0;
    SpellInfo const* info = cast.spellId ? sSpellMgr->GetSpellInfo(cast.spellId) : nullptr;
    if (!info || !EncounterHelpers::IsInSpellReach(bot, cast.boss, cast.spellId) ||
        !bot->IsWithinLOSInMap(cast.boss))
        return {};

    cast.castMs = info->CalcCastTime(bot);
    return cast.castMs ? cast : LongCast();
}

bool DrinksPotion(Player* bot, RaidPrePullJob const& job)
{
    return sPlayerbotAIConfig.OffensivePotions && !StepOff(job, Step::Potion) && !PlayerbotAI::IsHeal(bot);
}

bool ArmyWakesBoss(Player* bot, RaidPrePullState const& state, RaidPrePullJob const& job)
{
    Creature* boss = state.scripted ? nullptr : ObjectAccessor::GetCreature(*bot, job.boss);
    return boss && !boss->HasReactState(REACT_PASSIVE) && !boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) &&
           bot->GetExactDist2d(boss) < RaidWaitingArmyClearance(boss, bot);
}

bool RowFits(Player* bot, RaidPrePullState const& state, StepRow const& row, RaidPrePullJob const& job)
{
    if (row.playerClass != bot->getClass() || StepOff(job, row.step) ||
        (row.needsAura && !bot->HasAura(row.needsAura)) ||
        (row.step == Step::Army && ArmyWakesBoss(bot, state, job)))
        return false;

    return row.who == Who::Any || (row.who == Who::Healer ? PlayerbotAI::IsHeal(bot) : PlayerbotAI::IsTank(bot));
}

Window RowWindow(StepRow const& row, uint32 longCastMs)
{
    return row.step == Step::OwnBuff ? BeforeCast(row.window, longCastMs) : WindowOf(row.step, longCastMs);
}

bool CastRow(PlayerbotAI* botAI, StepRow const& row, RaidPrePullJob const& job)
{
    Unit* target = row.on == CastOn::Self ? botAI->GetBot()
                                          : botAI->GetUnit(row.on == CastOn::Tank ? job.tank : job.boss);
    if (!target || !target->IsAlive())
        return false;

    if (row.skip != SkipWhen::Never && botAI->HasAura(row.spell, target, false, row.skip == SkipWhen::OwnUp))
        return false;

    return botAI->CanCastSpell(row.spell, target) && botAI->CastSpell(row.spell, target);
}

RaidPrePullBot* RecordOf(Player* bot, RaidPrePullState* state)
{
    if (!state || state->phase == RaidPrePullPhase::Idle)
        return nullptr;

    auto const itr = state->bots.find(bot->GetGUID());
    return itr != state->bots.end() && itr->second.job.ready ? &itr->second : nullptr;
}

bool HoldsBossFirst(RaidPrePullState const& state, RaidPrePullBot const& record)
{
    return state.phase == RaidPrePullPhase::Engaged && record.running && record.job.takesBoss &&
           record.job.tankWalkHeld;
}

bool LateTauntDue(PlayerbotAI* botAI, RaidPrePullState const& state, RaidPrePullBot const& record)
{
    if (state.phase != RaidPrePullPhase::Engaged || !record.job.takesBoss || record.taunted ||
        getMSTimeDiff(state.engagedMs, state.memoMs) > LATE_TAUNT_MS)
        return false;

    Unit* boss = botAI->GetUnit(record.job.boss);
    return boss && boss->IsAlive() && boss->IsInCombat() && boss->GetVictim() != botAI->GetBot() &&
           EncounterHelpers::ClassTauntReady(botAI);
}

bool Taunt(PlayerbotAI* botAI, RaidPrePullBot& record)
{
    Unit* boss = botAI->GetUnit(record.job.boss);
    if (record.taunted || !EncounterHelpers::ClassTauntReady(botAI) || !EncounterHelpers::CastClassTaunt(botAI, boss))
        return false;

    record.taunted = true;
    return true;
}

char const* ThreatSpell(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return "heroic throw";
        case CLASS_PALADIN:
            return "avenger's shield";
        case CLASS_DRUID:
            return "faerie fire (feral)";
        case CLASS_DEATH_KNIGHT:
            return "icy touch";
        default:
            return nullptr;
    }
}

bool ThreatSpellDue(PlayerbotAI* botAI, RaidPrePullState const& state, RaidPrePullBot const& record)
{
    if (state.phase != RaidPrePullPhase::Engaged || !record.job.takesBoss || record.threatSpellDone ||
        getMSTimeDiff(state.engagedMs, state.memoMs) > THREAT_SPELL_MS)
        return false;

    char const* spell = ThreatSpell(botAI->GetBot());
    Unit* boss = spell ? botAI->GetUnit(record.job.boss) : nullptr;
    return boss && boss->IsAlive() && boss->IsInCombat() && botAI->CanCastSpell(spell, boss);
}

bool CastThreatSpell(PlayerbotAI* botAI, RaidPrePullBot& record)
{
    if (!botAI->CastSpell(ThreatSpell(botAI->GetBot()), botAI->GetUnit(record.job.boss)))
        return false;

    record.threatSpellDone = true;
    return true;
}
}  // namespace

bool IsRaidPrePullPotionDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    RaidPrePullState* state = FindRaidPrePull(bot);
    RaidPrePullBot const* record = RecordOf(bot, state);
    return record && state->phase == RaidPrePullPhase::Counting && !(record->stepsDone & POTION_DONE) &&
           DrinksPotion(bot, record->job) &&
           WindowOf(Step::Potion, ReadLongCast(botAI, *state, record->job).castMs).Holds(state->UntilZeroMs());
}

bool RaidPrePullStepTrigger::IsActive()
{
    RaidPrePullState* state = TickRaidPrePull(botAI);
    RaidPrePullBot const* record = RecordOf(bot, state);
    if (!record)
        return false;

    if (state->phase == RaidPrePullPhase::Engaged)
        return LateTauntDue(botAI, *state, *record) || ThreatSpellDue(botAI, *state, *record);

    int32 const until = state->UntilZeroMs();
    if (until < 0)
        return false;

    if (FormSpell(botAI, until))
        return true;

    LongCast const cast = ReadLongCast(botAI, *state, record->job);
    for (uint32 row = 0; row < ROW_COUNT; ++row)
        if (!(record->stepsDone & (1u << row)) && RowFits(bot, *state, STEP_ROWS[row], record->job) &&
            RowWindow(STEP_ROWS[row], cast.castMs).Holds(until))
            return true;

    if (!(record->stepsDone & POTION_DONE) && DrinksPotion(bot, record->job) &&
        WindowOf(Step::Potion, cast.castMs).Holds(until))
        return true;

    return !(record->stepsDone & LONG_CAST_DONE) && WindowOf(Step::LongCast, cast.castMs).Holds(until);
}

bool RaidPrePullStepAction::Execute(Event /*event*/)
{
    RaidPrePullState* state = FindRaidPrePull(bot);
    RaidPrePullBot* record = RecordOf(bot, state);
    if (!record)
        return false;

    if (state->phase == RaidPrePullPhase::Engaged)
    {
        if (LateTauntDue(botAI, *state, *record) && Taunt(botAI, *record))
            return true;

        return ThreatSpellDue(botAI, *state, *record) && CastThreatSpell(botAI, *record);
    }

    int32 const until = state->UntilZeroMs();
    char const* form = FormSpell(botAI, until);
    if (form && botAI->CastSpell(form, bot))
        return true;

    LongCast const cast = ReadLongCast(botAI, *state, record->job);
    for (uint32 row = 0; row < ROW_COUNT; ++row)
    {
        StepRow const& step = STEP_ROWS[row];
        if (record->stepsDone & (1u << row) || !RowFits(bot, *state, step, record->job) ||
            !RowWindow(step, cast.castMs).Holds(until) || !CastRow(botAI, step, record->job))
            continue;

        record->stepsDone |= 1u << row;
        return true;
    }

    if (!(record->stepsDone & POTION_DONE) && DrinksPotion(bot, record->job) &&
        WindowOf(Step::Potion, cast.castMs).Holds(until) &&
        botAI->DoSpecificAction("offensive potion", Event(), true))
    {
        record->stepsDone |= POTION_DONE;
        return true;
    }

    if (record->stepsDone & LONG_CAST_DONE || !WindowOf(Step::LongCast, cast.castMs).Holds(until) ||
        !botAI->CanCastSpell(cast.spellId, cast.boss) || !botAI->CastSpell(cast.spellId, cast.boss))
        return false;

    record->stepsDone |= LONG_CAST_DONE;
    record->longCast = cast.spellId;
    record->launchMs = state->memoMs + cast.castMs;
    return true;
}

bool RaidPrePullRunTrigger::IsActive()
{
    RaidPrePullState* state = FindRaidPrePull(bot);
    RaidPrePullBot const* record = RecordOf(bot, state);
    if (!record || (!record->job.takesBoss && !record->job.runsAlong))
        return false;

    Unit* boss = botAI->GetUnit(record->job.boss);
    if (!boss)
        return false;

    if (state->phase == RaidPrePullPhase::Engaged)
        return HoldsBossFirst(*state, *record) && boss->IsAlive() && !bot->IsWithinMeleeRange(boss);

    float const arriveYd =
        record->job.waitsAtBoss
            ? boss->GetCombatReach() + RUN_STOP_DISTANCE
            : BOSS_AGGRO_RANGE + record->job.noticedAheadYd + (record->job.takesBoss ? 0.0f : RUN_ALONG_BEHIND);
    int32 const leadMs =
        record->job.leavesAtZero || record->job.pullsFromPlace
            ? 0
            : DepartMs(bot->GetExactDist2d(record->job.bossAtZero.value_or(boss->GetPosition())), arriveYd,
                       bot->GetSpeed(MOVE_RUN));
    return state->UntilZeroMs() <= leadMs;
}

bool RaidPrePullRunAction::Execute(Event /*event*/)
{
    RaidPrePullState* state = FindRaidPrePull(bot);
    RaidPrePullBot* record = RecordOf(bot, state);
    Unit* boss = record ? botAI->GetUnit(record->job.boss) : nullptr;
    if (!boss)
        return false;

    if (state->UntilZeroMs() <= 0)
    {
        if (!bot->IsValidAttackTarget(boss))
            return false;

        if (record->job.takesBoss)
            Taunt(botAI, *record);

        Attack(boss);
    }

    if (record->job.pullsFromPlace && record->taunted)
        return true;

    record->running = true;
    float const stopYd = state->phase == RaidPrePullPhase::Engaged ? 0.0f : RUN_STOP_DISTANCE;
    if (bot->GetExactDist2d(boss) > boss->GetCombatReach() + stopYd)
        MoveTo(boss, stopYd, MovementPriority::MOVEMENT_COMBAT);

    return true;
}

bool RaidPrePullRestTrigger::IsActive() { return IsRaidPrePullRestDue(botAI); }

float RaidPrePullGuardMultiplier::GetValue(Action* action)
{
    static std::unordered_set<std::string> const rest = {"eat", "drink"};
    static std::unordered_set<std::string> const everyone = {"mount", "check mount state", "ritual of souls",
                                                             "join ritual of souls", "use soulwell"};

    Guard const guard = _guards.Get(action,
                                    [this, action]
                                    {
                                        std::string const name = action->getName();
                                        return rest.count(name)         ? Guard::Rest
                                               : everyone.count(name)   ? Guard::Everyone
                                               : name == "battle shout" ? Guard::Tanks
                                               : name == "caster form"  ? Guard::Form
                                               : ClassifyAction(bot, action) & RaidEncounterRules::Family::AnyMovement
                                                   ? Guard::Walk
                                                   : Guard::None;
                                    });
    if (guard == Guard::None || ((guard == Guard::Tanks || guard == Guard::Walk) && !PlayerbotAI::IsTank(bot)))
        return 1.0f;

    RaidPrePullState* state = FindRaidPrePull(bot);
    RaidPrePullBot const* record = RecordOf(bot, state);
    if (!record)
        return 1.0f;

    if (guard == Guard::Walk)
        return HoldsBossFirst(*state, *record) && action->getName() == record->job.tankWalkHeld ? 0.0f : 1.0f;

    if (state->phase != RaidPrePullPhase::Counting)
        return 1.0f;

    bool const resting = state->UntilZeroMs() > REST_ENDS_MS;
    bool const mayRest = guard == Guard::Rest && resting;
    bool const mayLeaveForm =
        guard == Guard::Form && (PlayerbotAI::IsHeal(bot) || (resting && PlayerbotAI::IsDps(bot)));
    return mayRest || mayLeaveForm ? 1.0f : 0.0f;
}

bool RaidWaitingWalkTrigger::IsActive()
{
    TickRaidWaiting(botAI);
    return GetRaidWaitingWalk(botAI).has_value();
}

RaidWaitingWalkAction::RaidWaitingWalkAction(PlayerbotAI* botAI)
    : RaidWalkAction(
          botAI, Name,
          [botAI](RaidRows::RaidWalkAction& walk, Player* /*bot*/)
          {
              std::optional<Position> const leg = GetRaidWaitingWalk(botAI);
              if (!leg)
                  return false;

              walk.ReleaseStalledWalk(WALK_STALL_MS);
              return walk.WalkTo(*leg, MovementPriority::MOVEMENT_NORMAL);
          },
          false)
{
}

float RaidWaitingHoldMultiplier::GetValue(Action* action)
{
    namespace Family = RaidEncounterRules::Family;
    static std::unordered_set<std::string> const everyone = {"return to stay position", "return", "ritual of souls",
                                                             "join ritual of souls", "use soulwell", "loot",
                                                             "move to loot"};
    static std::unordered_set<std::string> const walking = {"eat", "drink"};
    constexpr RaidEncounterRules::FamilyMask HELD = Family::Follow | Family::CombatFormationMove | Family::SetBehind |
                                                    Family::TankFace | Family::RearFlank | Family::MoveRandom |
                                                    Family::TankAssist | Family::DpsAssist;

    Hold const hold = _holds.Get(action,
                                 [this, action]
                                 {
                                     std::string const name = action->getName();
                                     return walking.count(name)     ? Hold::Walking
                                            : name == "caster form" ? Hold::Tanks
                                            : everyone.count(name) || ClassifyAction(bot, action) & HELD
                                                ? Hold::Everyone
                                                : Hold::None;
                                 });
    if (hold == Hold::None || (hold == Hold::Tanks && !PlayerbotAI::IsTank(bot)))
        return 1.0f;

    return (hold == Hold::Walking ? IsRaidWaitingWalking(botAI) : IsRaidWaitingHeld(botAI)) ? 0.0f : 1.0f;
}

void RaidPrePullStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // keep the step node first, its trigger moves the clock the other ones read
    triggers.push_back(new TriggerNode("raid prepull step", {NextAction("raid prepull step", ACTION_RAID + 6)}));
    triggers.push_back(new TriggerNode("raid prepull run", {NextAction("raid prepull run", ACTION_RAID + 5.5f)}));
    triggers.push_back(new TriggerNode("raid waiting walk", {NextAction("raid waiting walk", ACTION_RAID + 0.5f)}));
    triggers.push_back(new TriggerNode("raid prepull rest", {NextAction("drink", 4.4f), NextAction("eat", 4.3f)}));
}

void RaidPrePullStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RaidPrePullGuardMultiplier(botAI));
    multipliers.push_back(new RaidWaitingHoldMultiplier(botAI));
}
