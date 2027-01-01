/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisCommon.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "UldEncounterGate.h"
#include <algorithm>

namespace UldIgnis
{
const Position ULDUAR_IGNIS_BOSS_ANCHOR = Position(587.5f, 277.8f, 360.8f);
const Position ULDUAR_IGNIS_WATER_POOL_WEST = Position(526.771f, 277.796f, 360.802f);
const Position ULDUAR_IGNIS_WATER_POOL_EAST = Position(646.771f, 277.796f, 360.802f);

namespace
{
constexpr float ROOM_LIST_RADIUS = 300.0f;

RaidTickViews<IgnisView> tickViews;
RaidCreatureList roomCreatures(ULDUAR_IGNIS_BOSS_ANCHOR, ROOM_LIST_RADIUS,
                               {NPC_IGNIS_IRON_CONSTRUCT, NPC_IGNIS_SCORCHED_GROUND});

IgnisView Look(Player* bot)
{
    InstanceScript* instance = bot->GetInstanceScript();
    Creature* boss = instance ? instance->GetCreature(ULD_BOSS_IGNIS) : nullptr;
    if (!boss || boss->GetEntry() != NPC_IGNIS || !boss->IsAlive() || !boss->InSamePhase(bot->GetPhaseMask()) ||
        !bot->InSamePhase(boss) || !bot->IsWithinDist(boss, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS))
        return {};

    IgnisView view;
    view.boss = boss;
    view.engaged = boss->IsInCombat();
    return view;
}

bool IsInert(Creature* patch)
{
    return std::min(patch->GetExactDist2d(&ULDUAR_IGNIS_WATER_POOL_WEST),
                    patch->GetExactDist2d(&ULDUAR_IGNIS_WATER_POOL_EAST)) <=
           ULDUAR_IGNIS_SCORCHED_GROUND_INERT_WATER_RADIUS;
}
}

IgnisView const& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

bool Engaged(Player* bot) { return ViewOf(bot).engaged; }

bool HasEither(Unit const* unit, uint32 spell10, uint32 spell25)
{
    return unit->HasAura(spell10) || unit->HasAura(spell25);
}

bool RidesSlagPot(Player* bot)
{
    return HasEither(bot, SPELL_IGNIS_SLAG_POT_10, SPELL_IGNIS_SLAG_POT_25) && ViewOf(bot).boss;
}

bool CastFirst(Player* bot, std::vector<std::string> const& spells, Unit* target)
{
    PlayerbotAI* botAI = AiOf(bot);
    auto const spell = std::ranges::find_if(
        spells, [&](std::string const& name) { return botAI->CanCastSpell(name, target); });
    return spell != spells.end() && botAI->CastSpell(*spell, target);
}

std::vector<Creature*> ActiveConstructs(Player* bot)
{
    std::vector<Creature*> constructs =
        roomCreatures.Near(bot, {NPC_IGNIS_IRON_CONSTRUCT}, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS);
    std::erase_if(constructs, [](Creature* construct) { return !IsActivated(construct); });
    return constructs;
}

std::vector<Creature*> const& ConstructsSeen(Player* bot)
{
    return Once(tickViews.Of(bot, &Look).constructs, [bot] { return ActiveConstructs(bot); });
}

std::vector<Creature*> const& LitPatches(Player* bot)
{
    return Once(tickViews.Of(bot, &Look).patches,
                [bot]
                {
                    std::vector<Creature*> patches =
                        roomCreatures.Near(bot, {NPC_IGNIS_SCORCHED_GROUND}, ULDUAR_IGNIS_ROOM_SEARCH_RADIUS);
                    std::erase_if(patches, &IsInert);
                    return patches;
                });
}

bool IsActivated(Unit const* construct)
{
    return construct->IsAlive() && construct->GetEntry() == NPC_IGNIS_IRON_CONSTRUCT &&
           !construct->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && !construct->HasAura(SPELL_IGNIS_CONSTRUCT_INACTIVE);
}

bool IsMolten(Unit const* construct) { return construct->HasAura(SPELL_IGNIS_MOLTEN); }

bool IsBrittle(Unit const* construct)
{
    return HasEither(construct, SPELL_IGNIS_BRITTLE_10, SPELL_IGNIS_BRITTLE_25);
}

Position OnFloor(Player* bot, Point at, float searchZ, float fallbackZ)
{
    float const z = bot->GetMapWaterOrGroundLevel(at.x, at.y, searchZ);
    return Position(at.x, at.y, z > INVALID_HEIGHT ? z : fallbackZ);
}
}
