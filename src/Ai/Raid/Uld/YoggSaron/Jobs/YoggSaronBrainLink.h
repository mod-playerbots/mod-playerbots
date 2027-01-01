/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBRAINLINK_H
#define PLAYERBOTS_YOGGSARONBRAINLINK_H

#include "YoggSaronState.h"
#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
Player* YoggSaronBrainLinkPartner(Player* bot);
void PruneYoggSaronBrainLinks(YoggSaronEncounterState& state);

bool BrainLinkTooFar(Player* bot);
bool CloseBrainLink(YoggSaronWalker& legs, Player* bot);
}

#endif
