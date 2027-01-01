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
bool SentryTauntDue(Player* bot);
bool TauntSentry(RaidTankAction& act, Player* bot);

Unit* HoldSentryOf(Player* tank);
bool HoldsSentries(Player* bot);
Unit* OffTankPick(Player* bot);

bool MainTankAlone(Player* bot);
bool MainTankSentryDue(Player* bot);
bool HoldHerAndTauntSentry(RaidTankAction& act, Player* bot);

bool InBearForm(Player* bot);
bool OutOfForm(Player* bot);
bool FormUpDue(Player* bot);

bool BraceDue(Player* bot);
bool Brace(Player* bot);
}

class AuriayaBearFormTrigger : public Trigger
{
public:
    static constexpr char const* Name = "auriaya bear form trigger";

    AuriayaBearFormTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override { return UldAuriaya::OutOfForm(bot); }
};

class AuriayaPrePullBearFormTrigger : public Trigger
{
public:
    static constexpr char const* Name = "auriaya pre pull bear form trigger";

    AuriayaPrePullBearFormTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override { return UldAuriaya::FormUpDue(bot); }
};

#endif
