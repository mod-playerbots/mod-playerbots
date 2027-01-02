/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidRedirectThreat.h"

#include "EncounterHelpers.h"
#include "Group.h"
#include "Playerbots.h"

bool RaidRedirectThreatAction::isUseful()
{
    return bot->getClass() == CLASS_HUNTER || bot->getClass() == CLASS_ROGUE;
}

bool RaidRedirectThreatAction::Execute(Event /*event*/)
{
    Player* tank = GetRedirectTank();
    if (!tank || tank == bot)
        return false;

    // Tricks covers everything the rogue does for 6 s, so there is no dump shot
    if (bot->getClass() == CLASS_ROGUE)
        return botAI->CanCastSpell("tricks of the trade", tank) && botAI->CastSpell("tricks of the trade", tank);

    if (botAI->CanCastSpell("misdirection", tank))
        return botAI->CastSpell("misdirection", tank);

    // The first attack starts the 4 s that move threat, so it goes on the dump target too
    Unit* dumpTarget = GetThreatDumpTarget();
    if (dumpTarget && EncounterHelpers::IsMisdirectionActive(bot) && botAI->CanCastSpell("steady shot", dumpTarget))
        return botAI->CastSpell("steady shot", dumpTarget);

    return false;
}

Player* RaidRedirectThreatAction::GetTankHolding(Unit* target)
{
    if (!target)
        return nullptr;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Unit* victim = target->GetVictim();
    if (!victim)
        return nullptr;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member == bot)
            continue;

        if (PlayerbotAI::IsTank(member) && member == victim)
            return member;
    }
    return nullptr;
}
