/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironTanks.h"

#include <algorithm>

#include "AiObjectContext.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "MimironState.h"
#include "MimironTargets.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "RtiTargetValue.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
bool IsMimironBombTank(PlayerbotAI* botAI, Player* bot)
{
    return botAI && bot && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && IsMimironPhase3(botAI) &&
           !IsMimironPhase4(bot);
}

Unit* GetMimironBombBotToTaunt(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironBombTank(botAI, bot))
        return nullptr;

    Unit* pick = nullptr;
    float pickApproach = 0.0f;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_BOMB_BOT ||
            ServerFacade::instance().GetChaseTarget(unit) == bot ||
            !bot->IsWithinDistInMap(unit, ULDUAR_MIMIRON_TAUNT_RANGE))
            continue;

        float const approach = GetMimironBombBotApproach(bot, unit);
        if (!pick || approach < pickApproach)
        {
            pick = unit;
            pickApproach = approach;
        }
    }

    return pick;
}

bool IsMimironJunkBotHolder(PlayerbotAI* botAI, Player* bot)
{
    return botAI && bot && !bot->GetMap()->Is25ManRaid() && PlayerbotAI::IsMainTank(bot) &&
           IsMimironPhase3(botAI) && !IsMimironPhase4(bot);
}

Unit* GetMimironJunkBotHoldTarget(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironJunkBotHolder(botAI, bot))
        return nullptr;

    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* const current = AI_VALUE(Unit*, "current target");
    Unit* pick = nullptr;
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets no los"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetEntry() != NPC_JUNK_BOT || unit->GetVictim() != bot)
            continue;

        if (unit == current)
            return unit;

        if (!pick || bot->GetExactDist2d(unit) < bot->GetExactDist2d(pick))
            pick = unit;
    }

    return pick ? pick : GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
}

Unit* GetMimironJunkBotTaunt(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironJunkBotHolder(botAI, bot))
        return nullptr;

    auto const tauntable = [bot](Unit* unit)
    {
        return unit && unit->IsAlive() && unit->GetVictim() != bot && !unit->HasAuraType(SPELL_AURA_MOD_TAUNT) &&
               bot->IsWithinDistInMap(unit, ULDUAR_MIMIRON_TAUNT_RANGE);
    };

    Unit* onHealer = nullptr;
    Unit* other = nullptr;
    float onHealerReach = 0.0f;
    float otherReach = 0.0f;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || unit->GetEntry() != NPC_JUNK_BOT || !tauntable(unit))
            continue;

        Unit* victim = unit->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        float const reach = unit->GetExactDist2d(victim ? victim : bot);
        if (victimPlayer && PlayerbotAI::IsHeal(victimPlayer))
        {
            if (!onHealer || reach < onHealerReach)
            {
                onHealer = unit;
                onHealerReach = reach;
            }
        }
        else if (!other || reach < otherReach)
        {
            other = unit;
            otherReach = reach;
        }
    }

    if (onHealer)
        return onHealer;

    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
    if (tauntable(aerialCommandUnit) && aerialCommandUnit->GetVictim() && !IsMimironAcuGrounded(botAI))
        return aerialCommandUnit;

    return other;
}

bool IsMimironJunkBotHoldDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* const target = GetMimironJunkBotHoldTarget(botAI, bot);
    return target && botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != target;
}

Unit* GetMimironPhase4TankFocus(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !IsMimironPhase4(bot))
        return nullptr;

    if (Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII))
        return leviathanMkII;

    return GetMimironPhase4Focus(botAI, bot, true);
}

bool IsMimironPhase4AcuTank(Player* bot)
{
    return bot && PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && IsMimironPhase4(bot);
}

Unit* GetMimironPhase4AcuTankFocus(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !IsMimironPhase4AcuTank(bot))
        return nullptr;

    if (Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return aerialCommandUnit;

    return GetMimironPhase4Focus(botAI, bot, true);
}

Spell* GetMimironPlasmaBlastCast(Unit* cannon)
{
    if (!cannon)
        return nullptr;

    if (Spell* spell = cannon->FindCurrentSpellBySpellId(SPELL_MIMIRON_PLASMA_BLAST))
        return spell;

    return cannon->FindCurrentSpellBySpellId(SPELL_MIMIRON_PLASMA_BLAST_25);
}

bool IsMimironTankAnchorSlot(PlayerbotAI* botAI, Player* bot)
{
    return botAI && bot && PlayerbotAI::IsMainTank(bot) &&
           GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) != nullptr;
}

bool IsMimironTankDragReady(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return false;

    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.tankDragReady;
}

void UpdateMimironTankDrag(MimironFightState& state, PlayerbotAI* botAI, Player* bot)
{
    if (state.tankDragReady)
        return;

    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    if (!leviathanMkII)
        return;

    if (!state.tankHoldStartedMs)
        state.tankHoldStartedMs = getMSTime();
    else if (GetMSTimeDiffToNow(state.tankHoldStartedMs) >= ULDUAR_MIMIRON_TANK_HOLD_MAX_MS)
    {
        state.tankDragReady = true;
        return;
    }

    if (leviathanMkII->GetVictim() != bot)
        return;

    ThreatManager& mgr = leviathanMkII->GetThreatMgr();
    float const tankThreat = mgr.GetThreat(bot);
    if (tankThreat <= 0.0f)
        return;

    Group* group = bot->GetGroup();
    if (!group)
        return;

    float highest = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || PlayerbotAI::IsTank(member))
            continue;

        highest = std::max(highest, mgr.GetThreat(member));
    }

    if (tankThreat >= highest * ULDUAR_MIMIRON_TANK_THREAT_LEAD)
        state.tankDragReady = true;
}

Unit* GetMimironPlasmaVictim(Player* bot)
{
    Creature* cannon = bot->FindNearestCreature(NPC_LEVIATHAN_MKII_CANNON, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);
    if (!cannon)
        return nullptr;

    Spell* spell = GetMimironPlasmaBlastCast(cannon);
    if (!spell)
        return nullptr;

    Unit* victim = spell->m_targets.GetUnitTarget();
    return victim && victim->IsAlive() ? victim : nullptr;
}

bool HasMimironTankDefensive(Unit* victim)
{
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank)
        return false;

    PlayerbotAI* tankAI = GET_PLAYERBOT_AI(tank);
    return tankAI && NextTankDefensive(tankAI, tank) != 0;
}

bool IsMimironAcuMarkDue(PlayerbotAI* botAI, Player* bot)
{
    UldTargetReadScope const share(botAI);
    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);
    if (!aerialCommandUnit || GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) ||
        GetUldUnitByEntry(botAI, NPC_VX001))
        return false;

    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
    {
        Group* group = bot->GetGroup();
        if (!group)
            return false;

        Unit* assaultBot = GetUldUnitByEntry(botAI, NPC_ASSAULT_BOT);
        Unit* focus = assaultBot ? assaultBot : aerialCommandUnit;

        return group->GetTargetIcon(RtiTargetValue::skullIndex) != focus->GetGUID();
    }

    return false;
}

bool IsMimironPhase4FocusDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!IsMimironPhase4(bot))
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        Unit* const focus = GetMimironPhase4TankFocus(botAI, bot);
        return focus && AI_VALUE(Unit*, "current target") != focus;
    }

    Unit* const acuFocus = GetMimironPhase4AcuTankFocus(botAI, bot);
    if (acuFocus && AI_VALUE(Unit*, "current target") != acuFocus)
        return true;

    return AI_VALUE(float, "disperse distance") != ULDUAR_MIMIRON_PHASE4_DISPERSE_DISTANCE;
}

bool IsMimironBombTankHoldDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->GetEntry() != NPC_BOMB_BOT && IsMimironBombTank(botAI, bot);
}

bool IsMimironBombTankFormDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_DRUID || bot->GetShapeshiftForm() == FORM_BEAR ||
        bot->GetShapeshiftForm() == FORM_DIREBEAR || !IsMimironBombTank(botAI, bot))
        return false;

    return botAI->CanCastSpell("dire bear form", bot) || botAI->CanCastSpell("bear form", bot);
}

bool IsMimironPlasmaDefensiveDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot))
        return false;

    UldTargetReadScope const share(botAI);
    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    if (!leviathanMkII || GetUldUnitByEntry(botAI, NPC_VX001) ||
        GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return false;

    Creature* cannon = bot->FindNearestCreature(NPC_LEVIATHAN_MKII_CANNON, ULDUAR_MIMIRON_ROOM_SEARCH_RANGE);
    if (!cannon)
        return false;

    Spell* spell = GetMimironPlasmaBlastCast(cannon);
    if (!spell)
        return false;

    Unit* victim = spell->m_targets.GetUnitTarget();
    return victim && victim->IsAlive() && (victim == bot || PlayerbotAI::IsHeal(bot));
}

bool IsMimironRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (bot->getClass() != CLASS_HUNTER && bot->getClass() != CLASS_ROGUE)
        return false;

    UldTargetReadScope const share(botAI);
    if (!GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) ||
        GetUldUnitByEntry(botAI, NPC_VX001) ||
        GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
        return false;

    Unit* mainTank = AI_VALUE(Unit*, "main tank");
    return mainTank && mainTank != bot && mainTank->IsAlive();
}
}
