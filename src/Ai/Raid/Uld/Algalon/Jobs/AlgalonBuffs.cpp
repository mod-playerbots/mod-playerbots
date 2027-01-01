/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBuffs.h"
#include "AlgalonHealing.h"
#include "Creature.h"
#include "PaladinBlessingHelper.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <iterator>
#include <string_view>
#include <tuple>
#include <vector>

namespace UldAlgalon
{
namespace
{
bool JudgedByOther(Creature* boss, uint32 judgement, ObjectGuid const& judge)
{
    auto const range = boss->GetAppliedAuras().equal_range(judgement);
    return std::any_of(range.first, range.second,
                       [&](auto const& applied) { return applied.second->GetBase()->GetCasterGUID() != judge; });
}

struct RaidBuff
{
    uint8 playerClass;
    char const* spell;
    uint32 single;
    uint32 group;
};

constexpr RaidBuff RAID_BUFFS[] = {
    {CLASS_PALADIN, "blessing of kings", SPELL_ALGALON_BLESSING_OF_KINGS, SPELL_ALGALON_GREATER_BLESSING_OF_KINGS},
    {CLASS_PRIEST, "power word: fortitude", SPELL_ALGALON_POWER_WORD_FORTITUDE, SPELL_ALGALON_PRAYER_OF_FORTITUDE},
    {CLASS_DRUID, "mark of the wild", SPELL_ALGALON_MARK_OF_THE_WILD, SPELL_ALGALON_GIFT_OF_THE_WILD},
};

bool Wears(Player* member, RaidBuff const& buff)
{
    auto const& auras = member->GetAppliedAuras();
    return std::any_of(auras.begin(), auras.end(),
                       [&buff](auto const& applied)
                       {
                           uint32 const first = sSpellMgr->GetFirstSpellInChain(applied.first);
                           return first == buff.single || first == buff.group;
                       });
}

bool BlessedBy(Player* member, Player* paladin)
{
    auto const& auras = member->GetAppliedAuras();
    return std::any_of(auras.begin(), auras.end(),
                       [paladin](auto const& applied)
                       {
                           return ai::blessing::CategoryOfSpell(applied.first) != ai::blessing::BASE_NONE &&
                                  applied.second->GetBase()->GetCasterGUID() == paladin->GetGUID();
                       });
}

uint32 RebuffSpell(AlgalonEncounterState const& state, Player* caster, Player* target, RaidBuff const& buff)
{
    if (caster->getClass() != buff.playerClass || !CanStayOut(caster) || PlayerbotAI::IsTank(caster) ||
        state.finisher == caster->GetGUID() || state.finishHelp.count(caster->GetGUID()))
        return 0;

    uint32 const spellId = SpellIdOf(caster, buff.spell);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !CanPay(caster, info) || info->CheckShapeshift(caster->GetShapeshiftForm()) != SPELL_CAST_OK ||
        !caster->IsWithinDistInMap(target, info->GetMaxRange(true, caster)) || !caster->IsWithinLOSInMap(target))
        return 0;

    return buff.playerClass == CLASS_PALADIN && BlessedBy(target, caster) ? 0 : spellId;
}

std::string_view WaterTotemOf(Player* shaman)
{
    if (shaman->getClass() != CLASS_SHAMAN || !SpellIdOf(shaman, "fire resistance totem"))
        return {};

    for (char const* water : {"mana spring", "healing stream", "cleansing"})
        if (AiOf(shaman)->HasStrategy(water, BOT_STATE_COMBAT))
            return water;

    return {};
}
}

void TrackRevived(Group* group, AlgalonEncounterState& state)
{
    for (Player* member : Members(group))
    {
        if (!member->IsInWorld() || member->GetMapId() != ULDUAR_MAP_ID)
            continue;

        ObjectGuid const guid = member->GetGUID();
        if (!member->IsAlive())
        {
            state.fallen.insert(guid);
            state.revived.erase(guid);
        }
        else if (state.fallen.erase(guid))
            state.revived.insert(guid);
    }
}

AlgalonRebuff GetAlgalonRebuff(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    Group* group = bot->GetGroup();
    RaidBuff const* buff = std::find_if(std::begin(RAID_BUFFS), std::end(RAID_BUFFS),
                                        [bot](RaidBuff const& entry) { return entry.playerClass == bot->getClass(); });
    if (!state || !group || state->revived.empty() || state->bigBangCasting || buff == std::end(RAID_BUFFS))
        return {};

    auto const rank = [](Player* caster)
    { return std::make_tuple(IsAlgalonTankHealer(caster), PlayerbotAI::IsHeal(caster), caster->GetGUID()); };
    for (ObjectGuid const& guid : state->revived)
    {
        Player* target = FindGroupMember(group, guid);
        if (!CanStayOut(target) || Wears(target, *buff))
            continue;

        uint32 const spellId = RebuffSpell(*state, bot, target, *buff);
        auto const able = [&](Player* caster) { return RebuffSpell(*state, caster, target, *buff) != 0; };
        if (spellId && Lowest(Members(group), able, rank) == bot && AiOf(bot)->CanCastSpell(spellId, target))
            return {target, spellId};
    }

    return {};
}

bool CastRebuff(Player* bot)
{
    AlgalonRebuff const rebuff = GetAlgalonRebuff(bot);
    return rebuff && AiOf(bot)->CastSpell(rebuff.spellId, rebuff.target);
}

Player* ElectShadowAuraPaladin(Group* group, ObjectGuid const& current)
{
    auto const able = [](Player* member)
    {
        return member->getClass() == CLASS_PALADIN && member->HasActiveSpell(SPELL_ALGALON_AURA_MASTERY) &&
               SpellIdOf(member, "shadow resistance aura");
    };
    auto const rank = [&current](Player* paladin)
    {
        bool const held = paladin->GetGUID() == current;
        bool const ready = !paladin->GetSpellHistory()->HasCooldown(SPELL_ALGALON_AURA_MASTERY);
        bool const keeps = held && (ready || paladin->HasAura(SPELL_ALGALON_AURA_MASTERY));
        return std::make_tuple(!keeps, !ready, !held, paladin->GetGUID());
    };
    return Lowest(Fighters(group), able, rank);
}

Player* ElectFireTotemShaman(Group* group, ObjectGuid const& current)
{
    auto const sharesWater = [group](Player* shaman)
    {
        std::string_view const water = WaterTotemOf(shaman);
        return !water.empty() && Lowest(Fighters(group), [&](Player* other)
                                        { return other != shaman && WaterTotemOf(other) == water; }, ByGuid);
    };
    auto const rank = [&current](Player* shaman)
    { return std::make_tuple(shaman->GetGUID() != current, PlayerbotAI::IsHeal(shaman), shaman->GetGUID()); };
    return Lowest(Fighters(group), sharesWater, rank);
}

Player* ElectLightJudge(Group* group, Creature* boss, ObjectGuid const& current)
{
    std::vector<Player*> judges;
    for (Player* member : Fighters(group))
    {
        if (member->getClass() != CLASS_PALADIN || !IsBot(member))
            continue;

        if (PlayerbotAI::IsHeal(member))
            return nullptr;

        if (SpellIdOf(member, "judgement of light"))
            judges.push_back(member);
    }

    auto const rank = [&current](Player* judge)
    { return std::make_tuple(judge->GetGUID() != current, PlayerbotAI::IsTank(judge), judge->GetGUID()); };
    Player* best = Lowest(judges, Always, rank);
    if (!best || JudgedByOther(boss, SPELL_ALGALON_JUDGEMENT_OF_LIGHT, best->GetGUID()))
        return nullptr;

    return judges.size() > 1 || JudgedByOther(boss, SPELL_ALGALON_JUDGEMENT_OF_WISDOM, best->GetGUID()) ? best
                                                                                                       : nullptr;
}

bool HoldsShadowAura(Player* bot)
{
    return AlgalonInPhaseOne(bot) && HasJob<&AlgalonEncounterState::shadowAuraPaladin>(bot);
}

bool IsAlgalonShadowAuraDue(Player* bot)
{
    return HoldsShadowAura(bot) && !AiOf(bot)->HasAura("shadow resistance aura", bot, false, true) &&
           AiOf(bot)->CanCastSpell("shadow resistance aura", bot);
}

bool IsAlgalonFireTotemDue(Player* bot)
{
    return HasJob<&AlgalonEncounterState::fireTotemShaman>(bot) && !IsAlgalonPhased(bot) &&
           !AlgalonBigBangCasting(bot) &&
           !AiOf(bot)->GetAiObjectContext()->GetValue<bool>("has totem", "fire resistance totem")->Get() &&
           AiOf(bot)->CanCastSpell("fire resistance totem", bot);
}

bool RaiseFireTotem(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    // other shamans read this totem bar to see which water buff they have to bring
    botAI->DoSpecificAction("set fire resistance totem", Event(), true);
    return botAI->CastSpell("fire resistance totem", bot);
}

bool IsAlgalonLightJudgeDue(Player* bot)
{
    Creature* boss =
        HasJob<&AlgalonEncounterState::lightJudge>(bot) && !IsAlgalonPhased(bot) ? FindAlgalon(bot) : nullptr;
    return boss && AiOf(bot)->CanCastSpell("judgement of light", boss);
}
}
