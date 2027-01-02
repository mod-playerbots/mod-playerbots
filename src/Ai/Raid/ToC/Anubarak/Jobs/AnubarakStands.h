/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKSTANDS_H
#define PLAYERBOTS_TOCANUBARAKSTANDS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
struct AnubarakBurrowerLead
{
    Player* tank = nullptr;
    bool walk = false;
    Position to;
};

bool GetAnubarakBurrowerLead(PlayerbotAI* botAI, AnubarakBurrowerLead& out);

bool AnubarakNonTankOnPermafrost(Player* bot);
bool GetAnubarakPermafrostStepOut(Player* bot, Position& out);
Position GetAnubarakPatchSafeLeg(Player* bot, Position const& to);

bool GetAnubarakScarabKite(PlayerbotAI* botAI, Position& out);

struct AnubarakGatherScarab
{
    Creature* scarab = nullptr;
    bool walk = false;
    Position to;
};

bool GetAnubarakGatherSpot(Player* bot, Position& out);
bool AnubarakGathers(PlayerbotAI* botAI);
bool GetAnubarakGatherScarab(PlayerbotAI* botAI, AnubarakGatherScarab& out);
bool AnubarakScarabVictimStands(PlayerbotAI* botAI);
bool GetAnubarakHealerStand(Player* bot, Position& out);
bool AnubarakHealerStandApplies(PlayerbotAI* botAI);
bool AnubarakHealerStandWaits(Player* bot);
bool GetAnubarakRangedStand(Player* bot, Position& out);
bool AnubarakRangedStandApplies(PlayerbotAI* botAI);

bool AnubarakHealerStandDue(PlayerbotAI* botAI, Player* bot);
bool AnubarakRangedStandDue(PlayerbotAI* botAI, Player* bot);
void RefreshBehind(PlayerbotAI* botAI, AnubarakState& state);
}

#endif
