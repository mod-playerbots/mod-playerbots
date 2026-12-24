/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNEYEBEAM_H
#define PLAYERBOTS_ULDKOLOGARNEYEBEAM_H

#include "KologarnCommon.h"
#include "Position.h"

namespace UldKologarn
{
Unit* GetKologarnEyebeamChasing(Player* bot);
Unit* GetKologarnNearestEyebeam(Player* bot, float radius);

Position GetKologarnEyebeamEscapeStep(Player* bot, Unit* eye);

bool IsKologarnEyebeamDue(PlayerbotAI* botAI, Player* bot);
}

#endif
