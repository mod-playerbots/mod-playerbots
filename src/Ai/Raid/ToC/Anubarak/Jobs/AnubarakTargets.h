/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKTARGETS_H
#define PLAYERBOTS_TOCANUBARAKTARGETS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
Unit* GetAnubarakDpsTarget(PlayerbotAI* botAI);
Creature* AnubarakSideMeleeFocus(Player* bot);

bool GetAnubarakMeleeBurrowerStand(Player* bot, Creature* burrower, Position& out);
bool AnubarakMeleeBurrowerStandApplies(PlayerbotAI* botAI);
bool AnubarakMeleeNeedsBurrowerStand(PlayerbotAI* botAI);
}

#endif
