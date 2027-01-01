/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONWALK_H
#define PLAYERBOTS_YOGGSARONWALK_H

#include "AttackAction.h"
#include "MovementActions.h"
#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
class YoggSaronWalker : public MovementAction
{
public:
    using Act = bool (*)(YoggSaronWalker&, Player*);

    YoggSaronWalker(PlayerbotAI* botAI, std::string const& name, Act act) : MovementAction(botAI, name), _act(act) {}
    bool Execute(Event /*event*/) override { return _act(*this, bot); }

    bool GoTo(Position const& spot);
    bool GoNear(Position const& spot);
    bool GoAnew(Position const& spot);

private:
    Act _act;
    RaidRows::StandingWalk _standing;
};

class YoggSaronFighter : public AttackAction
{
public:
    using Act = bool (*)(YoggSaronFighter&, Player*);

    YoggSaronFighter(PlayerbotAI* botAI, std::string const& name, Act act) : AttackAction(botAI, name), _act(act) {}
    bool Execute(Event /*event*/) override { return _act(*this, bot); }

    using AttackAction::Attack;
    bool GoTo(Position const& spot, bool dodgeDue = false);

private:
    Act _act;
    RaidRows::StandingWalk _standing;
};

inline RowAction Walker(YoggSaronWalker::Act act) { return MakeRow<YoggSaronWalker>(act); }
inline RowAction Fighter(YoggSaronFighter::Act act) { return MakeRow<YoggSaronFighter>(act); }

bool YoggSaronWalkMakingProgress(Player* bot, char const* node, Position const& destination);
bool YoggSaronWalkGaveUp(Player* bot, char const* node, Position const& destination);

void TakeOverWalk(Player* bot, Position const& destination);
void YoggSaronReleaseStalledWalk(Player* bot);

bool BodyInTheWay(Player* bot);
bool WalkRoundBody(YoggSaronWalker& legs, Player* bot);
}

#endif
