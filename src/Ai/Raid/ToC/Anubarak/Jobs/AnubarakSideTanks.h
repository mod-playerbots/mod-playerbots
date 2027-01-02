/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKSIDETANKS_H
#define PLAYERBOTS_TOCANUBARAKSIDETANKS_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
struct AnubarakBurrowerPick
{
    Creature* held = nullptr;
    bool heldTaunted = false;
    Creature* loose = nullptr;
    Position hold;
    uint8 side = 0;
    uint8 looseNear = 0;
    bool otherNear = false;
    Player* rescue = nullptr;
    float rescueFar = 0.0f;

    explicit operator bool() const { return held || loose; }
};

struct AnubarakSideTankAoe
{
    char const* spell = nullptr;
    Unit* target = nullptr;
    bool point = false;
    Position pos;
};

Position GetAnubarakSideTankHold(Player* bot, uint8 side);
bool AnubarakSideTankBacksUp(Player* bot, Position const& hold);

bool AnubarakSideTankBossCapped(Player* bot);
bool GetAnubarakSideTankAoe(PlayerbotAI* botAI, AnubarakSideTankAoe& out);
bool AnubarakSideTankAreaAllowed(PlayerbotAI* botAI, std::string const& spell, Unit* target, bool area);

bool AnubarakSideTankNeedsDefensive(Player* bot);
bool AnubarakSideTankKeepsLongDefensives(PlayerbotAI* botAI);
bool AnubarakSideTankKeepsDefensive(PlayerbotAI* botAI, uint32 spellId);
bool AnubarakSideTankDefensiveKept(PlayerbotAI* botAI, uint32 spellId);
bool AnubarakBurrowerStillRuns(Creature* burrower);
bool AnubarakSideTankSwarmLeash(PlayerbotAI* botAI);

AnubarakBurrowerPick GetAnubarakBurrowerPick(PlayerbotAI* botAI);

Creature* GetAnubarakScarabToPickUp(Player* bot);

bool AnubarakBurrowerPickupDue(PlayerbotAI* botAI, Player* bot);
bool AnubarakSideTankReadyDue(PlayerbotAI* botAI, Player* bot);
bool AnubarakSideTankDefensiveDue(PlayerbotAI* botAI, Player* bot);
bool AnubarakScarabPickupDue(PlayerbotAI* botAI, Player* bot);
}

#endif
