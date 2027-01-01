/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNTANKS_H
#define PLAYERBOTS_ULDKOLOGARNTANKS_H

#include "KologarnCommon.h"

namespace UldKologarn
{
class KologarnCloseInAction : public AttackAction
{
public:
    using Due = bool (*)(Player*);

    KologarnCloseInAction(PlayerbotAI* botAI, std::string const& name, Due due) : AttackAction(botAI, name), _due(due)
    {
    }
    bool Execute(Event event) override;

private:
    Due _due;
};

inline RowAction CloseIn(KologarnCloseInAction::Due due) { return MakeRow<KologarnCloseInAction>(due); }

bool BodyTankDue(Player* bot);
bool BodyUncovered(Player* bot);

Unit* OffTankPick(Player* bot);
Unit* RubbleToHold(Player* bot);
bool HoldRubble(RaidTankAction& act, Player* bot);
bool WaitsForLooseRubble(Player* bot);

bool SmashSwapDue(Player* bot);
bool SwapOntoBody(RaidTankAction& act, Player* bot);
}

#endif
