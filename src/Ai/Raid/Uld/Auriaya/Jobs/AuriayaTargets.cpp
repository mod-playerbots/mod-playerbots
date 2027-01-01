/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaTargets.h"
#include "AuriayaTanks.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "UldScripts.h"
#include <algorithm>
#include <iterator>
#include <utility>

using namespace EncounterHelpers;

namespace UldAuriaya
{
namespace
{
constexpr uint32 KILL_ORDER[] = {NPC_AURIAYA_SANCTUM_SENTRY, NPC_AURIAYA_FERAL_DEFENDER, NPC_AURIAYA};
constexpr int OFF_KILL_ORDER = 3;

int KillRank(Unit* unit)
{
    return unit ? static_cast<int>(std::ranges::find(KILL_ORDER, unit->GetEntry()) - KILL_ORDER) : OFF_KILL_ORDER;
}

bool MayFocus(Player* bot, Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_AURIAYA_FERAL_DEFENDER)
        return unit && unit->IsAlive();

    float const range =
        CurrentTargetOf(bot) == unit ? ULDUAR_AURIAYA_MELEE_DEFENDER_KEEP : ULDUAR_AURIAYA_MELEE_DEFENDER_RANGE;
    return !IsDownOrFeigning(unit) &&
           (!PlayerbotAI::IsMelee(bot) || unit->GetExactDist2d(ViewOf(bot).boss) <= range);
}

bool MayFocusInSight(Player* bot, Unit* unit) { return MayFocus(bot, unit) && bot->IsWithinLOSInMap(unit); }

Unit* OffTankSentry(Player* bot)
{
    Player* offTank = GetGroupAssistTank(bot, 0);
    if (!offTank || !offTank->IsInMap(bot))
        return nullptr;

    Unit* victim = offTank->GetVictim();
    if (victim && victim->IsAlive() && victim->GetEntry() == NPC_AURIAYA_SANCTUM_SENTRY)
        return victim;

    return AiOf(offTank) ? HoldSentryOf(offTank) : nullptr;
}

bool SentriesUnengaged(Player* bot)
{
    return std::ranges::any_of(RoomCreatures(bot, {NPC_AURIAYA_SANCTUM_SENTRY}),
                               [boss = ViewOf(bot).boss](Creature* sentry)
                               {
                                   return !sentry->IsInCombat() &&
                                          boss->IsWithinDist(sentry, ULDUAR_AURIAYA_PACK_RADIUS, false);
                               });
}

char const* ClassCooldown(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return "bladestorm";
        case CLASS_DRUID:
            return "starfall";
        case CLASS_ROGUE:
            return "cold blood";
        case CLASS_HUNTER:
            return "kill command";
        case CLASS_SHAMAN:
            return "feral spirit";
        case CLASS_DEATH_KNIGHT:
            return "empower rune weapon";
        default:
            return nullptr;
    }
}

bool TriggerActive(Player* bot, char const* name)
{
    Trigger* trigger = AiOf(bot)->GetAiObjectContext()->GetTrigger(name);
    return trigger && trigger->IsActive();
}

bool RotationWantsCooldown(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return bot->GetShapeshiftForm() == FORM_MOONKIN && AiOf(bot)->HasStrategy("aoe", BOT_STATE_COMBAT);
        case CLASS_ROGUE:
            return TriggerActive(bot, "envenom");
        case CLASS_DEATH_KNIGHT:
            return TriggerActive(bot, "no rune");
        default:
            return true;
    }
}
}

bool MayOpenFire(Player* bot)
{
    return !PlayerbotAI::IsTank(bot) && Engaged(bot) && (!SentriesUnengaged(bot) || !GetGroupAssistTank(bot, 0));
}

bool AttackFocus(RaidTankAction& act, Player* bot)
{
    if (!MayOpenFire(bot))
        return false;

    std::vector<Creature*> units = InSight(bot, {std::begin(KILL_ORDER), std::end(KILL_ORDER)});
    std::ranges::stable_sort(units, {}, [bot](Creature* unit)
                             { return std::make_pair(KillRank(unit), bot->GetExactDist2d(unit)); });
    auto const first = std::ranges::find_if(units, [bot](Creature* unit) { return MayFocusInSight(bot, unit); });
    Unit* target = first != units.end() ? *first : nullptr;
    int const wanted = KillRank(target);
    Unit* offTankSentry = wanted == 0 ? OffTankSentry(bot) : nullptr;
    if (!MayFocusInSight(bot, offTankSentry))
        offTankSentry = nullptr;

    Unit* current = CurrentTargetOf(bot);
    int const held = MayFocus(bot, current) ? KillRank(current) : OFF_KILL_ORDER;
    if (offTankSentry)
        target = offTankSentry;
    else if (held < wanted ||
             (target && held == wanted &&
              bot->GetExactDist2d(target) + ULDUAR_AURIAYA_TARGET_SWITCH_DISTANCE >= bot->GetExactDist2d(current)))
        target = current;

    if (!target)
        target = AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("dps target")->Get();

    bool const swings = !PlayerbotAI::IsMelee(bot) || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
    return target && (current != target || !swings) && act.Attack(target);
}

char const* SentryCooldown(Player* bot)
{
    char const* name = ClassCooldown(bot);
    if (!name || !bot->IsAlive() || !IsRaidDpsBot(bot))
        return nullptr;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    Unit* sentry = AI_VALUE(Unit*, "current target");
    if (!sentry || sentry->GetEntry() != NPC_AURIAYA_SANCTUM_SENTRY || !sentry->IsAlive() || !sentry->IsInCombat())
        return nullptr;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
    if (!spellId || bot->GetSpellHistory()->HasCooldown(spellId))
        return nullptr;

    bool const inRange = PlayerbotAI::IsRanged(bot)
                             ? bot->IsWithinCombatRange(sentry, AiOf(bot)->GetRange("spell"))
                             : bot->IsWithinMeleeRange(sentry);
    return inRange && MayOpenFire(bot) && RotationWantsCooldown(bot) ? name : nullptr;
}

bool BurstSentry(Player* bot)
{
    char const* cooldown = SentryCooldown(bot);
    return cooldown && AiOf(bot)->DoSpecificAction(cooldown, Event(), true);
}
}
