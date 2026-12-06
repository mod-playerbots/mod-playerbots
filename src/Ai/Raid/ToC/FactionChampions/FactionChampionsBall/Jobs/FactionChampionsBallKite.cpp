/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallKite.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include <vector>

#include "EncounterHelpers.h"
#include "FactionChampionsBallCommon.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsDefenceFocus.h"
#include "FactionChampionsDefenceHazards.h"
#include "FactionChampionsIce.h"
#include "FactionChampionsTargets.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float STEP_OFF_DIST = 10.0f;
constexpr uint32 STEP_OFF_MS = 2500;
constexpr uint32 STEP_OFF_REST_MS = 3000;

constexpr uint32 NITRO_FOCUS = 3;
constexpr float NITRO_MIN_HEALTH_PCT = 30.0f;
constexpr float NITRO_STEP_BACK = 5.0f;
constexpr float NITRO_MIN_RUN = 15.0f;
constexpr std::array<float, 9> RUN_TURNS = {0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 120.0f, -120.0f};
constexpr float RUN_ARRIVE = 2.0f;
constexpr float NEXT_FOCUS_RADIUS = 30.0f;

constexpr OpenerSpell SPRINT{{11305, 8696, 2983, 0, 0, 0}};
constexpr OpenerSpell DASH{{33357, 9821, 1850, 0, 0, 0}};

constexpr uint32 NITRO_MELEE_FOCUS = 2;

constexpr float KITE_CLEAR = 30.0f;
constexpr std::array<float, 2> KITE_STEPS = {15.0f, 7.5f};
constexpr uint32 KITE_STEP_MS = 2500;
constexpr float KITE_HEALER_GAP = 10.0f;
constexpr float KITE_HOLD = 45.0f;
constexpr float KITE_CRAWL_RATE = 0.6f;
constexpr float KITE_CRAWL_MARGIN = 2.25f;
constexpr float KITE_CRAWL_REACH_RET = 17.0f;
constexpr float KITE_HEAL_REACH = 30.0f;
constexpr float KITE_CLOSING_COS = 0.1f;
constexpr uint32 CAST_BREAK_HOLD_MS = 1000;

std::vector<Player*> HealersOnMap(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<ObjectGuid>> memo;
    std::vector<ObjectGuid> const& guids = memo.Get(bot, [bot](std::vector<ObjectGuid>& healers)
    {
        for (Player* member : GroupOnMap(bot))
            if (PlayerbotAI::IsHeal(member))
                healers.push_back(member->GetGUID());
    });

    std::vector<Player*> healers;
    for (ObjectGuid const& guid : guids)
        if (Player* healer = ObjectAccessor::GetPlayer(*bot, guid))
            healers.push_back(healer);

    return healers;
}

std::vector<Unit*> MeleeOn(PlayerbotAI* botAI, Player* bot, float radius)
{
    std::vector<Unit*> on;
    for (Unit* champion : FactionChampionsInCombat(botAI))
        if (FactionChampionsKitesFrom(bot, champion) && bot->GetExactDist2d(champion) <= radius)
            on.push_back(champion);

    return on;
}

bool Unhindered(Unit* champion)
{
    return !champion->HasUnitState(UNIT_STATE_LOST_CONTROL) && !champion->HasAuraType(SPELL_AURA_MOD_ROOT) &&
           !champion->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED);
}

bool InContact(Unit* champion, Player* bot)
{
    return Unhindered(champion) && bot->GetExactDist2d(champion) <= FactionChampionsSwingReach(champion, bot);
}

bool Crawling(Unit* champion)
{
    return champion->HasUnitState(UNIT_STATE_LOST_CONTROL) || champion->HasAuraType(SPELL_AURA_MOD_ROOT) ||
           champion->GetSpeedRate(MOVE_RUN) <= KITE_CRAWL_RATE;
}

float CrawlReach(Unit* champion, Player* bot)
{
    uint32 const entry = champion->GetEntry();
    bool const ret = entry == static_cast<uint32>(ToCFactionChampions::NPC_ALLIANCE_PALADIN_RETRIBUTION) ||
                     entry == static_cast<uint32>(ToCFactionChampions::NPC_HORDE_PALADIN_RETRIBUTION);
    float const reach = FactionChampionsStrikeReach(champion, bot) + KITE_CRAWL_MARGIN;
    return ret ? std::max(reach, KITE_CRAWL_REACH_RET) : reach;
}

std::vector<Unit*> KiteChasers(PlayerbotAI* botAI, Player* bot)
{
    std::vector<Unit*> chasers = MeleeOn(botAI, bot, KITE_CLEAR);
    chasers.erase(std::remove_if(chasers.begin(), chasers.end(), [bot](Unit* chaser)
                                 { return Crawling(chaser) && bot->GetExactDist2d(chaser) > CrawlReach(chaser, bot); }),
                  chasers.end());
    return chasers;
}

bool OnRun(Player* bot)
{
    BallMine const* mine = BallMineOf(bot);
    return mine && mine->run;
}

bool KiteFree(PlayerbotAI* botAI, Player* bot)
{
    return !bot->HasUnitState(UNIT_STATE_LOST_CONTROL) && !bot->HasAuraType(SPELL_AURA_MOD_ROOT) && !OnRun(bot) &&
           !FactionChampionsHasCcDuty(botAI, bot->GetGUID());
}

bool NearHealer(Player* bot, std::vector<Player*> const& members, Position const& spot)
{
    return std::any_of(members.begin(), members.end(),
                       [bot, &spot](Player* member)
                       {
                           return member != bot && PlayerbotAI::IsHeal(member) &&
                                  member->GetExactDist2d(&spot) < KITE_HEALER_GAP;
                       });
}

float HealerGap(Player* bot, std::vector<Player*> const& members, Position const& spot)
{
    float nearest = std::numeric_limits<float>::max();
    for (Player* member : members)
        if (member != bot && member->IsAlive() && PlayerbotAI::IsHeal(member))
            nearest = std::min(nearest, member->GetExactDist2d(&spot));

    return nearest;
}

bool Healed(float gap, float nowGap)
{
    return gap <= KITE_HEAL_REACH || gap < nowGap || nowGap == std::numeric_limits<float>::max();
}

bool TowardChaser(Player* bot, Vec dir, std::vector<Unit*> const& chasers)
{
    return std::any_of(chasers.begin(), chasers.end(),
                       [bot, dir](Unit* chaser)
                       {
                           Vec const to = Unit2(chaser->GetPositionX() - bot->GetPositionX(),
                                                chaser->GetPositionY() - bot->GetPositionY());
                           return dir.x * to.x + dir.y * to.y > KITE_CLOSING_COS;
                       });
}

bool KiteHop(PlayerbotAI* botAI, Player* bot, std::vector<Unit*> const& chasers, Position& hop, bool& shortHop)
{
    float sumX = 0.0f;
    float sumY = 0.0f;
    for (Unit* chaser : chasers)
    {
        sumX += chaser->GetPositionX();
        sumY += chaser->GetPositionY();
    }

    std::vector<Player*> const healers = HealersOnMap(bot);
    std::vector<EncounterHelpers::HazardCircle> const hazards = FactionChampionsAoeClearances(botAI);
    Vec const away = Unit2(bot->GetPositionX() - sumX / chasers.size(), bot->GetPositionY() - sumY / chasers.size());
    float const nowGap = HealerGap(bot, healers, bot->GetPosition());
    auto const bestHop = [&](float step, bool closing)
    {
        bool found = false;
        bool bestHealed = false;
        float bestClear = 0.0f;
        float bestGap = 0.0f;
        for (float turn : RUN_TURNS)
        {
            Vec const dir = Rotate(away, turn);
            if (!closing && TowardChaser(bot, dir, chasers))
                continue;

            Position const target = Along(bot->GetPosition(), dir, step);
            if (!Clear(target, hazards) || NearHealer(bot, healers, target))
                continue;

            float const gap = HealerGap(bot, healers, target);
            bool const healed = Healed(gap, nowGap);
            float const clear = MeleeClearance(botAI, target);
            bool const better = !found || (healed && !bestHealed) ||
                                (healed == bestHealed && (healed ? clear > bestClear : gap < bestGap));
            if (better)
            {
                found = true;
                bestHealed = healed;
                bestClear = clear;
                bestGap = gap;
                hop = target;
            }
        }

        return found && (closing || bestHealed);
    };

    for (bool const closing : {false, true})
    {
        for (float step : KITE_STEPS)
        {
            if (bestHop(step, closing))
            {
                shortHop = step != KITE_STEPS.front();
                return true;
            }
        }
    }

    return false;
}
}

void BreakChasedCasts(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members, uint32 now)
{
    for (Player* member : members)
    {
        Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !member->IsMovementPreventedByCasting())
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI)
            continue;

        auto const asked = state.castBreaks.find(member->GetGUID());
        if (asked != state.castBreaks.end() && getMSTimeDiff(asked->second, now) < CAST_BREAK_HOLD_MS)
            continue;

        float const leftSec = static_cast<float>(std::max(cast->GetCastTimeRemaining(), 0)) / 1000.0f;
        std::vector<Unit*> const chasers = KiteChasers(botAI, member);
        bool const caught = std::any_of(chasers.begin(), chasers.end(), [member, leftSec](Unit* chaser)
                                        {
                                            return member->GetExactDist2d(chaser) -
                                                       FactionChampionsStrikeReach(chaser, member) <=
                                                   chaser->GetSpeed(MOVE_RUN) * leftSec;
                                        });
        Position hop;
        bool shortHop = false;
        if (!caught || !KiteFree(botAI, member) || !KiteHop(memberAI, member, chasers, hop, shortHop))
            continue;

        state.castBreaks[member->GetGUID()] = now;
        memberAI->RequestSpellInterrupt();
    }
}

bool FactionChampionsStaysPut(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && BallOf(botAI) && !PlayerbotAI::IsTank(bot) &&
           (PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsRanged(bot));
}

bool FactionChampionsKitesFrom(Player* member, Unit* champion)
{
    if (!member || !champion || !member->IsAlive() || !IsFactionChampionMelee(champion->GetEntry()) ||
        champion->GetVictim() != member)
        return false;

    return !PlayerbotAI::IsTank(member) || FactionChampionsIceDutyOf(member) == champion->GetGUID();
}

bool FactionChampionsStepOff(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    BallMine* mine = BallOf(botAI) ? BallMineFor(bot) : nullptr;
    if (!mine)
        return false;

    uint32 const now = getMSTime();
    if (mine->step)
    {
        if (getMSTimeDiff(mine->step->sinceMs, now) < STEP_OFF_MS && bot->GetExactDist2d(&mine->step->spot) > RUN_ARRIVE)
        {
            spot = mine->step->spot;
            return true;
        }

        mine->step.reset();
        mine->stepEndMs = now;
    }

    if (!PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsTank(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->HasAuraType(SPELL_AURA_MOD_ROOT) || bot->IsNonMeleeSpellCast(false) || mine->run || mine->kite ||
        (mine->stepEndMs && getMSTimeDiff(*mine->stepEndMs, now) < STEP_OFF_REST_MS))
        return false;

    uint32 nearby = 0;
    float sumX = 0.0f;
    float sumY = 0.0f;
    for (Unit* champion : FactionChampionsInCombat(botAI))
    {
        if (!IsFactionChampionMelee(champion->GetEntry()) || champion->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
            bot->GetExactDist2d(champion) > FactionChampionsSwingReach(champion, bot))
            continue;

        ++nearby;
        sumX += champion->GetPositionX();
        sumY += champion->GetPositionY();
    }

    if (!nearby)
        return false;

    std::vector<EncounterHelpers::HazardCircle> const hazards = FactionChampionsAoeClearances(botAI);
    Vec const away = Unit2(bot->GetPositionX() - sumX / nearby, bot->GetPositionY() - sumY / nearby);
    for (float turn : {0.0f, 45.0f, -45.0f, 90.0f, -90.0f})
    {
        Position const target = Along(bot->GetPosition(), Rotate(away, turn), STEP_OFF_DIST);
        if (!Clear(target, hazards))
            continue;

        mine->step = Run{now, target};
        spot = target;
        return true;
    }

    return false;
}

bool FactionChampionsChased(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    BallMine* mine = BallOf(botAI) ? BallMineFor(bot) : nullptr;
    if (!mine)
        return false;

    uint32 const now = getMSTime();
    if (mine->run)
    {
        if (getMSTimeDiff(mine->run->sinceMs, now) < EncounterHelpers::NITRO_BOOSTS_DURATION_MS &&
            bot->GetExactDist2d(&mine->run->spot) > RUN_ARRIVE)
        {
            spot = mine->run->spot;
            return true;
        }

        mine->run.reset();
    }

    if (PlayerbotAI::IsTank(bot) || bot->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
        bot->HasAuraType(SPELL_AURA_MOD_ROOT) || FactionChampionsHasCcDuty(botAI, bot->GetGUID()) ||
        bot->GetHealthPct() < NITRO_MIN_HEALTH_PCT || !EncounterHelpers::NitroBoostsReady(bot))
        return false;

    uint32 on = 0;
    uint32 meleeOn = 0;
    uint32 contact = 0;
    std::array<float, 2> onSum = {0.0f, 0.0f};
    std::array<float, 2> meleeSum = {0.0f, 0.0f};
    std::array<float, 2> nearSum = {0.0f, 0.0f};
    uint32 nearby = 0;
    for (Unit* champion : FactionChampionsInCombat(botAI))
    {
        if (champion->HasUnitState(UNIT_STATE_LOST_CONTROL))
            continue;

        if (champion->GetVictim() == bot)
        {
            ++on;
            onSum[0] += champion->GetPositionX();
            onSum[1] += champion->GetPositionY();
            if (IsFactionChampionMelee(champion->GetEntry()))
            {
                ++meleeOn;
                meleeSum[0] += champion->GetPositionX();
                meleeSum[1] += champion->GetPositionY();
                if (InContact(champion, bot))
                    ++contact;
            }
        }

        if (bot->GetExactDist2d(champion) <= NEXT_FOCUS_RADIUS)
        {
            ++nearby;
            nearSum[0] += champion->GetPositionX();
            nearSum[1] += champion->GetPositionY();
        }
    }

    bool const next = FactionChampionsNextFocus(botAI) == bot->GetGUID();
    bool const melee = meleeOn >= NITRO_MELEE_FOCUS;
    if (on < NITRO_FOCUS && !melee && !next && !contact)
        return false;

    uint32 const from = meleeOn ? meleeOn : (on ? on : nearby);
    std::array<float, 2> const& sum = meleeOn ? meleeSum : (on ? onSum : nearSum);
    if (!from)
        return false;

    Vec const away = Unit2(bot->GetPositionX() - sum[0] / from, bot->GetPositionY() - sum[1] / from);
    float const reach = bot->GetSpeed(MOVE_RUN) * EncounterHelpers::NITRO_BOOSTS_SPEED_FACTOR *
                        EncounterHelpers::NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    std::vector<EncounterHelpers::HazardCircle> const hazards = FactionChampionsAoeClearances(botAI);
    std::vector<Player*> const healers = HealersOnMap(bot);
    std::vector<Player*> const members = PlayerbotAI::IsHeal(bot) ? std::vector<Player*>() : healers;
    float const nowGap = HealerGap(bot, healers, bot->GetPosition());
    bool found = false;
    float bestClear = 0.0f;
    float bestRun = 0.0f;
    Position best;
    for (float turn : RUN_TURNS)
    {
        Vec const dir = Rotate(away, turn);
        for (float run = reach; run >= NITRO_MIN_RUN; run -= NITRO_STEP_BACK)
        {
            Position const target = Along(bot->GetPosition(), dir, run);
            if (!Clear(target, hazards) || NearHealer(bot, members, target) ||
                !Healed(HealerGap(bot, healers, target), nowGap))
                continue;

            float const clear = MeleeClearance(botAI, target);
            if (!found || clear > bestClear || (clear == bestClear && run > bestRun))
            {
                found = true;
                bestClear = clear;
                bestRun = run;
                best = target;
            }

            break;
        }
    }

    if (!found)
        return false;

    mine->run = Run{now, best};
    spot = best;
    return true;
}

bool FactionChampionsKite(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    BallMine* mine = BallOf(botAI) ? BallMineFor(bot) : nullptr;
    if (!mine)
        return false;

    std::vector<Unit*> const chasers = KiteChasers(botAI, bot);
    if (chasers.empty() || !KiteFree(botAI, bot))
    {
        mine->kite.reset();
        return false;
    }

    uint32 const now = getMSTime();
    if (mine->kite)
    {
        if (getMSTimeDiff(mine->kite->sinceMs, now) < KITE_STEP_MS &&
            bot->GetExactDist2d(&mine->kite->spot) > RUN_ARRIVE)
        {
            spot = mine->kite->spot;
            return true;
        }

        mine->kite.reset();
    }

    Position best;
    bool shortHop = false;
    if (!KiteHop(botAI, bot, chasers, best, shortHop))
        return false;

    float nearest = std::numeric_limits<float>::max();
    for (Unit* chaser : chasers)
        nearest = std::min(nearest, bot->GetExactDist2d(chaser));

    mine->kite = Run{now, best};
    spot = best;
    return true;
}

bool FactionChampionsKiteHold(PlayerbotAI* botAI)
{
    return BallOf(botAI) && !MeleeOn(botAI, botAI->GetBot(), KITE_HOLD).empty();
}

uint32 FactionChampionsSpeedBoost(PlayerbotAI* botAI)
{
    if (!BallOf(botAI))
        return 0;

    Player* bot = botAI->GetBot();
    uint32 rank = 0;
    if (bot->getClass() == CLASS_ROGUE)
        rank = KnownOpenerRank(bot, SPRINT);
    else if (bot->getClass() == CLASS_DRUID && bot->GetShapeshiftForm() == FORM_CAT)
        rank = KnownOpenerRank(bot, DASH);

    SpellInfo const* info = rank ? ReadyInstant(bot, rank) : nullptr;
    if (!info ||
        bot->GetMaxPositiveAuraModifier(SPELL_AURA_MOD_INCREASE_SPEED) >= info->Effects[EFFECT_0].CalcValue(bot) ||
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->HasAuraType(SPELL_AURA_MOD_ROOT) ||
        OnRun(bot) || FactionChampionsHasCcDuty(botAI, bot->GetGUID()))
        return 0;

    std::vector<Unit*> const chasers = MeleeOn(botAI, bot, KITE_CLEAR);
    return std::any_of(chasers.begin(), chasers.end(), [bot](Unit* chaser) { return InContact(chaser, bot); })
               ? rank
               : 0;
}
}
