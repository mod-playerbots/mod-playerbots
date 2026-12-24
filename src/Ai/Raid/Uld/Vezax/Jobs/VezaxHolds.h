/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXHOLDS_H
#define PLAYERBOTS_ULDVEZAXHOLDS_H

class Player;
class PlayerbotAI;
class Spell;
class Unit;

namespace UldVezax
{
bool VezaxHardModePending(PlayerbotAI* botAI);
bool VezaxDamageHeld(PlayerbotAI* botAI);
bool VezaxVaporInAreaReach(PlayerbotAI* botAI);
bool VezaxHarmfulCastOn(Spell const* spell, Unit* vezax);

bool IsVezaxHoldTargetDue(PlayerbotAI* botAI);
bool IsVezaxDamageHoldDue(PlayerbotAI* botAI, Player* bot);
}

#endif
