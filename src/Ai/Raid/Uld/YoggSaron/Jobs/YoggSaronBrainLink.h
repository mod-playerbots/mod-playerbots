/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONBRAINLINK_H
#define PLAYERBOTS_YOGGSARONBRAINLINK_H

#include "YoggSaronCommon.h"
#include "YoggSaronState.h"

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldYoggSaron
{
Player* YoggSaronBrainLinkPartner(Player* bot);
Player* YoggSaronBrainLinkTarget(PlayerbotAI* botAI);

void PruneYoggSaronBrainLinks(YoggSaronEncounterState& state);
}

#endif
