/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PARTYMEMBERTORESURRECT_H
#define PLAYERBOTS_PARTYMEMBERTORESURRECT_H

#include "PartyMemberValue.h"

class PlayerbotAI;
class Unit;

class PartyMemberToResurrect : public PartyMemberValue
{
public:
    PartyMemberToResurrect(PlayerbotAI* botAI, std::string const name = "party member to resurrect",
                           bool battleResurrect = false)
        : PartyMemberValue(botAI, name), _battleResurrect(battleResurrect)
    {
    }

protected:
    Unit* Calculate() override;

private:
    bool _battleResurrect;
};

#endif
