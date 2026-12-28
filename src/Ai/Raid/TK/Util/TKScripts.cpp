/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AllCreatureScript.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "Timer.h"
#include "TKHelpers.h"
#include "UnitScript.h"
#include <list>
#include <vector>

using namespace TkHelpers;

class VoidReaverArcaneOrbSpellListenerScript : public AllSpellScript
{
public:
    VoidReaverArcaneOrbSpellListenerScript()
        : AllSpellScript("VoidReaverArcaneOrbSpellListenerScript") {}

    void OnSpellCast(
        Spell* spell, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (!caster || spellInfo->Id != Id(TkSpells::SPELL_ARCANE_ORB))
            return;

        std::list<TargetInfo> const& targets = *spell->GetUniqueTargetInfo();
        if (targets.empty())
            return;

        Player* target = ObjectAccessor::GetPlayer(*caster, targets.front().targetGUID);
        if (!target)
            return;

        auto& orbs = TkState(caster->GetInstanceId()).voidReaverArcaneOrbs;
        uint32 const now = getMSTime();

        ArcaneOrbData orbData;
        orbData.destination = target->GetPosition();
        orbData.castMs = now;

        orbs.push_back(orbData);

        std::erase_if(orbs, [now](ArcaneOrbData const& orb)
        {
            return getMSTimeDiff(orb.castMs, now) > ARCANE_ORB_DURATION_MS;
        });
    }
};

// Records when Thaladred engages so that the raid knows when to stop waiting for him in phase 1.
// Also, when he picks a nearby bot, this interrupts its cast so that it can run right away. Players
// can do that too because he emotes who he is after. Bots farther away have time to finish. This
// happens only when he changes targets, or else a kiting bot would never get a cast off.
class ThaladredTargetChangeCreatureScript : public AllCreatureScript
{
public:
    ThaladredTargetChangeCreatureScript()
        : AllCreatureScript("ThaladredTargetChangeCreatureScript") {}

    void OnAllCreatureUpdate(Creature* creature, uint32 /*diff*/) override
    {
        if (creature->GetEntry() != Id(TkNpcs::NPC_THALADRED_THE_DARKENER))
            return;

        Unit* victim = creature->GetVictim();
        ObjectGuid const targetGuid = victim ? victim->GetGUID() : ObjectGuid::Empty;
        TkInstanceState& state = TkState(creature->GetInstanceId());
        if (targetGuid == state.thaladredTarget)
            return;

        state.thaladredTarget = targetGuid;
        EncounterHelpers::EmplaceIfUnset(state.thaladredEngagedMs, getMSTime());

        Player* target = victim ? victim->ToPlayer() : nullptr;
        if (!target || creature->GetExactDist2d(target) >= THALADRED_SILENCE_CLEARANCE)
            return;

        if (!target->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
            !target->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        {
            return;
        }

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(target);
        if (!botAI || !botAI->HasStrategy("tempestkeep", BOT_STATE_COMBAT))
            return;

        if (ShouldKiteThaladred(target, GetTkBoss(target, TkBosses::DATA_KAELTHAS_SUNSTRIDER)))
            botAI->RequestSpellInterrupt();
    }
};

// Record when Kael casts Gravity Lapse. Bots hold DPS cooldowns from his 50% health scene until the
// first Gravity Lapse ends. In the few seconds between the two, no aura or unit state tells them
// that the first one is still to come.
class KaelthasGravityLapseSpellListenerScript : public AllSpellScript
{
public:
    KaelthasGravityLapseSpellListenerScript()
        : AllSpellScript("KaelthasGravityLapseSpellListenerScript") {}

    void OnSpellCast(
        Spell* /*spell*/, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        if (caster && spellInfo->Id == Id(TkSpells::SPELL_GRAVITY_LAPSE))
            TkState(caster->GetInstanceId()).kaelthasGravityLapseMs = getMSTime();
    }
};

// Interrupt a bot's cast when Gravity Lapse ends. Without this, the bot hangs in the air until the
// cast is finished, while players have their casts interrupted and fall immediately.
class KaelthasGravityLapseEndUnitScript : public UnitScript
{
public:
    KaelthasGravityLapseEndUnitScript()
        : UnitScript("KaelthasGravityLapseEndUnitScript", true, { UNITHOOK_ON_AURA_REMOVE }) {}

    void OnAuraRemove(Unit* unit, AuraApplication* aurApp, AuraRemoveMode /*mode*/) override
    {
        if (aurApp->GetBase()->GetId() != Id(TkSpells::SPELL_GRAVITY_LAPSE_AURA))
            return;

        Player* player = unit->ToPlayer();
        if (!player || !player->IsFlying())
            return;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(player);
        if (botAI && botAI->HasStrategy("tempestkeep", BOT_STATE_COMBAT))
            botAI->RequestSpellInterrupt();
    }
};

void AddSC_TempestKeepBotScripts()
{
    new VoidReaverArcaneOrbSpellListenerScript();
    new ThaladredTargetChangeCreatureScript();
    new KaelthasGravityLapseSpellListenerScript();
    new KaelthasGravityLapseEndUnitScript();
}
