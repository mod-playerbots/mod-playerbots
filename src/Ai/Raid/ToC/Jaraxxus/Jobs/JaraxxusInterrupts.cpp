/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusInterrupts.h"

#include <algorithm>

#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
constexpr float JARAXXUS_MELEE_INTERRUPT_RANGE = 5.0f;

bool InInterruptRange(Player* bot, Unit* boss, SpellInfo const* spellInfo)
{
    float const maxRange = bot->GetSpellMaxRangeForTarget(boss, spellInfo);
    if (maxRange <= JARAXXUS_MELEE_INTERRUPT_RANGE)
        return bot->IsWithinMeleeRange(boss);

    return bot->IsWithinCombatRange(boss, maxRange);
}

bool CanPayFor(Player* bot, SpellInfo const* spellInfo)
{
    if (spellInfo->PowerType >= static_cast<uint32>(MAX_POWERS))
        return true;

    return static_cast<int32>(bot->GetPower(Powers(spellInfo->PowerType))) >=
           spellInfo->CalcPowerCost(bot, spellInfo->GetSchoolMask());
}
}

bool JaraxxusIsFelFireballCasting(Unit* boss)
{
    Spell* spell = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return spell && spell->GetSpellInfo() &&
           spell->GetSpellInfo()->Id == sSpellMgr->GetSpellIdForDifficulty(SPELL_FEL_FIREBALL, boss);
}

char const* JaraxxusReadyInterrupt(Player* bot, Unit* boss)
{
    if (!bot || !boss)
        return nullptr;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || bot->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    static char const* const interrupts[] = {"kick",         "pummel",       "shield bash",
                                             "mind freeze",  "counterspell", "wind shear"};

    for (char const* interrupt : interrupts)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", interrupt)->Get();
        SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!spellInfo || !CanPayFor(bot, spellInfo) || !InInterruptRange(bot, boss, spellInfo))
            continue;

        if (botAI->CanCastSpell(spellId, boss))
            return interrupt;
    }

    return nullptr;
}

bool JaraxxusIsFelFireballInterrupter(Player* bot, Unit* boss)
{
    if (!StateOf(bot) || !boss)
        return false;

    bool interrupter = JaraxxusIsFelFireballCasting(boss) && JaraxxusReadyInterrupt(bot, boss);
    if (interrupter)
    {
        thread_local ToCGroupMemo<ObjectGuid> fireballInterrupter;
        ObjectGuid const first = fireballInterrupter.Get(
            bot,
            [bot, boss](ObjectGuid& lowest)
            {
                std::vector<Player*> members = AliveMembersOnMap(bot);
                std::sort(members.begin(), members.end(),
                          [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
                for (Player* member : members)
                {
                    if (JaraxxusReadyInterrupt(member, boss))
                    {
                        lowest = member->GetGUID();
                        break;
                    }
                }
            },
            boss->GetGUID());
        interrupter = first.IsEmpty() || !(first < bot->GetGUID());
    }

    return interrupter;
}
}
