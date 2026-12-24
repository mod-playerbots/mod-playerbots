/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLESCAPE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLESCAPE_H

#include "Define.h"

class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
inline constexpr uint32 SPELL_DEMONIC_CIRCLE_SUMMON = 48018;

struct FactionChampionsEscapeCast
{
    uint32 spellId = 0;
    Unit* target = nullptr;
    bool face = false;
    float facing = 0.0f;
};

bool FactionChampionsEscape(PlayerbotAI* botAI, FactionChampionsEscapeCast& cast);

bool FactionChampionsCircleDue(PlayerbotAI* botAI);
}

#endif
