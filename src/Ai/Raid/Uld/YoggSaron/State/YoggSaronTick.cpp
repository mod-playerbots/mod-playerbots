/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "Playerbots.h"
#include "RaidDirectTargeting.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "UldTankCall.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronGaze.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronNova.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronPortals.h"
#include "YoggSaronPredict.h"
#include "YoggSaronRoar.h"
#include "YoggSaronSara.h"
#include "YoggSaronShare.h"
#include "YoggSaronSkulls.h"
#include "YoggSaronStateWrite.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTentacles.h"

namespace UldYoggSaron
{
namespace
{
constexpr uint32 RAID_SCAN_MS = 250;

void TickFloor(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    auto const [mine, first] = state.mine.try_emplace(bot->GetGUID());
    if (first)
        RaidRestoreLegacyRti(botAI, ULDUAR_MAP_ID);

    YoggSaronRoom& floor = mine->second.floor;
    if (floor != YOGG_SARON_ROOM_NONE && YoggSaronRoomOf(bot) == YOGG_SARON_ROOM_ARENA)
        floor = YOGG_SARON_ROOM_ARENA;
}

void DropWalkOfOtherLevel(Player* bot)
{
    LastMovement& last = BookedWalk(bot);
    if (!last.msTime || last.lastMoveShort.GetMapId() != bot->GetMapId() ||
        (!bot->isMoving() && !last.IsHoldActive()) ||
        (last.lastMoveShort.GetPositionZ() >= ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT) ==
            OnPlatformLevel(bot) ||
        !YoggSaronPastPhase1(bot))
        return;

    last.clear();
}

void CallHumanNova(Player* sender, Player* human)
{
    bool const holdsGuardian =
        YoggSaronInPhase1Room(human) &&
        std::ranges::any_of(human->getAttackers(),
                            [human](Unit* attacker)
                            {
                                return attacker->GetVictim() == human && attacker->GetEntry() == NPC_GUARDIAN_OF_YS &&
                                       attacker->IsAlive();
                            });
    if (!holdsGuardian)
        return;

    uint32 const weakest = ReadyTankDefensiveSpell(human, false, 0, 0);
    if (uint32 const needMs = YoggSaronNovaNeedMs(human, weakest && IsMagicOnlyTankDefensive(weakest)))
        CallHumanTankDefensive(sender, human, ReadyTankDefensiveSpell(human, false, 0, needMs), 0,
                               UldTankCallReason("uld_tank_call_guardian_nova",
                                                 "a Guardian next to you is about to explode"));
}

void CallHumanPile(Player* sender, Player* human)
{
    if (human->getAttackers().empty() || YoggSaronOnBrainLevel(human))
        return;

    if (uint32 const saveButton = YoggSaronHumanSaveButton(sender, human))
    {
        CallHumanTankDefensive(
            sender, human, saveButton, 0,
            UldTankCallReason("uld_tank_call_yogg_low", "Yogg is low and strong Guardians are on you"));
        return;
    }

    uint32 const spellId = ReadyTankDefensiveSpell(human, true, 0, 0);
    if (!spellId || YoggSaronHoldsTankButton(sender, human, spellId))
        return;

    uint32 const healed = YoggSaronPileHealedOn(human);
    uint32 const pile = YoggSaronGuardiansOn(human);
    if (healed >= ULDUAR_YOGG_SARON_BEACON_PILE_RESET_GUARDIANS)
        CallHumanTankDefensive(
            sender, human, spellId, 0,
            UldTankCallReason("uld_tank_call_beacon_heal", "the beacon healed %count Guardians on you", healed));
    else if (pile >= ULDUAR_YOGG_SARON_TANK_SWAP_MIN_GUARDIANS &&
             human->GetHealthPct() < ULDUAR_YOGG_SARON_TANK_SWAP_PCT)
        CallHumanTankDefensive(
            sender, human, spellId, 0,
            UldTankCallReason("uld_tank_call_guardian_pile", "%count Guardians on you and you are low", pile));
}

void TickHumanTankCalls(YoggSaronEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !bot->IsAlive() || !ScanDue(state.humanCallScanMs, RAID_SCAN_MS))
        return;

    uint32 const phase = YoggSaronPhase(bot);
    if (phase != 1 && phase != 3)
        return;

    for (Player* human : LivingRaiders(bot))
        if (!IsYoggSaronBot(human))
            (phase == 1 ? CallHumanNova : CallHumanPile)(bot, human);
}

void CutCastsInDeathRays(YoggSaronEncounterState& state, Player* bot)
{
    if (!bot->GetGroup() || !bot->IsAlive() ||
        !ScanDue(state.castCutScanMs, ULDUAR_YOGG_SARON_DEATH_RAY_CAST_CUT_SCAN_MS))
        return;

    for (Player* member : LivingRaiders(bot))
    {
        if (!IsYoggSaronBot(member) || !OnPlatformLevel(member))
            continue;

        Spell* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell || spell->getState() != SPELL_STATE_PREPARING)
            spell = member->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (!spell || (spell->getState() != SPELL_STATE_PREPARING && spell->getState() != SPELL_STATE_CASTING) ||
            spell->GetCastTimeRemaining() <= ULDUAR_YOGG_SARON_DEATH_RAY_CAST_FINISH_MS)
            continue;

        PlayerbotAI* memberAI = AiOf(member);
        if (!memberAI || !memberAI->CanMove() || !YoggSaronDeathRayComing(member))
            continue;

        memberAI->RequestSpellInterrupt();
    }
}
}

void YoggSaronTick(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronReadOnce const reads(bot);
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    state.tickMs = getMSTime();
    TickFloor(state, botAI);

    if (YoggSaronInPhase1Room(bot))
        StampYoggSaronNovaGates(state, bot);

    TickHumanTankCalls(state, bot);
    CutCastsInDeathRays(state, bot);
    YoggSaronTickHandover(state, bot);
    DropWalkOfOtherLevel(bot);
    YoggSaronTickReprisal(state, bot);
    YoggSaronTickIllusionShare(state, bot);
    YoggSaronTickBrainHold(state, bot);
    YoggSaronTickRoar(state, bot);
    YoggSaronTickBeacon(state, bot);
    YoggSaronTickGazeClock(state, bot);
    YoggSaronTickAreaTaunt(state, bot);
    YoggSaronTickTankSaves(state, bot);
    YoggSaronTickPrediction(state, bot);
    YoggSaronNudgeDrainLifeKicker(state, bot);

    bool const below = YoggSaronOnBrainLevel(bot);
    bool const tank = PlayerbotAI::IsTank(bot);
    if (OnPlatformLevel(bot))
        UpdateYoggSaronPortals(state, bot);

    if (!tank && !below && YoggSaronInPhase1(bot))
        ElectYoggSaronPhase1Focus(state, bot);

    if (tank && botAI->CanMove())
        UpdateYoggSaronPowerBreak(state, bot);

    if (YoggSaronMayDrag(bot) && !below)
        UpdateYoggSaronBeaconDrags(state, bot);

    if (tank)
        ReleaseYoggSaronTankSwap(state, bot);

    if (!state.phase3StartMs && YoggSaronPhase3LustWanted(bot))
        state.phase3StartMs = getMSTime();

    if (below && !(PlayerbotAI::IsMelee(bot) && !PlayerbotAI::IsHeal(bot)))
        ScanYoggSaronBrainSpotSight(state, bot);

    if (OnPlatformLevel(bot) && YoggSaronInPhase2(bot))
        PruneYoggSaronBrainLinks(state);
}
}
