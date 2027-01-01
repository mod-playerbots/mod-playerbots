/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DKValues.h"

#include "Group.h"
#include "Playerbots.h"

namespace
{
constexpr uint32 SPELL_HYSTERIA = 49016;
constexpr uint32 SPELL_DEATH_WISH = 12292;
constexpr uint32 SPELL_AVENGING_WRATH = 31884;
constexpr uint32 SPELL_THE_BEAST_WITHIN = 34471;
constexpr float MIN_HEALTH_PCT = 50.0f;

bool CanReceiveHysteria(Player const* bot, Unit const* target)
{
    if (target != bot && target->GetHealthPct() < MIN_HEALTH_PCT)
        return false;

    return target->IsAlive() && !target->HasAura(SPELL_HYSTERIA) && !target->HasAura(SPELL_DEATH_WISH) &&
           !target->HasAura(SPELL_AVENGING_WRATH) && !target->HasAura(SPELL_THE_BEAST_WITHIN);
}
}

uint8 HysteriaTargetGuidValue::PhysicalTier(Player* member)
{
    switch (member->getClass())
    {
        case CLASS_WARRIOR:
        case CLASS_ROGUE:
        case CLASS_DRUID:
        case CLASS_HUNTER:
            return 0;
        default:
            return 1;
    }
}

ObjectGuid HysteriaTargetGuidValue::Calculate()
{
    Group* group = bot->GetGroup();
    if (!group)
        return bot->GetGUID();

    Player* best = nullptr;
    uint8 bestTier = 0;
    float bestAttackPower = 0.0f;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsInWorld() || member->GetMap() != bot->GetMap())
            continue;

        if (!PlayerbotAI::IsDps(member) || PlayerbotAI::IsTank(member) || PlayerbotAI::IsCaster(member))
            continue;

        if (bot->GetDistance(member) > sPlayerbotAIConfig.SpellDistance || !CanReceiveHysteria(bot, member))
            continue;

        uint8 const tier = PhysicalTier(member);
        float const attackPower =
            member->GetTotalAttackPowerValue(member->getClass() == CLASS_HUNTER ? RANGED_ATTACK : BASE_ATTACK);
        if (!best || tier < bestTier || (tier == bestTier && attackPower > bestAttackPower))
        {
            best = member;
            bestTier = tier;
            bestAttackPower = attackPower;
        }
    }

    return best ? best->GetGUID() : ObjectGuid::Empty;
}

Unit* HysteriaTargetValue::Calculate()
{
    Unit* target = botAI->GetUnit(AI_VALUE(ObjectGuid, "hysteria target guid"));
    return target && CanReceiveHysteria(bot, target) ? target : nullptr;
}
