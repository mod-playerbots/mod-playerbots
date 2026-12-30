/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AllSpellScript.h"
#include "BTHelpers.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"

using namespace BtHelpers;
using namespace EncounterHelpers;

namespace
{

bool CanInterrupt(Player* player, Unit* unit)
{
    if (!player || !unit)
        return false;

    uint32 interrupt = 0;
    switch (player->getClass())
    {
        case CLASS_MAGE:
            interrupt = Id(BtSpells::SPELL_COUNTERSPELL);
            break;
        case CLASS_SHAMAN:
            interrupt = Id(BtSpells::SPELL_WIND_SHEAR);
            break;
        case CLASS_WARLOCK:
            return GetReadySpellLock(player->GetPet(), unit) != 0;
        default:
            return false;
    }

    if (!player->HasSpell(interrupt) || player->GetSpellHistory()->HasCooldown(interrupt))
        return false;

    return IsInSpellReach(player, unit, interrupt) && player->IsWithinLOSInMap(unit);
}

} // end anonymous namespace

// A volcano appears under a random player and erupts at once. A bot mid-cast where it will burn
// stops the cast so it can move out.
class SupremusVolcanicEruptionSpellListenerScript : public AllSpellScript
{
public:
    SupremusVolcanicEruptionSpellListenerScript()
        : AllSpellScript("SupremusVolcanicEruptionSpellListenerScript") {}

    void OnSpellCast(
        Spell* spell, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_VOLCANIC_ERUPTION))
            return;

        Unit* target = spell->m_targets.GetUnitTarget();
        if (!target)
            return;

        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive() ||
                player->GetExactDist2d(target) >= SUPREMUS_VOLCANO_HAZARD_RADIUS)
            {
                continue;
            }

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("blacktemple", BOT_STATE_COMBAT))
                continue;

            botAI->RequestSpellInterrupt();
        }
    }
};

// Molten Flame drops a new patch of fire every 0.5s. A bot mid-cast within the clearance around a
// new patch stops the cast so it can step out.
class SupremusMoltenFlameSpellListenerScript : public AllSpellScript
{
public:
    SupremusMoltenFlameSpellListenerScript()
        : AllSpellScript("SupremusMoltenFlameSpellListenerScript") {}

    void OnSpellCast(
        Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_MOLTEN_FLAME_PATCH))
            return;

        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            // The patch appears under its caster, an invisible stalker.
            Player* player = it->GetSource();
            if (!player || !player->IsAlive() ||
                player->GetExactDist2d(caster) >= SUPREMUS_MOLTEN_FLAME_CLEARANCE)
            {
                continue;
            }

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("blacktemple", BOT_STATE_COMBAT))
                continue;

            botAI->RequestSpellInterrupt();
        }
    }
};

// A mage mid-cast when Essence of Desire gains Rune Shield stops the cast to steal the shield.
class ReliquaryOfSoulsRuneShieldSpellListenerScript : public AllSpellScript
{
public:
    ReliquaryOfSoulsRuneShieldSpellListenerScript()
        : AllSpellScript("ReliquaryOfSoulsRuneShieldSpellListenerScript") {}

    void OnSpellCast(
        Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_RUNE_SHIELD))
            return;

        uint32 const spellsteal = Id(BtSpells::SPELL_SPELLSTEAL);
        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive() || player->getClass() != CLASS_MAGE ||
                !IsInSpellReach(player, caster, spellsteal))
            {
                continue;
            }

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("blacktemple", BOT_STATE_COMBAT))
                continue;

            // A stolen Rune Shield can still be up when the next is cast.
            if (!player->HasSpell(spellsteal) ||
                player->GetSpellHistory()->HasCooldown(spellsteal) ||
                player->HasAura(Id(BtSpells::SPELL_RUNE_SHIELD)))
            {
                continue;
            }

            botAI->RequestSpellInterrupt();
        }
    }
};

// A player teleported by Fatal Attraction keeps casting, so a bot mid-cast stops the cast to run.
class MotherShahrazFatalAttractionSpellListenerScript : public AllSpellScript
{
public:
    MotherShahrazFatalAttractionSpellListenerScript()
        : AllSpellScript("MotherShahrazFatalAttractionSpellListenerScript") {}

    void OnSpellCast(
        Spell* spell, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_FATAL_ATTRACTION))
            return;

        Unit* target = spell->m_targets.GetUnitTarget();
        Player* player = target ? target->ToPlayer() : nullptr;
        if (!player || !player->GetCurrentSpell(CURRENT_GENERIC_SPELL))
            return;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
        if (!botAI || !botAI->HasStrategy("blacktemple", BOT_STATE_COMBAT))
            return;

        botAI->RequestSpellInterrupt();
    }
};

// During a period when melee cannot interrupt Malande (see ShouldRangedInterruptCircleOfHealing),
// ranged that can interrupt Lady Malande's Circle of Healing stop their own casts to do it.
class IllidariCouncilCircleOfHealingSpellListenerScript : public AllSpellScript
{
public:
    IllidariCouncilCircleOfHealingSpellListenerScript()
        : AllSpellScript("IllidariCouncilCircleOfHealingSpellListenerScript") {}

    void OnSpellPrepare(Spell* spell, Unit* caster, SpellInfo const* spellInfo) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_MALANDE_CIRCLE_OF_HEALING) ||
            caster->GetEntry() != Id(BtNpcs::NPC_LADY_MALANDE))
        {
            return;
        }

        if (!ShouldRangedInterruptCircleOfHealing(
                caster,
                caster->FindNearestCreature(
                    Id(BtNpcs::NPC_GATHIOS_THE_SHATTERER), COUNCIL_MEMBER_SEARCH_RADIUS),
                caster->FindNearestCreature(
                    Id(BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR), COUNCIL_MEMBER_SEARCH_RADIUS)))
        {
            return;
        }

        int32 const latestCastEnd = spell->GetCastTime() - CIRCLE_OF_HEALING_CASTER_MARGIN_MS;
        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive())
                continue;

            Spell* ownCast = player->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            if (!ownCast || ownCast->getState() != SPELL_STATE_PREPARING ||
                ownCast->GetCastTimeRemaining() <= latestCastEnd)
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("blacktemple", BOT_STATE_COMBAT) ||
                !PlayerbotAI::IsRangedDps(player) || IsZerevorMageTank(player) ||
                !CanInterrupt(player, caster))
            {
                continue;
            }

            botAI->RequestSpellInterrupt();
        }
    }
};

// The mechanic tracker records phase changes with an action, and no actions run while the bot is
// casting. Therefore, record Demon Form at the transformation and count the phase from there.
class IllidanStormrageDemonTransformSpellListenerScript : public AllSpellScript
{
public:
    IllidanStormrageDemonTransformSpellListenerScript()
        : AllSpellScript("IllidanStormrageDemonTransformSpellListenerScript") {}

    void OnSpellCast(
        Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(BtSpells::SPELL_DEMON_TRANSFORM_1) ||
            caster->GetEntry() != Id(BtNpcs::NPC_ILLIDAN_STORMRAGE))
        {
            return;
        }

        // Only where the tracker already keeps state, so a raid without bots leaves none.
        if (FindBtState(caster->GetInstanceId()))
            RecordIllidanPhase(caster->GetInstanceId(), IllidanPhase::Demon);
    }
};

void AddSC_BlackTempleBotScripts()
{
    new SupremusVolcanicEruptionSpellListenerScript();
    new SupremusMoltenFlameSpellListenerScript();
    new ReliquaryOfSoulsRuneShieldSpellListenerScript();
    new MotherShahrazFatalAttractionSpellListenerScript();
    new IllidariCouncilCircleOfHealingSpellListenerScript();
    new IllidanStormrageDemonTransformSpellListenerScript();
}
