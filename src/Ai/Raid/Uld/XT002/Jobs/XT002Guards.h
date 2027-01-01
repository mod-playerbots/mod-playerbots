/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002GUARDS_H
#define PLAYERBOTS_ULDXT002GUARDS_H

#include "XT002Common.h"

namespace UldXT002
{
class XT002BurstWindow : public Multiplier
{
public:
    XT002BurstWindow(PlayerbotAI* botAI) : Multiplier(botAI, "xt002 burst window") {}
    float GetValue(Action* action) override;

private:
    RaidActionCache<bool> _bursts;
};

class XT002TargetGuard : public Multiplier
{
public:
    XT002TargetGuard(PlayerbotAI* botAI) : Multiplier(botAI, "xt002 target guard") {}
    float GetValue(Action* action) override;

private:
    struct Facts
    {
        bool always = false;
        bool carrying = false;
        bool dpsPicker = false;
        bool tankPicker = false;
        bool mover = false;
        bool guarded = false;
        bool hits = false;
    };

    static Facts Sort(Player* bot, Action* action);

    RaidActionCache<Facts> _facts;
};
}

#endif
