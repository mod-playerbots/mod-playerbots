/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONTANKS_H
#define PLAYERBOTS_ULDMIMIRONTANKS_H

#include "MimironState.h"

namespace UldMimiron
{
class MimironBombBotTaunt : public RaidDirectAttackAction
{
public:
    using RaidDirectAttackAction::RaidDirectAttackAction;
    bool Execute(Event event) override;
};

inline RowAction TauntBombBot() { return MakeRow<MimironBombBotTaunt>(); }

bool TankAnchored(Player* bot);
bool TankDragReady(Player* bot);
void UpdateTankDrag(MimironFightState& state, Player* bot);
bool VetoTankMove(Player* bot, Action* action, RaidSplashCache& splash);

bool IsBombTank(Player* bot);
bool BombBotTauntDue(Player* bot);
bool BombTankHoldDue(Player* bot);
bool DropTarget(Player* bot);
bool BombTankFormDue(Player* bot);
bool TakeBearForm(Player* bot);

bool IsJunkBotHolder(Player* bot);
bool JunkBotTauntDue(Player* bot);
bool TauntJunkBot(Player* bot);
Unit* JunkBotToHold(Player* bot);
bool JunkBotHoldDue(Player* bot);

bool IsPhase4AcuTank(Player* bot);
bool Phase4FocusDue(Player* bot);
bool HoldPhase4Focus(RaidTankAction& tank, Player* bot);

Unit* LooseAcuFocus(Player* bot);
bool HasLooseAcuFocus(Player* bot);

bool PlasmaDue(Player* bot);
bool CoverPlasma(Player* bot);
bool VetoTankDefensive(Player* bot, Action* action, RaidSplashCache& splash);

bool RedirectDue(Player* bot);
Player* RedirectTank(Player* bot);
Unit* RedirectDump(Player* bot);
}

#endif
