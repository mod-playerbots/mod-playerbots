
#include "RaidTocTriggers.h"
#include "Playerbots.h"
#include "SpellMgr.h"

bool TocChampionsChasedTrigger::IsActive()
{
        if (bot->GetMapId() != 649)
        return false;

    if (PlayerbotAI::IsTank(bot))
        return false;

    uint8 healthThreshold = 50;
    if (Map* map = bot->GetMap())
        if (map->IsHeroic())
            healthThreshold = 65;

    if (AI_VALUE2(uint8, "health", "self target") > healthThreshold)
        return false;

    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* attacker = botAI->GetUnit(guid);
        if (!attacker || !attacker->IsAlive() || attacker->IsPet())
            continue;

        if (attacker->GetVictim() != bot || attacker->GetExactDist2d(bot) >= 12.0f)
            continue;

        Creature* creature = attacker->ToCreature();
        if (!creature || creature->getClass() == CLASS_NONE)
            continue;

        return true;
    }

    return false;
}

bool TocTwinValkyrFightTrigger::IsActive()
{
        if (bot->GetMapId() != 649)
        return false;

    if (Map* map = bot->GetMap())
        if (!map->IsHeroic())
            return false;

    for (char const* name : {"fjola lightbane", "eydis darkbane"})
    {
        Unit* sister = AI_VALUE2(Unit*, "find target", name);
        if (sister && sister->IsAlive() && sister->IsInCombat())
            return true;
    }

    return false;
}

bool TocIcehowlChargeTrigger::IsActive()
{
    if (bot->GetMapId() != 649)
        return false;

    Unit* icehowl = AI_VALUE2(Unit*, "find target", "icehowl");
    if (!icehowl || !icehowl->IsAlive() || !icehowl->IsInCombat())
        return false;

    constexpr uint32 SPELL_FEROCIOUS_BUTT = 66770;

    if (bot->HasAura(SPELL_FEROCIOUS_BUTT))
        return true;

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
        {
            Player* member = itr->GetSource();
            if (member && member->IsAlive() && member->HasAura(SPELL_FEROCIOUS_BUTT))
                return true;
        }
    }

    return false;
}

bool TocAnubSubmergeTrigger::IsActive()
{
    if (bot->GetMapId() != 649)
        return false;

    Unit* anub = AI_VALUE2(Unit*, "find target", "anub'arak");
    if (!anub || !anub->IsAlive() || !anub->IsInCombat())
        return false;

    constexpr uint32 SPELL_SUBMERGE = 65981;
    return anub->HasAura(SPELL_SUBMERGE) || anub->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
}

bool TocJaraxxusAddsTrigger::IsActive()
{
    if (bot->GetMapId() != 649)
        return false;

    Unit* jaraxxus = AI_VALUE2(Unit*, "find target", "lord jaraxxus");
    if (!jaraxxus || !jaraxxus->IsAlive() || !jaraxxus->IsInCombat())
        return false;

    for (uint32 entry : {34825 /* Nether Portal */, 34813 /* Infernal Volcano */})
    {
        if (Unit* add = bot->FindNearestCreature(entry, 120.0f))
            if (add->IsAlive())
                return true;
    }

    return false;
}

bool TocJaraxxusNetherPowerTrigger::IsActive()
{
    if (bot->GetMapId() != 649)
        return false;

    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* jaraxxus = AI_VALUE2(Unit*, "find target", "lord jaraxxus");
    if (!jaraxxus || !jaraxxus->IsAlive() || !jaraxxus->IsInCombat())
        return false;

    constexpr uint32 SPELL_NETHER_POWER = 66228;
    uint32 const spellId = sSpellMgr->GetSpellIdForDifficulty(SPELL_NETHER_POWER, jaraxxus);
    if (Aura* aura = jaraxxus->GetAura(spellId ? spellId : SPELL_NETHER_POWER))
        return aura->GetStackAmount() >= 2;

    return false;
}

bool TocBurningBileTrigger::IsActive()
{
    if (bot->GetMapId() != 649)
        return false;

    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* dreadscale = AI_VALUE2(Unit*, "find target", "dreadscale");
    if (!dreadscale || !dreadscale->IsAlive() || !dreadscale->IsInCombat())
        return false;

    static constexpr uint32 SPELL_BURNING_BITE = 66879;
    return bot->HasAura(SPELL_BURNING_BITE);
}
