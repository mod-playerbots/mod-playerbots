/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKBURROWERS_H
#define PLAYERBOTS_TOCANUBARAKBURROWERS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
bool AnubarakBurrowerNear(Player* bot, Position const& at, float range, bool waiting);
bool AnubarakLooseBurrowerReaches(Player* bot, Position const& at, float radius, float seconds);

int32 AnubarakStrikeStopInMs(Creature* burrower);
Creature* GetAnubarakShadowStrikeDuty(Player* bot, char const** areaStun = nullptr);
Creature* GetAnubarakSubmergeDuty(Player* bot, char const** areaStun = nullptr);
char const* AnubarakReadyInterrupt(Player* bot, Unit* target);
bool AnubarakSideTankKeepsShockwave(PlayerbotAI* botAI);

std::unordered_map<ObjectGuid, uint8> const& BurrowerOwners(Player* bot, AnubarakState const& state);
int8 DpsSide(Player* bot, AnubarakState& state);
bool LeftToSideTank(Player* bot, AnubarakState const& state, Creature* burrower);
bool BurrowerSettled(Player* bot, AnubarakState const& state, Creature* burrower);
bool IsFocusableBurrower(Player* bot, AnubarakState const& state, Creature* burrower);
Creature* SideFocus(Player* bot, AnubarakState& state, uint8 side);
void TrackSettles(Player* bot, AnubarakState& state);
void RefreshDpsFocus(Player* bot, AnubarakState& state);
Creature* FocusOf(Player* bot, AnubarakState const& state, uint8 side);
int8 DpsSideOf(Player* bot, AnubarakState const& state);
void RefreshStrikeDuties(Player* bot, AnubarakState* state);
}

#endif
