/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrCommon.h"

#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "SpellMgr.h"
#include "TwinValkyrState.h"
#include "Unit.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
Creature* ResolveAlive(PlayerbotAI* botAI, ObjectGuid guid)
{
    if (guid.IsEmpty())
        return nullptr;

    Map* map = botAI->GetBot()->FindMap();
    Creature* creature = map ? map->GetCreature(guid) : nullptr;
    return creature && creature->IsAlive() ? creature : nullptr;
}

Unit* GetFjola(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = StateOf(botAI);
    return state ? ResolveAlive(botAI, state->fjola) : nullptr;
}

Unit* GetEydis(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = StateOf(botAI);
    return state ? ResolveAlive(botAI, state->eydis) : nullptr;
}

bool IsTwinAttackable(Unit* twin) { return twin && !twin->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }

TwinColour TwinColourOf(Unit* twin)
{
    if (!twin)
        return TwinColour::None;

    switch (twin->GetEntry())
    {
        case static_cast<uint32>(ToCNpcs::NPC_FJOLA_LIGHTBANE):
            return TwinColour::Light;
        case static_cast<uint32>(ToCNpcs::NPC_EYDIS_DARKBANE):
            return TwinColour::Dark;
        default:
            return TwinColour::None;
    }
}

TwinColour EssenceOf(Unit* unit)
{
    if (HasLightEssence(unit))
        return TwinColour::Light;

    return HasDarkEssence(unit) ? TwinColour::Dark : TwinColour::None;
}

TwinColour OtherColour(TwinColour colour)
{
    switch (colour)
    {
        case TwinColour::Light:
            return TwinColour::Dark;
        case TwinColour::Dark:
            return TwinColour::Light;
        default:
            return TwinColour::None;
    }
}

bool HasLightEssence(Unit* unit)
{
    return unit && unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_LIGHT_ESSENCE, unit));
}

bool HasDarkEssence(Unit* unit)
{
    return unit && unit->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_DARK_ESSENCE, unit));
}

Unit* GetTwinCastingPact(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = StateOf(botAI);
    return state ? ResolveAlive(botAI, state->pactTwin) : nullptr;
}

Unit* GetShieldedTwin(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = StateOf(botAI);
    return state ? ResolveAlive(botAI, state->shieldedTwin) : nullptr;
}
}
