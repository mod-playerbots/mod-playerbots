/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBUFFS_H
#define PLAYERBOTS_ULDALGALONBUFFS_H

#include "ObjectGuid.h"

class Creature;
class Group;
class Player;
class PlayerbotAI;

namespace UldAlgalon
{
Player* ElectShadowAuraPaladin(Group* group, ObjectGuid const& current);
Player* ElectFireTotemShaman(Group* group, ObjectGuid const& current);
Player* ElectLightJudge(Group* group, Creature* boss, ObjectGuid const& current);
bool IsAlgalonShadowAuraDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonFireTotemDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonLightJudgeDue(PlayerbotAI* botAI, Player* bot);

bool IsAlgalonShadowAuraPaladin(Player* bot);
bool IsAlgalonFireTotemShaman(Player* bot);
bool IsAlgalonLightJudge(Player* bot);
}

#endif
