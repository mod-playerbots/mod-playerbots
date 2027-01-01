/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Common.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include <limits>

namespace UldXT002
{
const Position ULDUAR_XT002_SPAWN = Position(886.28f, -12.05f, 409.6f);
const Position ULDUAR_XT002_WALK_STOP = Position(883.63f, -12.64f, 409.8f);
const Position ULDUAR_XT002_MAINTANK_SPOT = Position(895.82f, -12.53954f, 409.68756f);
const Position ULDUAR_XT002_RANGED_SPOT = Position(866.0f, -12.5f, 409.8f);
const Position ULDUAR_XT002_SEARING_LIGHT_SPOT = Position(846.0f, -22.0f, 409.597f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_MELEE = Position(871.5199f, -42.04216f, 409.80377f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_SOUTH = Position(837.0746f, -41.01061f, 409.80362f);
const Position ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_NORTH = Position(837.0746f, 28.01061f, 409.811f);

namespace
{
constexpr float YARD_LIST_RADIUS = 180.0f;

RaidTickViews<XT002View> tickViews;
RaidCreatureList yardCreatures(ULDUAR_XT002_SPAWN, YARD_LIST_RADIUS,
                               {NPC_XT002, NPC_HEART_OF_DECONSTRUCTOR, PB_NPC_XT002_BOOMBOT, PB_NPC_XT002_VOID_ZONE});

Unit* FirstInYard(Player* bot, uint32 entry)
{
    std::vector<Creature*> const found = InYard(bot, {entry});
    return found.empty() ? nullptr : found.front();
}

XT002View Look(Player* bot)
{
    XT002View view;
    view.tank = PlayerbotAI::IsTank(bot);
    view.heal = PlayerbotAI::IsHeal(bot);
    view.melee = PlayerbotAI::IsMelee(bot);
    view.rangedDps = PlayerbotAI::IsRangedDps(bot);
    view.dps = IsRaidDpsBot(bot);
    view.bomb = bot->HasAura(BombSpell(bot));
    view.light = bot->HasAura(LightSpell(bot));

    PlayerbotAI* botAI = AiOf(bot);
    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "nearest npcs"))
        if (Unit* unit = botAI->GetUnit(guid); unit && unit->IsAlive())
            view.npcs.push_back(unit);

    view.xt002 = FirstInYard(bot, NPC_XT002);
    view.engaged = view.xt002 && view.xt002->IsInCombat();
    view.heartbreak = IsXT002HeartbreakActive(bot, view.xt002);

    Unit* heart = FirstInYard(bot, NPC_HEART_OF_DECONSTRUCTOR);
    if (heart && Selectable(heart) && heart->HasAura(SPELL_XT002_EXPOSED_HEART))
        view.heart = heart;

    return view;
}
}

XT002View& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

void ForgetView(Player* bot) { tickViews.Forget(bot); }

uint32 GetXT002HeartbreakSpellId(Player* bot)
{
    return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_HEARTBREAK, bot);
}

uint32 LightSpell(Player* bot) { return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_SEARING_LIGHT, bot); }

uint32 BombSpell(Player* bot) { return sSpellMgr->GetSpellIdForDifficulty(SPELL_XT002_GRAVITY_BOMB, bot); }

bool Submerged(Unit* xt002) { return xt002 && (!Selectable(xt002) || xt002->HasAura(SPELL_XT002_SUBMERGE)); }

bool Evading(Unit* unit) { return unit->IsCreature() && unit->ToCreature()->IsEvadingAttacks(); }

bool LeftItsPile(Unit* xt002, Unit* add)
{
    return !xt002 || add->GetExactDist2d(xt002) <= ULDUAR_XT002_ADD_LEASH_RADIUS;
}

Unit* NearestAdd(Player* bot, uint32 entry, float reach)
{
    XT002View const& view = ViewOf(bot);
    return NearestTo(bot, view.npcs,
                     [&](Unit* unit)
                     {
                         return unit->GetEntry() == entry && LeftItsPile(view.xt002, unit) &&
                                unit->GetExactDist2d(bot) <= reach;
                     });
}

std::vector<Creature*> InYard(Player* bot, std::vector<uint32> const& entries)
{
    return yardCreatures.Near(bot, entries, sPlayerbotAIConfig.SightDistance);
}

bool CreatureWithin(Player* bot, uint32 entry, float range)
{
    return std::ranges::any_of(yardCreatures.Near(bot, {entry}, range),
                               [&](Creature* creature) { return bot->IsWithinDist(creature, range); });
}

std::vector<Player*> const& BombCarriers(Player* bot)
{
    return Once(ViewOf(bot).bombCarriers,
                [bot]
                {
                    std::vector<Player*> carriers = LivingRaiders(bot);
                    std::erase_if(carriers,
                                  [bomb = BombSpell(bot)](Player* member) { return !member->HasAura(bomb); });
                    return carriers;
                });
}

std::vector<Point> Puddles(Player* bot, WorldObject const* from)
{
    std::vector<Point> puddles;
    for (Creature* puddle : yardCreatures.All(bot, {PB_NPC_XT002_VOID_ZONE}))
        if (from->IsWithinDist(puddle, ULDUAR_XT002_VOID_ZONE_SEARCH_RADIUS, false))
            puddles.push_back(At(puddle));

    return puddles;
}

std::vector<Point> HeartbreakPuddles(Player* bot, WorldObject const* from)
{
    return ViewOf(bot).heartbreak ? Puddles(bot, from) : std::vector<Point>();
}

std::vector<Point> OtherRaiders(Player* bot)
{
    std::vector<Point> others;
    for (Player* member : LivingRaiders(bot))
        if (member != bot)
            others.push_back(At(member));

    return others;
}

Point HeadingOf(RaidWalkAction& walker)
{
    WorldPosition const& to = walker.Booked().lastMoveShort;
    return {to.GetPositionX(), to.GetPositionY()};
}

float Room(std::vector<Point> const& taken, Point at)
{
    float room = std::numeric_limits<float>::max();
    for (Point const& other : taken)
        room = std::min(room, Distance(other, at));

    return room;
}

float DistanceToLane(Point puddle, Point from, Point to)
{
    Point const run{to.x - from.x, to.y - from.y};
    float const lengthSq = run.x * run.x + run.y * run.y;
    float const along =
        lengthSq > 0.0f
            ? std::clamp(((puddle.x - from.x) * run.x + (puddle.y - from.y) * run.y) / lengthSq, 0.0f, 1.0f)
            : 0.0f;
    return Distance(puddle, {from.x + run.x * along, from.y + run.y * along});
}

float LaneRoom(std::vector<Point> const& puddles, Point from, Point to, float most)
{
    float room = most;
    for (Point const& puddle : puddles)
        room = std::min(room, DistanceToLane(puddle, from, to));

    return room;
}
}
