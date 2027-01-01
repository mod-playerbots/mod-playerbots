/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaRoots.h"
#include "Creature.h"
#include "FreyaHazards.h"
#include "Playerbots.h"
#include "Spell.h"

namespace UldFreya
{
namespace
{
constexpr float ULDUAR_FREYA_IRON_ROOTS_SEARCH_RADIUS = 10.0f;
constexpr float ULDUAR_FREYA_ROOTED_BEAM_RADIUS = 6.0f;
constexpr float ULDUAR_FREYA_HAND_OF_FREEDOM_RANGE = 30.0f;

std::vector<Position> HazardsUnder(Player* bot, Player* rooted)
{
    std::vector<Position> under;
    for (auto const& [bomb, keep] :
         Bombs(bot, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS, rooted))
        under.push_back(bomb);

    for (Creature* beam : SunBeams(bot))
        if (rooted->GetExactDist2d(beam) < ULDUAR_FREYA_ROOTED_BEAM_RADIUS)
            under.push_back(beam->GetPosition());

    return under;
}

bool BlinkOut(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    uint32 const blink = AI_VALUE2(uint32, "spell id", "blink");
    if (!blink || bot->GetSpellHistory()->HasCooldown(blink))
        return false;

    bot->InterruptNonMeleeSpells(false);
    Point middle;
    std::vector<Position> const under = HazardsUnder(bot, bot);
    for (Position const& hazard : under)
        middle = {middle.x + hazard.GetPositionX() / under.size(), middle.y + hazard.GetPositionY() / under.size()};

    if (Distance(middle, At(bot)) > CONTACT_DISTANCE)
        bot->SetOrientation(Bearing(middle, At(bot)));

    return AiOf(bot)->CastSpell("blink", bot);
}
}

bool Rooted(Player* player)
{
    return player->HasAura(SPELL_IRON_ROOTS_DAMAGE_10) || player->HasAura(SPELL_IRON_ROOTS_DAMAGE_25) ||
           player->HasAura(SPELL_IRON_ROOTS_FREYA_DAMAGE_10) || player->HasAura(SPELL_IRON_ROOTS_FREYA_DAMAGE_25);
}

bool BreakRoots(RaidTankAction& act, Player* bot)
{
    if (!Rooted(bot))
        return false;

    Creature* root = bot->FindNearestCreature(NPC_FREYA_STRENGTHENED_IRON_ROOTS, ULDUAR_FREYA_IRON_ROOTS_SEARCH_RADIUS);
    if (!root)
        root = bot->FindNearestCreature(NPC_FREYA_IRON_ROOTS, ULDUAR_FREYA_IRON_ROOTS_SEARCH_RADIUS);

    if (!root || !root->IsAlive())
        return false;

    if (ViewOf(bot).dps && !ChannelsArmy(bot) && !HazardsUnder(bot, bot).empty())
    {
        Spell const* cast = nullptr;
        for (CurrentSpellTypes slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL})
            if (!cast)
                cast = bot->GetCurrentSpell(slot);

        if (cast && cast->m_targets.GetUnitTargetGUID() != root->GetGUID())
            bot->InterruptNonMeleeSpells(false);
    }

    return act.Attack(root);
}

Player* AllyToFree(Player* bot)
{
    if (!ViewOf(bot).freya)
        return nullptr;

    if (bot->getClass() == CLASS_MAGE)
        return Rooted(bot) && !HazardsUnder(bot, bot).empty() ? bot : nullptr;

    if (bot->getClass() != CLASS_PALADIN)
        return nullptr;

    return Lowest(
        LivingRaiders(bot),
        [bot](Player* member)
        {
            return Rooted(member) && bot->GetExactDist2d(member) <= ULDUAR_FREYA_HAND_OF_FREEDOM_RANGE &&
                   bot->IsWithinLOSInMap(member);
        },
        [bot](Player* member) { return std::pair(HazardsUnder(bot, member).empty(), bot->GetExactDist2d(member)); });
}

bool FreeAlly(Player* bot)
{
    Player* ally = AllyToFree(bot);
    if (!ally)
        return false;

    if (bot->getClass() == CLASS_MAGE)
        return BlinkOut(bot);

    return AiOf(bot)->CanCastSpell("hand of freedom", ally) && AiOf(bot)->CastSpell("hand of freedom", ally);
}
}
