/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronState.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "UldTankCall.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronSara.h"
#include "YoggSaronNova.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronBrain.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronRoar.h"
#include "YoggSaronPortals.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronStateWrite.h"

namespace UldYoggSaron
{
namespace
{
void YoggSaronTickRtiMark(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA)
        return;

    std::string const mark = botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Get();
    if (mark == "skull" || mark == "diamond")
        return;

    botAI->GetAiObjectContext()->GetValue<std::string>("rti")->Set("skull");
}

void YoggSaronDropWalkBookedOnOtherLevel(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!last.msTime || last.lastMoveShort.GetMapId() != bot->GetMapId() || (!bot->isMoving() && !last.IsHoldActive()))
        return;

    float const axis = ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT;
    if ((last.lastMoveShort.GetPositionZ() < axis) == (bot->GetPositionZ() < axis))
        return;

    uint32 const phase = YoggSaronPhase(botAI);
    if (phase != 2 && phase != 3)
        return;

    last.clear();
}

bool YoggSaronHoldsPhase1Guardian(Player* human)
{
    for (Unit* attacker : human->getAttackers())
        if (attacker->GetVictim() == human && attacker->GetEntry() == NPC_GUARDIAN_OF_YS && attacker->IsAlive())
            return true;

    return false;
}

void YoggSaronCallHumanNova(Player* sender, Player* human)
{
    if (!YoggSaronInPhase1Room(human) || !YoggSaronHoldsPhase1Guardian(human))
        return;

    uint32 const weakest = ReadyTankDefensiveSpell(human, false, 0, 0);
    uint32 const needMs = YoggSaronNovaNeedMs(human, weakest && IsMagicOnlyTankDefensive(weakest));
    if (!needMs)
        return;

    CallHumanTankDefensive(sender, human, ReadyTankDefensiveSpell(human, false, 0, needMs), 0,
                           UldTankCallReason("uld_tank_call_guardian_nova",
                                             "a Guardian next to you is about to explode"));
}

void YoggSaronCallHumanPile(PlayerbotAI* botAI, Player* human)
{
    if (human->getAttackers().empty() || YoggSaronOnBrainLevel(human))
        return;

    Player* sender = botAI->GetBot();
    if (uint32 const saveButton = YoggSaronHumanSaveButton(botAI, human))
    {
        CallHumanTankDefensive(
            sender, human, saveButton, 0,
            UldTankCallReason("uld_tank_call_yogg_low", "Yogg is low and strong Guardians are on you"));
        return;
    }

    uint32 const spellId = ReadyTankDefensiveSpell(human, true, 0, 0);
    if (!spellId || YoggSaronHoldsTankButton(botAI, human, spellId))
        return;

    uint32 const healed = YoggSaronPileHealedOn(human);
    if (healed >= ULDUAR_YOGG_SARON_BEACON_PILE_RESET_GUARDIANS)
    {
        CallHumanTankDefensive(
            sender, human, spellId, 0,
            UldTankCallReason("uld_tank_call_beacon_heal", "the beacon healed %count Guardians on you", healed));
        return;
    }

    uint32 const pile = YoggSaronGuardiansOn(human);
    if (pile >= ULDUAR_YOGG_SARON_TANK_SWAP_MIN_GUARDIANS && human->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_PCT)
        CallHumanTankDefensive(
            sender, human, spellId, 0,
            UldTankCallReason("uld_tank_call_guardian_pile", "%count Guardians on you and you are low", pile));
}

void YoggSaronTickHumanTankCalls(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !bot->IsAlive())
        return;

    constexpr uint32 scanIntervalMs = 250;
    uint32 const now = getMSTime();
    if (getMSTimeDiff(state.humanCallScanMs, now) < scanIntervalMs)
        return;

    state.humanCallScanMs = now;

    uint32 const phase = YoggSaronPhase(botAI);
    if (phase != 1 && phase != 3)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* human = ref->GetSource();
        if (!human || IsYoggSaronBot(human) || !human->IsAlive() || human->GetMap() != bot->GetMap())
            continue;

        if (phase == 1)
            YoggSaronCallHumanNova(bot, human);
        else
            YoggSaronCallHumanPile(botAI, human);
    }
}

void YoggSaronCutCastsInDeathRays(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || !bot->IsAlive())
        return;

    uint32 const now = getMSTime();
    if (getMSTimeDiff(state.castCutScanMs, now) < ULDUAR_YOGG_SARON_DEATH_RAY_CAST_CUT_SCAN_MS)
        return;

    state.castCutScanMs = now;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsYoggSaronBot(member) || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            member->GetPositionZ() <= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
            continue;

        Spell* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->getState() != SPELL_STATE_PREPARING)
            spell = member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (!spell ||
            (spell->getState() != SPELL_STATE_PREPARING && spell->getState() != SPELL_STATE_CASTING) ||
            spell->GetCastTimeRemaining() <= ULDUAR_YOGG_SARON_DEATH_RAY_CAST_FINISH_MS)
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        if (!memberAI || !memberAI->CanMove() ||
            !member->FindNearestCreature(NPC_DEATH_RAY, ULDUAR_YOGG_SARON_DEATH_RAY_TRIGGER_RADIUS, true))
            continue;

        memberAI->RequestSpellInterrupt();
    }
}
}

void YoggSaronTick(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    state.tickMs = getMSTime();

    if (YoggSaronInPhase1Room(bot))
        StampYoggSaronNovaGates(state, bot);

    YoggSaronTickHumanTankCalls(state, botAI);
    YoggSaronCutCastsInDeathRays(state, botAI);
    YoggSaronTickHandover(state, botAI);
    YoggSaronTickRtiMark(botAI);
    YoggSaronDropWalkBookedOnOtherLevel(botAI);
    YoggSaronTickReprisal(state, botAI);
    YoggSaronTickIllusionShare(state, botAI);
    YoggSaronTickBrainHold(state, botAI);
    YoggSaronTickRoar(state, botAI);
    YoggSaronTickBeacon(state, botAI);
    YoggSaronTickTankSaves(state, botAI);
    YoggSaronNudgeDrainLifeKicker(state, botAI);

    if (YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_ARENA)
        UpdateYoggSaronPortals(state, botAI);

    if (!PlayerbotAI::IsTank(bot) && !YoggSaronOnBrainLevel(bot) && YoggSaronInPhase1(botAI))
        ElectYoggSaronPhase1Focus(state, botAI);

    if (PlayerbotAI::IsTank(bot) && botAI->CanMove())
        UpdateYoggSaronPowerBreak(state, botAI);

    if (YoggSaronMayDrag(bot) && !YoggSaronOnBrainLevel(bot))
        UpdateYoggSaronBeaconDrags(state, botAI);

    if (PlayerbotAI::IsTank(bot))
        ReleaseYoggSaronTankSwap(state, bot);

    if (!state.phase3StartMs && YoggSaronPhase3LustWanted(botAI))
        state.phase3StartMs = getMSTime();

    if (YoggSaronOnBrainLevel(bot) && !(PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot)))
        ScanYoggSaronBrainSpotSight(state, bot);

    if (YoggSaronInPhase2(botAI) && bot->GetPositionZ() >= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        PruneYoggSaronBrainLinks(state);
}
}
