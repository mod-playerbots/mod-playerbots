/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleTargets.h"
#include "AttackersValue.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "UldEncounterGate.h"
#include <algorithm>
#include <tuple>

using namespace EncounterHelpers;

namespace UldRazorscale
{
namespace
{
constexpr uint32 ADD_KILL_ORDER[] = {UNIT_DARK_RUNE_SENTINEL, UNIT_DARK_RUNE_WATCHER, UNIT_DARK_RUNE_GUARDIAN};

auto AddRank(Unit* add) { return std::ranges::find(ADD_KILL_ORDER, add->GetEntry()) - ADD_KILL_ORDER; }

Unit* PickAdd(Player* bot)
{
    return Lowest(
        CreaturesNear(bot),
        [bot](Creature* add)
        { return AddRank(add) < std::ssize(ADD_KILL_ORDER) && AttackersValue::IsPossibleTarget(add, bot); },
        [](Creature* add)
        {
            bool const isSentinel = add->GetEntry() == UNIT_DARK_RUNE_SENTINEL;
            return std::make_tuple(AddRank(add), isSentinel ? add->GetHealth() : 0, add->GetGUID());
        });
}

Unit* AddToKill(Player* bot)
{
    return Once(ViewOf(bot).add, [bot] { return PickAdd(bot); });
}

Unit* PickTarget(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    Unit* target = boss && IsAirborne(boss) ? AddToKill(bot) : boss;
    if (!target || !AttackersValue::IsValidTarget(target, bot))
        return nullptr;

    Player* victim = HeldBy(target);
    bool const loose = victim && !PlayerbotAI::IsTank(victim);
    return loose || !PlayerbotAI::IsTank(bot) ? target : nullptr;
}
}

void AppendRazorscaleTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions)
{
    Unit* boss = BossStateGateLive(botAI, ULD_BOSS_RAZORSCALE) ? ViewOf(botAI->GetBot()).boss : nullptr;
    if (boss && IsAirborne(boss))
        exclusions.insert(boss->GetGUID());
}

Unit* TargetToKill(Player* bot)
{
    return Once(ViewOf(bot).target, [bot] { return PickTarget(bot); });
}

bool HasTargetToKill(Player* bot) { return TargetToKill(bot) != nullptr; }

bool HasPetToSend(Player* bot) { return ViewOf(bot).boss && bot->GetGuardianPet(); }

bool SendPet(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!boss)
        return false;

    if (Unit* target = IsAirborne(boss) ? AddToKill(bot) : boss)
        CommandPetAttack(AiOf(bot), target);
    else
        StopPet(AiOf(bot));

    return false;
}
}
