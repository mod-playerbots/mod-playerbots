/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKSENDS_H
#define PLAYERBOTS_TOCANUBARAKSENDS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
enum class AnubarakSendStand : uint8
{
    None,
    Meet,
    Hold,
};

bool AnubarakSendsSide(Player* bot, AnubarakState const& state, uint8 side);
bool AnubarakSent(Player* bot, AnubarakState const& state, Creature* burrower);
bool AnubarakCastsUnder(Player* bot, AnubarakState const& state, Creature* burrower);
bool AnubarakGoingUnder(Player* bot, AnubarakState const& state, Creature* burrower);
bool AnubarakGoingUnderNear(Player* bot, Position const& at, float range);
bool AnubarakSendKept(Player* bot, AnubarakState const& state, Creature* burrower);
Creature* GetAnubarakSendTarget(Player* bot, AnubarakState const& state);
AnubarakSendStand GetAnubarakSendStand(Player* bot, AnubarakState const& state, uint8 side, Position& out);
bool AnubarakLeadsBurrowers(Player* bot);
Position GetAnubarakSideTankWalk(Player* bot, Position const& hold);

void TrackSends(Player* bot, AnubarakState& state, Creature* boss, uint32 now);
}

#endif
