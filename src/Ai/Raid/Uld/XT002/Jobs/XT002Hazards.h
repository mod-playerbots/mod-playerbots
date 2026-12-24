/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002HAZARDS_H
#define PLAYERBOTS_ULDXT002HAZARDS_H

class Player;
class PlayerbotAI;

namespace UldXT002
{
bool InsideXT002Hazard(PlayerbotAI* botAI, Player* bot);

bool IsXT002DebuffCarrierDue(PlayerbotAI* botAI, Player* bot);

bool IsXT002HazardDodgeDue(PlayerbotAI* botAI, Player* bot);
}

#endif
