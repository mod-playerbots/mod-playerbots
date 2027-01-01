/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisTargets.h"
#include "Creature.h"
#include "IgnisKite.h"
#include "SpellAuras.h"
#include <algorithm>
#include <unordered_map>

namespace UldIgnis
{
namespace
{
int32 BrittleTimeLeft(Unit* construct)
{
    Aura* aura = construct->GetAura(SPELL_IGNIS_BRITTLE_10);
    if (!aura)
        aura = construct->GetAura(SPELL_IGNIS_BRITTLE_25);

    return aura ? aura->GetDuration() : 0;
}
}

Unit* BrittlePick(Player* bot)
{
    if (PlayerbotAI::IsTank(bot) || !Engaged(bot))
        return nullptr;

    Creature* construct = Lowest(
        ConstructsSeen(bot), [](Creature* active) { return IsBrittle(active); },
        [](Creature* active) { return active->GetGUID(); });
    bool const mayHit = construct && (PlayerbotAI::IsRanged(bot) ||
                                      BrittleTimeLeft(construct) <= ULDUAR_IGNIS_BRITTLE_MELEE_FALLBACK_MS);
    return mayHit ? construct : nullptr;
}

bool ShatterBrittle(RaidTankAction& act, Player* bot)
{
    Unit* construct = BrittlePick(bot);
    if (!construct)
        return false;

    if (CurrentTargetOf(bot) != construct)
        return act.Attack(construct);

    static std::unordered_map<uint8, std::vector<std::string>> const burstSpells = {
        {CLASS_MAGE, {"pyroblast", "frostbolt"}},
        {CLASS_HUNTER, {"chimera shot", "aimed shot"}},
        {CLASS_WARLOCK, {"chaos bolt", "shadow bolt"}},
        {CLASS_PRIEST, {"mind blast"}},
        {CLASS_DRUID, {"starfire"}},
        {CLASS_SHAMAN, {"lava burst"}},
    };
    auto const spells = burstSpells.find(bot->getClass());
    return spells != burstSpells.end() && CastFirst(bot, spells->second, construct);
}

Unit* BossPick(Player* bot)
{
    IgnisView const& view = ViewOf(bot);
    return view.engaged && !HeldConstruct(bot) && CurrentTargetOf(bot) != view.boss && !BrittlePick(bot) ? view.boss
                                                                                                         : nullptr;
}

bool AttackBoss(RaidTankAction& act, Player* bot)
{
    Unit* boss = BossPick(bot);
    return boss && act.Attack(boss);
}

Player* SlagPotPatient(Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot) || !Engaged(bot))
        return nullptr;

    std::vector<Player*> const raiders = Raiders(bot);
    auto const victim = std::ranges::find_if(
        raiders, [](Player* member)
        { return member->IsAlive() && HasEither(member, SPELL_IGNIS_SLAG_POT_10, SPELL_IGNIS_SLAG_POT_25); });
    return victim != raiders.end() && (*victim)->GetHealthPct() < ULDUAR_IGNIS_SLAG_POT_HEAL_HP_PCT ? *victim : nullptr;
}

bool HealSlagPot(Player* bot)
{
    static std::vector<std::string> const directHeals = {
        "greater heal",         "flash heal",       "penance",
        "healing touch",        "nourish",          "regrowth",
        "holy light",           "flash of light",   "holy shock",
        "greater healing wave", "healing wave",     "riptide",
    };
    Player* victim = SlagPotPatient(bot);
    return victim && CastFirst(bot, directHeals, victim);
}
}
