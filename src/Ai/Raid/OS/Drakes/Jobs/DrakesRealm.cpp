/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesRealm.h"

#include "Creature.h"
#include "DrakesState.h"
#include "Player.h"

namespace OsDrakes
{
bool DrakeRealmWorthEntering(Player* bot, SoloDrake drake)
{
    switch (drake)
    {
        case SoloDrake::Shadron:
        {
            Creature* shadron = GetSoloDrake(bot, drake);
            return shadron && shadron->HasAura(SPELL_GIFT_OF_TWILIGHT_SHADOW);
        }
        case SoloDrake::Vesperon:
            return bot->HasAura(SpellId::TwilightTormentVesperon);
        default:
            return false;
    }
}

bool DrakeSquadMember(Player* bot, SoloDrake drake)
{
    DrakesEncounterState const* state = DrakesStateOf(bot, drake);
    if (!state)
        return false;

    switch (drake)
    {
        case SoloDrake::Shadron:
            return state->shadronSquad.count(bot->GetGUID()) != 0;
        case SoloDrake::Vesperon:
            return state->vesperonSquad.count(bot->GetGUID()) != 0;
        default:
            return false;
    }
}

bool DiscipleAlive(Player* bot, SoloDrake drake)
{
    uint32 const disciple = DiscipleEntry(drake);
    return disciple && FindNearDrakeUnit(bot, {disciple}, DRAKE_FIGHT_RADIUS) != nullptr;
}

void ElectDrakeSquad(DrakesEncounterState& state, Player* bot, SoloDrake drake)
{
    if (!bot->GetGroup())
        return;

    for (ObjectGuid const& member : OsPortalSquadOf(bot))
    {
        if (drake == SoloDrake::Shadron)
            state.shadronSquad.insert(member);
        else if (drake == SoloDrake::Vesperon)
            state.vesperonSquad.insert(member);
    }

    if (drake == SoloDrake::Shadron)
        state.shadronSquadElected = true;
    else if (drake == SoloDrake::Vesperon)
        state.vesperonSquadElected = true;
}
}
