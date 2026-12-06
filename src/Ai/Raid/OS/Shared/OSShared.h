/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSSHARED_H
#define _PLAYERBOT_OSSHARED_H

#include "ObjectGuid.h"

#include <cstddef>
#include <vector>

class GameObject;
class Player;
class Unit;

namespace ObsidianSanctum
{
inline constexpr std::size_t PORTAL_SQUAD_HEALERS = 2;

bool IsOsDutyBot(Player* player);
bool HasTwilightShift(Unit const* unit);
bool InOsPortalUseRange(Player* bot, GameObject* portal);
bool UseOsPortal(Player* bot, GameObject* portal);
std::vector<ObjectGuid> OsPortalSquadOf(Player* bot, ObjectGuid lastHealer = ObjectGuid::Empty,
                                        std::size_t healersOut = 1);
}

#endif
