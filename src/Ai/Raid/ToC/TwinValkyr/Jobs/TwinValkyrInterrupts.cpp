/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrInterrupts.h"

#include <algorithm>
#include <vector>

#include "Group.h"
#include "Pet.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ToCSharedHelpers.h"
#include "TwinValkyrEssence.h"
#include "TwinValkyrState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr float TWIN_COUNTERSPELL_RANGE = 30.0f;
constexpr float TWIN_WIND_SHEAR_RANGE = 25.0f;
constexpr float TWIN_SPELL_LOCK_RANGE = 30.0f;

bool CanAffordSpell(Player* bot, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info || info->PowerType >= MAX_POWERS)
        return true;

    return info->CalcPowerCost(bot, info->GetSchoolMask()) <= int32(bot->GetPower(Powers(info->PowerType)));
}
}

char const* TwinReadyInterrupt(Player* bot, Unit* twin)
{
    if (!bot || !twin || !bot->IsAlive())
        return nullptr;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI)
        return nullptr;

    auto const ready = [bot, botAI, twin](char const* spell) -> char const*
    {
        uint32 const id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
        bool const ok =
            id && !bot->GetSpellHistory()->HasCooldown(id) && CanAffordSpell(bot, id) && botAI->CanCastSpell(id, twin);
        return ok ? spell : nullptr;
    };

    switch (bot->getClass())
    {
        case CLASS_ROGUE:
            return bot->IsWithinMeleeRange(twin) ? ready("kick") : nullptr;
        case CLASS_WARRIOR:
        {
            if (!bot->IsWithinMeleeRange(twin))
                return nullptr;

            char const* pummel = ready("pummel");
            return pummel ? pummel : ready("shield bash");
        }
        case CLASS_DEATH_KNIGHT:
            return bot->IsWithinMeleeRange(twin) ? ready("mind freeze") : nullptr;
        case CLASS_MAGE:
            return bot->IsWithinCombatRange(twin, TWIN_COUNTERSPELL_RANGE) ? ready("counterspell") : nullptr;
        case CLASS_SHAMAN:
            return bot->IsWithinCombatRange(twin, TWIN_WIND_SHEAR_RANGE) ? ready("wind shear") : nullptr;
        case CLASS_WARLOCK:
        {
            Pet* pet = bot->GetPet();
            if (!pet || !pet->IsAlive() || !bot->IsWithinCombatRange(twin, TWIN_SPELL_LOCK_RANGE))
                return nullptr;

            return ready("spell lock");
        }
        default:
            return nullptr;
    }
}

bool IsTwinPactInterrupter(PlayerbotAI* botAI, Unit* twin)
{
    if (!botAI || !twin)
        return false;

    if (GetTwinCastingPact(botAI) != twin || GetShieldedTwin(botAI))
        return false;

    Player* bot = botAI->GetBot();
    if (!TwinReadyInterrupt(bot, twin))
        return false;

    bool duty = !TwinValkyrMustSwapEssence(botAI, true);
    TwinValkyrState const* state = duty ? StateOf(botAI) : nullptr;
    if (state)
    {
        thread_local ToCGroupMemo<ObjectGuid> pactInterrupter;
        ObjectGuid const first = pactInterrupter.Get(
            bot,
            [bot, twin](ObjectGuid& lowest)
            {
                Group* group = bot->GetGroup();
                if (!group)
                    return;

                std::vector<Player*> members;
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                {
                    Player* member = ref->GetSource();
                    if (member && member->IsAlive() && member->IsInMap(bot))
                        members.push_back(member);
                }

                std::sort(members.begin(), members.end(),
                          [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
                for (Player* member : members)
                {
                    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
                    if (memberAI && TwinReadyInterrupt(member, twin) &&
                        !MustSwap(member, WantedEssence(memberAI), true))
                    {
                        lowest = member->GetGUID();
                        break;
                    }
                }
            },
            twin->GetGUID());
        duty = first.IsEmpty() || !(first < bot->GetGUID());
    }

    return duty;
}
}
