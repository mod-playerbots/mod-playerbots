/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONEXPLOSIONS_H
#define PLAYERBOTS_ULDALGALONEXPLOSIONS_H

#include <algorithm>

#include "AlgalonState.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"

class PlayerbotAI;

namespace UldAlgalon
{
template <typename Hit>
uint32 RaidUnderExplosionLine(Player* bot, Group* group, Hit hit)
{
    if (!group)
        return 0;

    uint32 const blast =
        bot->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25 : ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10;
    uint32 under = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (hit(member) && member->GetHealth() < std::min(blast, member->GetMaxHealth()))
            ++under;
    }

    return under;
}

AlgalonScanUnit const* ExplodingStar(AlgalonEncounterState const& state, uint32 leadMs,
                                     float lowPct = ULDUAR_ALGALON_EXPLOSION_LOW_PCT, Player* bot = nullptr);
AlgalonScanUnit const* HealerFirstStar(AlgalonEncounterState const& state, Group* group, uint32 now);
bool RaidHitWindow(AlgalonEncounterState const& state, uint32 now);
void BreakSpentIceBlocks(Group* group, AlgalonEncounterState& state);
void BreakPersonalCasts(Group* group, AlgalonEncounterState& state);

struct AlgalonExplosionCover
{
    char const* spell = nullptr;
    ObjectGuid star;
    explicit operator bool() const { return spell != nullptr; }
};
Player* ExplosionCoverProvider(PlayerbotAI* botAI, AlgalonExplosionCover& cover);
AlgalonExplosionCover GetAlgalonExplosionCover(PlayerbotAI* botAI);

struct AlgalonPersonalPick
{
    uint32 spellId = 0;
    char const* consumable = nullptr;
    ObjectGuid star;
    explicit operator bool() const { return spellId || consumable; }
};
AlgalonPersonalPick GetAlgalonExplosionPersonal(PlayerbotAI* botAI);
}

#endif
