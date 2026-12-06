/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISHAZARDS_H
#define PLAYERBOTS_ULDIGNISHAZARDS_H

class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

namespace UldIgnis
{
Unit* GetIgnisNearestMoltenConstruct(PlayerbotAI* botAI, WorldObject const* from);

Unit* GetIgnisNearestScorchedGround(PlayerbotAI* botAI, WorldObject const* from);

bool IsIgnisFlameJetsCasting(Unit const* boss);

bool IsIgnisScorchedGroundDodgeDue(PlayerbotAI* botAI, Player* bot);

bool IsIgnisMoltenAvoidDue(PlayerbotAI* botAI, Player* bot);

bool IsIgnisFlameJetsHoldDue(PlayerbotAI* botAI, Player* bot);
}

#endif
