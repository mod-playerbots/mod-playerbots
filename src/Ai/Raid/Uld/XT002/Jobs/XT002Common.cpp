/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Common.h"

#include "Creature.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellMgr.h"
#include "UldScripts.h"
#include "Unit.h"

namespace UldXT002
{
const Position ULDUAR_XT002_SPAWN = Position(886.28f, -12.05f, 409.6f);
const Position ULDUAR_XT002_MAINTANK_SPOT = Position(895.82f, -12.53954f, 409.68756f);
const Position ULDUAR_XT002_RANGED_SPOT = Position(866.0f, -12.5f, 409.8f);
const Position ULDUAR_XT002_SEARING_LIGHT_SPOT = Position(846.0f, -22.0f, 409.597f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_MELEE = Position(871.5199f, -42.04216f, 409.80377f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_SOUTH = Position(837.0746f, -41.01061f, 409.80362f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_NORTH = Position(837.0746f, 28.01061f, 409.811f);

static Unit* GetFirstAliveNpcByEntry(PlayerbotAI* botAI, GuidVector const& npcs, uint32 entry)
{
    for (ObjectGuid const& guid : npcs)
    {
        if (guid.GetEntry() != entry && !guid.IsPet())
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && unit->GetEntry() == entry)
            return unit;
    }

    return nullptr;
}

static Unit* GetFirstAliveNpcByEntry(PlayerbotAI* botAI, uint32 entry)
{
    return GetFirstAliveNpcByEntry(botAI, botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get(),
                                   entry);
}

Unit* GetXT002(PlayerbotAI* botAI) { return GetFirstAliveNpcByEntry(botAI, NPC_XT002); }

Unit* GetXT002ExposedHeart(PlayerbotAI* botAI)
{
    Unit* heart = GetFirstAliveNpcByEntry(botAI, NPC_HEART_OF_DECONSTRUCTOR);
    if (!heart || heart->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        return nullptr;

    return heart->HasAura(SPELL_XT002_EXPOSED_HEART) ? heart : nullptr;
}

bool IsXT002Submerged(Unit* xt002)
{
    if (!xt002)
        return false;

    return xt002->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || xt002->HasAura(SPELL_XT002_SUBMERGE);
}

uint32 GetXT002SearingLightSpellId(Player* bot)
{
    return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_SEARING_LIGHT, bot);
}

uint32 GetXT002HeartbreakSpellId(Player* bot)
{
    return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_HEARTBREAK, bot);
}

uint32 GetXT002GravityBombSpellId(Player* bot)
{
    return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_GRAVITY_BOMB, bot);
}

bool IsXT002AddEngageable(Unit* xt002, Unit* unit)
{
    if (!unit)
        return false;

    if (!xt002)
        return true;

    return unit->GetExactDist2d(xt002) <= ULDUAR_XT002_ADD_LEASH_RADIUS;
}

Unit* GetXT002EngageableAdd(PlayerbotAI* botAI, Player* bot, uint32 entry, float botReach)
{
    Unit* nearest = nullptr;
    float nearestDistance = 0.0f;

    GuidVector const& npcs = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get();

    Unit* xt002 = GetFirstAliveNpcByEntry(botAI, npcs, NPC_XT002);

    for (ObjectGuid const& guid : npcs)
    {
        if (guid.GetEntry() != entry && !guid.IsPet())
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != entry)
            continue;

        if (!IsXT002AddEngageable(xt002, unit))
            continue;

        float const distance = unit->GetExactDist2d(bot);
        if (distance > botReach)
            continue;

        if (!nearest || distance < nearestDistance)
        {
            nearest = unit;
            nearestDistance = distance;
        }
    }

    return nearest;
}

bool IsXT002AddEvading(Unit* unit)
{
    Creature const* creature = unit ? unit->ToCreature() : nullptr;
    return creature && creature->IsEvadingAttacks();
}

std::vector<XT002BombLot> GetXT002BombLots(Player* bot)
{
    if (PlayerbotAI::IsMelee(bot))
        return {{ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_MELEE, -1.0f, ULDUAR_XT002_BOMB_GRID_X_CELLS_MELEE}};

    return {{ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_SOUTH, -1.0f},
            {ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_NORTH, 1.0f}};
}
}
