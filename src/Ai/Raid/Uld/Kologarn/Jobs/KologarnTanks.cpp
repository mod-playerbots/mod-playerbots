/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnTanks.h"

#include "AiObjectContext.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Unit.h"

namespace UldKologarn
{
uint8 GetKologarnCrunchArmorStacks(Unit const* unit)
{
    if (!unit)
        return 0;

    Aura* aura = unit->GetAura(SPELL_CRUNCH_ARMOR);
    if (!aura)
        aura = unit->GetAura(SPELL_CRUNCH_ARMOR_ALT);

    return aura ? aura->GetStackAmount() : 0;
}

Unit* GetKologarnOffTankTarget(PlayerbotAI* botAI, Player* bot)
{
    Unit* kologarn = GetKologarn(botAI);
    if (!kologarn || !bot)
        return nullptr;

    Unit* rightArm = GetKologarnRightArm(botAI);
    if (rightArm && bot->GetExactDist2d(kologarn) <= ULDUAR_KOLOGARN_TAUNT_RANGE)
        return rightArm;

    return kologarn;
}

bool IsKologarnBodyTankDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!KologarnEncounterActive(botAI))
        return false;

    Unit* kologarn = GetKologarn(botAI);
    if (!kologarn)
        return false;

    if (!IsKologarnBodyTank(botAI, bot))
        return false;

    return AI_VALUE(Unit*, "current target") != kologarn || !bot->IsWithinMeleeRange(kologarn);
}

bool IsKologarnOffTankDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!KologarnEncounterActive(botAI) || !IsKologarnOffTank(botAI, bot))
        return false;

    if (KologarnHasRubble(botAI))
        return false;

    Unit* target = GetKologarnOffTankTarget(botAI, bot);
    return target && AI_VALUE(Unit*, "current target") != target;
}

bool IsKologarnSmashSwapDue(PlayerbotAI* botAI, Player* bot)
{
    if (!KologarnEncounterActive(botAI))
        return false;

    Unit* kologarn = GetKologarn(botAI);
    if (!kologarn)
        return false;

    bool const isMainTank = PlayerbotAI::IsMainTank(bot);
    if (!isMainTank && !PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        return false;

    Unit* activeTank = kologarn->GetVictim();
    if (!activeTank || activeTank == bot)
        return false;

    Player* activeTankPlayer = activeTank->ToPlayer();
    if (!activeTankPlayer)
        return false;

    bool const partnerIsSwapTank = isMainTank ? PlayerbotAI::IsAssistTankOfIndex(activeTankPlayer, 0)
                                              : PlayerbotAI::IsMainTank(activeTankPlayer);
    if (!partnerIsSwapTank)
        return false;

    if (GetKologarnCrunchArmorStacks(activeTank) < ULDUAR_KOLOGARN_CRUNCH_ARMOR_SWAP_STACKS)
        return false;

    return GetKologarnCrunchArmorStacks(bot) < GetKologarnCrunchArmorStacks(activeTank);
}

bool IsKologarnBodyUncoveredDue(PlayerbotAI* botAI, Player* bot)
{
    if (!KologarnEncounterActive(botAI))
        return false;

    Unit* kologarn = GetKologarn(botAI);
    if (!kologarn || !bot->IsAlive())
        return false;

    Unit* victim = kologarn->GetVictim();
    if (victim && victim->IsAlive() && victim->IsWithinMeleeRange(kologarn))
        return false;

    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsMelee(bot))
        return false;

    if (bot->IsWithinMeleeRange(kologarn))
        return false;

    bool const botIsTank = PlayerbotAI::IsTank(bot);
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    float const myDistance = bot->GetExactDist2d(kologarn);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive())
            continue;

        bool const memberIsTank = PlayerbotAI::IsTank(member);
        if (!memberIsTank && !PlayerbotAI::IsMelee(member))
            continue;

        if (memberIsTank && !botIsTank)
            return false;

        if (memberIsTank == botIsTank && member->GetExactDist2d(kologarn) < myDistance)
            return false;
    }

    return true;
}
}
