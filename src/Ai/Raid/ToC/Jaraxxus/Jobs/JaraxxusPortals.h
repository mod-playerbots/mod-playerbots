/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSPORTALS_H
#define PLAYERBOTS_TOCJARAXXUSPORTALS_H

#include "JaraxxusCommon.h"

namespace ToCJaraxxus
{
Unit* GetJaraxxusPortalToClear(PlayerbotAI* botAI);
bool DeriveJaraxxusPortalExit(Player* bot, Unit* portal, Position& spot);
}

#endif
