/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PriestActions.h"
#include "Event.h"
#include "Playerbots.h"

bool CastRemoveShadowformAction::Execute(Event /*event*/)
{
    botAI->RemoveAura("shadowform");
    return true;
}

bool CastFadeAction::isUseful()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    return bot->GetGroup() && !(target && target->IsPlayer());  // players have no threat
}

bool CastRemoveShadowformAction::isUseful() { return botAI->HasAura("shadowform", AI_VALUE(Unit*, "self target")); }

Unit* CastPowerWordShieldOnNotFullAction::GetTarget()
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    MinValueCalculator calc(100);
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* player = gref->GetSource();
        if (!player || player->isDead() || player->IsFullHealth())
            continue;

        if (player->GetDistance2d(bot) > sPlayerbotAIConfig.SpellDistance)
            continue;

        if (botAI->HasAnyAuraOf(player, "weakened soul", "power word: shield", nullptr))
            continue;

        calc.probe(player->GetHealthPct(), player);
    }

    return static_cast<Unit*>(calc.param);
}

bool CastPowerWordShieldOnNotFullAction::isUseful() { return GetTarget(); }
