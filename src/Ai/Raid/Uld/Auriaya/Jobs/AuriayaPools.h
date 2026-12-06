/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYAPOOLS_H
#define PLAYERBOTS_ULDAURIAYAPOOLS_H

#include "AuriayaCommon.h"

namespace UldAuriaya
{
bool FindAuriayaPoolEscape(Player* bot, Position const& center, std::vector<Unit*> const& pools, Position& out);
}

#endif
