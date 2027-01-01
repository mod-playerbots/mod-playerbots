/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnCommon.h"
#include "AttackersValue.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "PlayerbotAIConfig.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"

namespace UldKologarn
{
namespace
{
constexpr float ROOM_LIST_RADIUS = 200.0f;

RaidTickViews<KologarnView> tickViews;
RaidCreatureList roomCreatures(Position(ULDUAR_KOLOGARN_WALKWAY_X_MAX, ULDUAR_KOLOGARN_WALKWAY_Y_MIDDLE),
                               ROOM_LIST_RADIUS,
                               {NPC_RIGHT_ARM, NPC_RUBBLE, NPC_KOLOGARN_EYEBEAM_LEFT, NPC_KOLOGARN_EYEBEAM_RIGHT});

bool MayAttack(Player* bot, Creature* creature)
{
    return creature->IsAlive() && bot->IsWithinDistInMap(creature, sPlayerbotAIConfig.SightDistance) &&
           AttackersValue::IsPossibleTarget(creature, bot);
}

KologarnView Look(Player* bot)
{
    KologarnView view;
    InstanceScript* instance = bot->GetInstanceScript();
    Creature* boss = instance ? instance->GetCreature(ULD_BOSS_KOLOGARN) : nullptr;
    if (!boss || boss->GetEntry() != NPC_KOLOGARN || !MayAttack(bot, boss))
        return view;

    view.kologarn = boss;
    view.engaged = boss->IsInCombat();
    for (Creature* creature : InRoom(bot, {NPC_RIGHT_ARM, NPC_RUBBLE}))
    {
        if (!MayAttack(bot, creature))
            continue;

        if (creature->GetEntry() == NPC_RUBBLE)
            view.rubble.push_back(creature);
        else if (!view.rightArm)
            view.rightArm = creature;
    }

    return view;
}
}

std::vector<Creature*> InRoom(Player* bot, std::vector<uint32> const& entries)
{
    return roomCreatures.All(bot, entries);
}

KologarnView const& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

bool Engaged(Player* bot) { return ViewOf(bot).engaged; }

bool RidesStoneGrip(Player* bot)
{
    return (bot->HasAura(SPELL_STONE_GRIP_RIDE_10) || bot->HasAura(SPELL_STONE_GRIP_RIDE_25)) && ViewOf(bot).kologarn;
}
}
