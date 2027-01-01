/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONBUFFS_H
#define PLAYERBOTS_ULDALGALONBUFFS_H

#include "AlgalonState.h"

namespace UldAlgalon
{
struct AlgalonRebuff
{
    Player* target = nullptr;
    uint32 spellId = 0;
    explicit operator bool() const { return target && spellId; }
};

void TrackRevived(Group* group, AlgalonEncounterState& state);
AlgalonRebuff GetAlgalonRebuff(Player* bot);
bool CastRebuff(Player* bot);
Player* ElectShadowAuraPaladin(Group* group, ObjectGuid const& current);
Player* ElectFireTotemShaman(Group* group, ObjectGuid const& current);
Player* ElectLightJudge(Group* group, Creature* boss, ObjectGuid const& current);
bool HoldsShadowAura(Player* bot);
bool IsAlgalonShadowAuraDue(Player* bot);
bool IsAlgalonFireTotemDue(Player* bot);
bool RaiseFireTotem(Player* bot);
bool IsAlgalonLightJudgeDue(Player* bot);
}

#endif
