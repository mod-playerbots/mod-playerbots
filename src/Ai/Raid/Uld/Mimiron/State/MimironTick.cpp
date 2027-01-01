/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Creature.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironState.h"
#include "MimironStateWrite.h"
#include "MimironTargets.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include <cstdlib>

namespace UldMimiron
{
namespace
{
int32 BarrageLeftMs(Unit* vx001)
{
    float const spinning = SpinningUpSeconds(vx001);
    Aura* const barrage = vx001->GetAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1);
    return spinning >= 0.0f
               ? static_cast<int32>((spinning + ULDUAR_MIMIRON_BARRAGE_FIRE_SECONDS) * IN_MILLISECONDS)
           : barrage ? barrage->GetDuration()
                     : 0;
}

void UpdateFirstBarrageEnd(MimironFightState& state, Unit* vx001)
{
    int32 const left = vx001 ? BarrageLeftMs(vx001) : 0;
    if (left <= 0)
        return;

    uint32 const endsMs = getMSTime() + left;
    if (!state.barrageEndsMs ||
        std::abs(static_cast<int32>(endsMs - state.barrageEndsMs)) <= ULDUAR_MIMIRON_SAME_BARRAGE_MS)
        state.barrageEndsMs = endsMs;
}

void ScanEncounter(MimironState& state, Player* bot)
{
    state.scanMs = getMSTime();
    UpdateSeedClock(state.handover, bot);

    MimironView const& view = ViewOf(bot);
    if (!view.Focus())
    {
        state.fight = MimironFightState();
        UpdateHandover(state.handover, bot);
        return;
    }

    ResetHandover(state.handover);

    state.fight.acuLanded |= view.AcuGrounded();
    if (view.Phase3() && !state.fight.acuUpMs)
        state.fight.acuUpMs = state.scanMs;

    Creature* const assaultBot = view.Phase3() && state.fight.firstAssaultBot.IsEmpty()
                                     ? StagedUnit(bot, NPC_ASSAULT_BOT)
                                     : nullptr;
    if (assaultBot)
        state.fight.firstAssaultBot = assaultBot->GetGUID();

    UpdateFirstBarrageEnd(state.fight, view.vx001);
}

void CutCastsInDanger(Player* bot)
{
    for (Player* member : LivingRaiders(bot))
    {
        PlayerbotAI* memberAI = IsRealPlayer(member) ? nullptr : AiOf(member);
        Spell* spell = memberAI ? member->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
        if (!spell || spell->getState() != SPELL_STATE_PREPARING ||
            spell->GetCastTimeRemaining() <= ULDUAR_MIMIRON_FIREBOT_SPRAY_CAST_FINISH_MS)
            continue;

        MimironFloor const floor = ReadFloor(member);
        bool const spray = InSpray(floor, At(member), ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH);
        bool const shock = ShockMelee(member) && ShockDue(member) && !ShockSafe(FloorOf(member), At(member));
        if (!spray && !shock &&
            (spell->GetCastTimeRemaining() <= ULDUAR_MIMIRON_FLAMES_CAST_FINISH_MS ||
             !BurningAt(floor, At(member)) || !FlamesDodgeDue(member)))
            continue;

        memberAI->RequestSpellInterrupt();
    }
}
}

void TickMimironEncounter(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId())
        return;

    ForgetView(bot);
    MimironState& state = mimironStates.For(bot->GetInstanceId());
    bool const scanned = ScanDue(state.scanMs, ULDUAR_MIMIRON_SCAN_INTERVAL_MS);
    if (scanned)
        ScanEncounter(state, bot);

    LatchCoreCarrier(state.fight, bot);
    UpdateFireBots(state.fight, bot);
    UpdateRendezvous(state.fight, bot);
    UpdateSpread(state.fight, bot);

    if (scanned)
        CutCastsInDanger(bot);
}
}
