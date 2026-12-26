/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGActions.h"
#include "Playerbots.h"

bool BloodlordMandokirStopCausingThreatAction::Execute(Event /*event*/)
{
    bot->AttackStop();
    bot->CastStop();
    return true;
}

bool BloodlordMandokirStopCausingThreatAction::isUseful()
{
    // False when nothing runs, so the bot can still move. The multiplier blocks new attacks and casts.
    return bot->GetVictim() || bot->IsNonMeleeSpellCast(false);
}
