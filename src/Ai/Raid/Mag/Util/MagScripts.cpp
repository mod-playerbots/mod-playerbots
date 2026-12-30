/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AllSpellScript.h"
#include "DynamicObject.h"
#include "DynamicObjectScript.h"
#include "MagHelpers.h"
#include "Playerbots.h"

using namespace MagHelpers;

class MagtheridonSpellListenerScript : public AllSpellScript
{
public:
    MagtheridonSpellListenerScript() : AllSpellScript("MagtheridonSpellListenerScript") {}

    void OnSpellCast(
        Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster)
            return;

        switch (spellInfo->Id)
        {
            case Id(MagSpells::SPELL_QUAKE):
                HandleQuake(caster);
                break;
            case Id(MagSpells::SPELL_BLAST_NOVA):
                HandleBlastNova(caster);
                break;
            default:
                break;
        }
    }

private:
    // Quake delays Blast Nova.
    void HandleQuake(Unit* caster)
    {
        MagInstanceState& state = MagState(caster->GetInstanceId());
        if (state.blastNovaStartMs)
            state.blastNovaDelayMs += QUAKE_DELAY_MS;
    }

    // Cube clickers keep casting while they wait by their cubes, so this makes them cancel any cast
    // in progress when Blast Nova starts.
    void HandleBlastNova(Unit* caster)
    {
        Map::PlayerList const& players = caster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator it = players.begin(); it != players.end(); ++it)
        {
            Player* player = it->GetSource();
            if (!player || !player->IsAlive() || !IsCubeClicker(player))
                continue;

            if (!player->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                !player->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            {
                continue;
            }

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("magtheridon", BOT_STATE_COMBAT))
                continue;

            if (player->HasAura(Id(MagSpells::SPELL_SHADOW_GRASP)))
                continue;

            botAI->RequestSpellInterrupt();
        }
    }
};

// Not to be confused with the ceiling collapse at 30% HP, which is also called "Debris." This is
// for the small patches that fall every 20s after that and deal 87,500-112,500 damage on hit (!!!).
class MagtheridonDebrisDynamicObjectScript : public DynamicObjectScript
{
public:
    MagtheridonDebrisDynamicObjectScript() :
        DynamicObjectScript("MagtheridonDebrisDynamicObjectScript") {}

    void OnUpdate(DynamicObject* debris, uint32 /*diff*/) override
    {
        if (debris->GetSpellId() != Id(MagSpells::SPELL_DEBRIS_VISUAL))
            return;

        Map::PlayerList const& players = debris->GetMap()->GetPlayers();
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

            PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
            if (!botAI || !botAI->HasStrategy("magtheridon", BOT_STATE_COMBAT) ||
                debris->GetExactDist2d(player) > DEBRIS_CLEARANCE)
            {
                continue;
            }

            botAI->RequestSpellInterrupt();
        }
    }
};

void AddSC_MagtheridonBotScripts()
{
    new MagtheridonSpellListenerScript();
    new MagtheridonDebrisDynamicObjectScript();
}
