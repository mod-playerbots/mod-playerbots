/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISHAZARDS_H
#define PLAYERBOTS_ULDIGNISHAZARDS_H

#include "IgnisCommon.h"

namespace UldIgnis
{
class IgnisFleeAction : public MovementAction
{
public:
    using Hazard = Creature* (*)(Player*);

    IgnisFleeAction(PlayerbotAI* botAI, std::string const& name, Hazard hazard)
        : MovementAction(botAI, name), _hazard(hazard) {}
    bool Execute(Event event) override;

private:
    Hazard _hazard;
};

inline RowAction FleeFrom(IgnisFleeAction::Hazard hazard) { return MakeRow<IgnisFleeAction>(hazard); }

Creature* PatchToFlee(Player* bot);
Creature* MoltenToFlee(Player* bot);
bool BehindMeetsFire(Player* bot);

bool CastsIntoJets(Player* bot);
bool StopLateCast(Player* bot);
bool VetoLateCast(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
