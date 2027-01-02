/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSTANKS_H
#define PLAYERBOTS_TOCJARAXXUSTANKS_H

#include "JaraxxusState.h"

namespace ToCJaraxxus
{
Unit* GetJaraxxusAssistTankAdd(PlayerbotAI* botAI, uint8 index);
bool JaraxxusMainTankHolds(PlayerbotAI* botAI);
bool JaraxxusAssistTankHolds(PlayerbotAI* botAI, uint8 index);
}

#endif
