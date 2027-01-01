/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISKITE_H
#define PLAYERBOTS_ULDIGNISKITE_H

#include "IgnisCommon.h"
#include "IgnisState.h"

namespace UldIgnis
{
class IgnisKiteAction : public AttackAction
{
public:
    IgnisKiteAction(PlayerbotAI* botAI, std::string const& name) : AttackAction(botAI, name) {}
    bool Execute(Event event) override;
};

inline RowAction Kite() { return MakeRow<IgnisKiteAction>(); }

int8 ConstructTankIndex(Player* bot);
void ElectConstruct(IgnisState& state, Player* tank);
Unit* HeldConstruct(Player* tank);
Unit* ConstructToKite(Player* bot);
}

#endif
