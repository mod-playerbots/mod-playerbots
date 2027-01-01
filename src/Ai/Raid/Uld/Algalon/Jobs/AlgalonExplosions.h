/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONEXPLOSIONS_H
#define PLAYERBOTS_ULDALGALONEXPLOSIONS_H

#include "AlgalonState.h"
#include <algorithm>

namespace UldAlgalon
{
inline bool UnderExplosionLine(Player* member, uint32 health)
{
    return health < std::min(ExplosionMax(member), member->GetMaxHealth());
}

template <typename Hit>
uint32 RaidUnderExplosionLine(Group* group, Hit hit)
{
    uint32 under = 0;
    for (Player* member : Members(group))
        if (hit(member) && UnderExplosionLine(member, member->GetHealth()))
            ++under;

    return under;
}

AlgalonScanUnit const* HealerFirstStar(AlgalonEncounterState const& state, Group* group, uint32 now);
bool RaidHitWindow(AlgalonEncounterState const& state, uint32 now);
void BreakSpentIceBlocks(Group* group, AlgalonEncounterState& state);
void BreakPersonalCasts(Group* group, AlgalonEncounterState const& state);

struct AlgalonExplosionCover
{
    Player* paladin = nullptr;
    char const* spell = nullptr;
    ObjectGuid star;
};
AlgalonExplosionCover NextExplosionCover(Player* bot);
bool IsAlgalonExplosionCoverDue(Player* bot);
bool UseExplosionCover(Player* bot);

struct AlgalonPersonalPick
{
    uint32 spellId = 0;
    char const* consumable = nullptr;
    ObjectGuid star;
    explicit operator bool() const { return spellId || consumable; }
};
AlgalonPersonalPick GetAlgalonExplosionPersonal(Player* bot);
bool UseExplosionPersonal(Player* bot);
bool StopAndUsePersonal(Player* bot);
}

#endif
