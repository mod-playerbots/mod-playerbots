/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AllCreatureScript.h"
#include "HyjalHelpers.h"
#include "Player.h"
#include "Playerbots.h"
#include "ScriptMgr.h"
#include "Spell.h"

using namespace HyjalHelpers;

namespace
{

Player* GetTargetedPlayer(Spell* spell)
{
    if (!spell)
        return nullptr;

    if (Unit* unitTarget = spell->m_targets.GetUnitTarget())
        return unitTarget->ToPlayer();

    return nullptr;
}

} // end anonymous namespace

// Inferno (31299) summons a Towering Infernal where its target stands when the 3.5s cast ends. A
// bot that is the target stops casting, so it can run to an Infernal position right away.
class AnetheronInfernoSpellListenerScript : public AllSpellScript
{
public:
    AnetheronInfernoSpellListenerScript() :
        AllSpellScript("AnetheronInfernoSpellListenerScript") {}

    void OnSpellPrepare(Spell* spell, Unit* /*caster*/, SpellInfo const* spellInfo) override
    {
        if (spellInfo->Id != Id(HyjalSpells::SPELL_INFERNO))
            return;

        Player* target = GetTargetedPlayer(spell);
        if (!target)
            return;

        if (!target->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
            !target->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        {
            return;
        }

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(target);
        if (!botAI || !botAI->HasStrategy("hyjal", BOT_STATE_COMBAT))
            return;

        botAI->RequestSpellInterrupt();
    }
};

// Air Burst (32014) is a 1.7s cast. Bots that have to move away from Archimonde's tank stop
// casting as it begins, so they can move right away.
class ArchimondeAirBurstSpellListenerScript : public AllSpellScript
{
public:
    ArchimondeAirBurstSpellListenerScript() :
        AllSpellScript("ArchimondeAirBurstSpellListenerScript") {}

    void OnSpellPrepare(Spell* spell, Unit* caster, SpellInfo const* spellInfo) override
    {
        if (!caster || spellInfo->Id != Id(HyjalSpells::SPELL_AIR_BURST))
            return;

        Player* target = GetTargetedPlayer(spell);
        if (!target)
            return;

        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive())
                continue;

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            if (!ShouldMoveFromAirBurst(player, caster, target))
                continue;

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("hyjal", BOT_STATE_COMBAT))
                continue;

            botAI->RequestSpellInterrupt();
        }
    }
};

// A Doomfire Spirit teleports up to 8 yd every 1.6s, and the Doomfire follows it and adds to its
// trail every second. Bots within DOOMFIRE_CLEARANCE of the Doomfire stop casting, so they can get
// out of its way. This hook reads the Doomfire, because it's at the front of the visible fire
// trail. Real players can't see the spirit, so keying off it would be a cheat.
class ArchimondeDoomfireTrailCreatureScript : public AllCreatureScript
{
public:
    ArchimondeDoomfireTrailCreatureScript()
        : AllCreatureScript("ArchimondeDoomfireTrailCreatureScript") {}

    void OnAllCreatureUpdate(Creature* creature, uint32 /*diff*/) override
    {
        if (creature->GetEntry() != Id(HyjalNpcs::NPC_DOOMFIRE))
            return;

        Map::PlayerList const& players = creature->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive())
                continue;

            if (creature->GetExactDist2d(player) > DOOMFIRE_CLEARANCE)
                continue;

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("hyjal", BOT_STATE_COMBAT))
                continue;

            botAI->RequestSpellInterrupt();
        }
    }
};

void AddSC_HyjalBotScripts()
{
    new AnetheronInfernoSpellListenerScript();
    new ArchimondeAirBurstSpellListenerScript();
    new ArchimondeDoomfireTrailCreatureScript();
}
