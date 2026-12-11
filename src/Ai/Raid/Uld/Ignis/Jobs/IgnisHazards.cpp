/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisHazards.h"

#include <vector>

#include "Creature.h"
#include "IgnisCommon.h"
#include "IgnisKite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace UldIgnis
{
Unit* GetIgnisNearestMoltenConstruct(PlayerbotAI* /*botAI*/, WorldObject const* from)
{
    return GetNearestIgnisConstructMatching(from, &IsIgnisConstructMolten);
}

Unit* GetIgnisNearestScorchedGround(PlayerbotAI* /*botAI*/, WorldObject const* from)
{
    if (!from)
        return nullptr;

    std::vector<Creature*> patches;
    CollectIgnisRoomCreatures(from, NPC_IGNIS_SCORCHED_GROUND, patches);

    Unit* best = nullptr;
    float bestDistance = ULDUAR_IGNIS_ROOM_SEARCH_RADIUS;

    for (Creature* patch : patches)
    {
        if (!patch->IsAlive())
            continue;

        Position const& pool = GetIgnisNearestWaterPool(patch);
        if (patch->GetExactDist2d(&pool) <= ULDUAR_IGNIS_SCORCHED_GROUND_INERT_WATER_RADIUS)
            continue;

        float const distance = from->GetExactDist2d(patch);
        if (distance > bestDistance)
            continue;

        best = patch;
        bestDistance = distance;
    }

    return best;
}

bool IsIgnisFlameJetsCasting(Unit const* boss)
{
    if (!boss || !boss->HasUnitState(UNIT_STATE_CASTING))
        return false;

    Spell* spell = boss->GetCurrentSpell(CURRENT_GENERIC_SPELL);

    return spell && (spell->m_spellInfo->Id == SPELL_IGNIS_FLAME_JETS ||
                     spell->m_spellInfo->Id == SPELL_IGNIS_FLAME_JETS_25);
}

bool IsIgnisScorchedGroundDodgeDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsIgnisEngaged(botAI))
        return false;

    Unit* patch = GetIgnisNearestScorchedGround(botAI, bot);

    return patch && bot->GetExactDist2d(patch) <= ULDUAR_IGNIS_SCORCHED_GROUND_AVOID_RADIUS;
}

bool IsIgnisMoltenAvoidDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetEngagedIgnis(botAI);
    if (!boss)
        return false;

    if (GetIgnisHeldConstruct(botAI, bot))
        return false;

    if (boss->GetVictim() == bot)
        return false;

    Unit* molten = GetIgnisNearestMoltenConstruct(botAI, bot);

    return molten && bot->GetExactDist2d(molten) <= ULDUAR_IGNIS_MOLTEN_AVOID_RADIUS;
}

bool IsIgnisFlameJetsHoldDue(PlayerbotAI* botAI, Player* bot)
{
    if (!bot->HasUnitState(UNIT_STATE_CASTING))
        return false;

    return GetIgnisIf(botAI, [](Creature const* ignis)
                      { return ignis->IsInCombat() && IsIgnisFlameJetsCasting(ignis); }) != nullptr;
}
}
