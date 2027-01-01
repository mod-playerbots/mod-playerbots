/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXSURVIVAL_H
#define PLAYERBOTS_ULDVEZAXSURVIVAL_H

class Player;

namespace UldVezax
{
struct VezaxTankBuff
{
    char const* spell;
    bool ownCopy = false;

    Player* operator()(Player* bot) const;
};

bool HolderTakesTankBuffs(Player* bot);
bool CarriesProfoundDarkness(Player* bot);

bool HoldsExternalsForLateSurge(Player* bot);
bool LateSurgeExternalDue(Player* bot);
bool CastLateSurgeExternal(Player* bot);

bool SurgeOnTank(Player* bot);
bool DefendAgainstSurge(Player* bot);
}

#endif
