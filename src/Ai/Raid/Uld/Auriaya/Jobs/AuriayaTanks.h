/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYATANKS_H
#define PLAYERBOTS_ULDAURIAYATANKS_H

#include "AuriayaCommon.h"

namespace UldAuriaya
{
Unit* GetAuriayaLooseSentry(PlayerbotAI* botAI, Player* tank);

bool InAuriayaSentryTauntReach(Player* tank, Unit* sentry);

Unit* GetAuriayaOffTankSentry(Player* bot);

Unit* GetAuriayaOffTankHoldSentry(Player* tank);

bool AuriayaOffTankHoldsSentries(PlayerbotAI* botAI);

bool AuriayaMainTankAlone(PlayerbotAI* botAI);

Unit* GetAuriayaMainTankSentry(Player* tank);

bool IsAuriayaSentryTauntDue(PlayerbotAI* botAI, Player* bot);
bool IsAuriayaOffTankTargetDue(PlayerbotAI* botAI, Player* bot);
bool IsAuriayaMainTankSentryDue(PlayerbotAI* botAI, Player* bot);
}

#endif
