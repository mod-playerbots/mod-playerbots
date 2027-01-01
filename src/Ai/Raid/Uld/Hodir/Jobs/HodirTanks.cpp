/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirTanks.h"
#include "Creature.h"
#include "HodirShed.h"
#include "RaidTankDefensive.h"
#include "SpellAuras.h"
#include "Timer.h"

namespace UldHodir
{
namespace
{
constexpr float ULDUAR_HODIR_HOLD_FALLBACK_BEARING = 1.0845f;

float HoldBearing(Unit* hodir, Position const& point)
{
    Player* holder = HeldBy(hodir);
    bool const offTankHolds = holder && PlayerbotAI::IsAssistTankOfIndex(holder, 0, true);
    return BearingTo(*hodir, point) + (offTankHolds ? RAID_PI / 2.0f : 0.0f);
}
}

void UpdateHold(HodirState& state, Player* bot)
{
    Unit* hodir = ViewOf(bot).hodir;
    HodirHoldLatch& hold = state.hold;

    auto const fromCentre = [](Creature* fire) { return fire->GetExactDist2d(&ULDUAR_HODIR_CENTRE); };
    std::vector<Creature*> const& creatures = CreaturesNear(bot);
    Creature* fire = Lowest(creatures, [&](Creature* held) { return held->GetGUID() == hold.fire; }, fromCentre);
    if (!fire)
        fire = Lowest(
            creatures,
            [&](Creature* lit)
            { return lit->GetEntry() == NPC_TOASTY_FIRE && fromCentre(lit) <= ULDUAR_HODIR_HOLD_FIRE_LEASH; },
            fromCentre);

    uint32 const now = getMSTime();
    ObjectGuid const guid = fire ? fire->GetGUID() : ObjectGuid::Empty;
    if (!hold.set || hold.fire != guid)
    {
        hold = {true, guid, fire ? fire->GetPosition() : ULDUAR_HODIR_CENTRE};
        hold.bearing = hodir->GetExactDist2d(&hold.point) > ULDUAR_HODIR_HOLD_BEARING_MIN_GAP
                           ? HoldBearing(hodir, hold.point)
                           : ULDUAR_HODIR_HOLD_FALLBACK_BEARING;
    }
    else if (hodir->isMoving() || hodir->GetExactDist2d(&hold.point) <= ULDUAR_HODIR_HOLD_REAIM_GAP)
        hold.offSince = 0;
    else if (!hold.offSince)
        hold.offSince = now;
    else if (getMSTimeDiff(hold.offSince, now) >= ULDUAR_HODIR_HOLD_REAIM_MS)
    {
        hold.bearing = HoldBearing(hodir, hold.point);
        hold.offSince = 0;
    }
}

HodirHoldLatch const* HoldOf(Player* bot)
{
    HodirHoldLatch const& hold = StateOf(bot).hold;
    return ViewOf(bot).engaged && hold.set ? &hold : nullptr;
}

Position TankSpot(Player* bot, HodirHoldLatch const& hold)
{
    float const offset = ViewOf(bot).hodir->GetCombatReach() + bot->GetCombatReach() + CONTACT_DISTANCE;
    return FloorAhead(bot, hold.point, hold.bearing - (TankSeatOf(bot) == TankSeat::Off ? RAID_PI / 2.0f : 0.0f),
                      offset);
}

bool KeepsTankSpot(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    HodirHoldLatch const& hold = StateOf(bot).hold;
    Player* holder = view.engaged && hold.set ? HeldBy(view.hodir) : nullptr;
    if (!holder || !PlayerbotAI::IsTank(holder) || TankSeatOf(bot) == TankSeat::None)
        return false;

    Unit* target = CurrentTargetOf(bot);
    if (!target)
        return true;

    float const reach = AiOf(bot)->GetRange("melee") + bot->GetCombatReach() + target->GetCombatReach();
    Point const stop = Ahead(At(target), Bearing(At(target), At(bot)), reach);
    return TankSpot(bot, hold).GetExactDist2d(stop.x, stop.y) > ULDUAR_HODIR_TANK_HOLD_TOLERANCE;
}

bool TauntWouldBeSuicide(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    Unit* victim = view.engaged && view.frozenBlows && bot->GetHealthPct() < ULDUAR_HODIR_TAUNT_HEALTH_FLOOR
                       ? view.hodir->GetVictim()
                       : nullptr;
    return victim && victim != bot && victim->IsPlayer() && victim->IsAlive();
}

bool FrozenBlowsSwapDue(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!view.hodir || view.hodir->GetVictim() == bot)
        return false;

    TankSeat const seat = TankSeatOf(bot);
    return view.frozenBlows ? seat == TankSeat::Off && bot->GetHealthPct() >= ULDUAR_HODIR_TAUNT_HEALTH_FLOOR
                            : seat == TankSeat::Main;
}

bool TauntOffPartner(RaidTankAction& /*act*/, Player* bot)
{
    return EncounterHelpers::CastClassTaunt(AiOf(bot), ViewOf(bot).hodir);
}

bool TankDefensiveHeld(Player* bot)
{
    return ViewOf(bot).engaged && bot->GetHealthPct() >= ULDUAR_HODIR_TANK_DEFENSIVE_LAST_RESORT_PCT;
}

uint32 TankDefensive(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    if (!bot->IsAlive() || !view.tank || !view.engaged)
        return 0;

    HodirMine& mine = Mine(bot);
    uint32 const now = getMSTime();
    bool const holds = view.frozenBlows && view.hodir->GetVictim() == bot;
    bool const spent = holds && mine.spentWindow == view.frozenBlows->GetApplyTime();
    if (!holds)
        mine.victimSince = 0;
    else if (!spent && !mine.victimSince)
        mine.victimSince = now;

    if (holds && !spent && getMSTimeDiff(mine.victimSince, now) >= ULDUAR_HODIR_TANK_DEFENSIVE_HOLD_MS)
        return NextTankDefensive(AiOf(bot), bot);

    return 0;
}

bool PressTankDefensive(Player* bot)
{
    uint32 const spellId = TankDefensive(bot);
    if (!spellId || !AiOf(bot)->CastSpell(spellId, bot))
        return false;

    Mine(bot).spentWindow = ViewOf(bot).frozenBlows->GetApplyTime();
    return true;
}

bool RedirectDue(Player* bot)
{
    return ViewOf(bot).engaged && (bot->getClass() == CLASS_HUNTER || bot->getClass() == CLASS_ROGUE) &&
           !BitingColdShedArmed(bot);
}

Player* RedirectTank(Player* bot)
{
    Unit* hodir = ViewOf(bot).hodir;
    Player* holder = hodir ? HeldBy(hodir) : nullptr;
    bool const tankHolds = holder && holder != bot && holder->IsAlive() && PlayerbotAI::IsTank(holder) &&
                           holder->IsInSameRaidWith(bot);
    return tankHolds ? holder : EncounterHelpers::GetGroupMainTank(bot);
}

Unit* RedirectDump(Player* bot) { return ViewOf(bot).hodir; }
}
