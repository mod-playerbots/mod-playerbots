/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronDrag.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SpellAuras.h"
#include "UldHardMode.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronNova.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronPile.h"
#include "YoggSaronSpacing.h"
#include "YoggSaronState.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronTanks.h"
#include <algorithm>
#include <optional>
#include <utility>

namespace UldYoggSaron
{
namespace
{
using Circles = std::vector<EncounterHelpers::HazardCircle>;

struct HunterStand
{
    Position spot;
    bool lane = false;
    bool walk = false;
    bool shoot = false;
};

bool March(YoggSaronFighter& legs, Player* bot, Position const& step)
{
    TakeOverWalk(bot, step);
    legs.GoTo(step);
    return true;
}

bool NearEnough(Player* bot, Position const& spot)
{
    return bot->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS;
}

Circles HealableGuardians(Player* bot)
{
    Circles circles;
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    if (!state || !yogg)
        return circles;

    for (Creature* guardian :
         LivingAround(bot, yogg, {NPC_IMMORTAL_GUARDIAN}, ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS))
        if (guardian->GetHealthPct() < ULDUAR_YOGG_SARON_BEACON_HEALABLE_PCT &&
            !state->beaconDrags.count(guardian->GetGUID()))
            circles.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_RADIUS);

    return circles;
}

bool Outside(Circles const& circles, Position const& spot)
{
    return std::ranges::none_of(circles, [&spot](EncounterHelpers::HazardCircle const& circle)
                                { return circle.first.GetExactDist2d(spot) < circle.second; });
}

uint32 MarkRunMs(Unit* mark, Position const& to)
{
    return ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS +
           static_cast<uint32>(mark->GetExactDist2d(to) / ULDUAR_YOGG_SARON_MARK_RUN_SPEED * IN_MILLISECONDS);
}

std::optional<Position> ShotSpot(Player* bot, Unit* mark, Circles const& circles, Position const& lane, bool held)
{
    YoggSaronMine& mine = Mine(bot);
    uint32 const now = getMSTime();
    auto const inRange = [mark, held](float x, float y)
    { return held || mark->GetExactDist2d(x, y) <= ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE; };

    if (mine.shotSpotMark == mark->GetGUID() &&
        getMSTimeDiff(mine.shotSpotMs, now) < ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_MS)
    {
        if (!mine.shotSpot)
            return std::nullopt;

        if (Outside(circles, *mine.shotSpot) && inRange(mine.shotSpot->GetPositionX(), mine.shotSpot->GetPositionY()))
        {
            mine.shotSpotMs = now;
            return mine.shotSpot;
        }
    }

    Circles wider = circles;
    for (EncounterHelpers::HazardCircle& circle : wider)
        circle.second += ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_SLACK;

    Position const found = EncounterHelpers::FindNearestPositionClearOfHazards(
        bot, wider, ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_RADIUS, ULDUAR_YOGG_SARON_SWEEP_STEP,
        ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &lane,
        [&](float x, float y) { return inRange(x, y) && YoggSaronRouteClearOfBody(bot, x, y); });

    mine.shotSpotMark = mark->GetGUID();
    mine.shotSpotMs = now;
    mine.shotSpot.reset();
    if (found != Position())
        mine.shotSpot = found;

    return mine.shotSpot;
}

HunterStand StandFor(Player* bot, Unit* mark, uint32 leftMs)
{
    constexpr float range = ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE;
    bool const held = mark->GetVictim() == bot || mark->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID());
    Circles const circles = HealableGuardians(bot);
    Position const& full = YoggSaronBeaconDragSpot(bot);
    float const reach = mark->GetExactDist2d(full);
    bool const shortened = !held && reach > range;
    Position lane = full;
    if (shortened)
    {
        float const share = (range - 2.0f) / reach;
        lane.Relocate(mark->GetPositionX() + (full.GetPositionX() - mark->GetPositionX()) * share,
                      mark->GetPositionY() + (full.GetPositionY() - mark->GetPositionY()) * share,
                      full.GetPositionZ());
    }

    bool const arrived = NearEnough(bot, lane);
    uint32 const walkMs =
        static_cast<uint32>(bot->GetExactDist2d(lane) / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS);
    bool const laneClear = !shortened || Outside(circles, lane);
    bool const laneInTime = laneClear && (arrived || walkMs + (held ? 0 : MarkRunMs(mark, lane)) <= leftMs);
    bool const clear = Outside(circles, bot->GetPosition());

    HunterStand stand;
    stand.shoot = (arrived && laneClear) || clear || leftMs <= MarkRunMs(mark, bot->GetPosition());
    if (clear && (held || (!laneInTime && mark->GetExactDist2d(bot) <= range)))
        return stand;

    if (!laneInTime)
        if (std::optional<Position> const spot = ShotSpot(bot, mark, circles, full, held))
        {
            stand.spot = *spot;
            stand.walk = true;
            return stand;
        }

    stand.spot = lane;
    stand.lane = true;
    stand.walk = !arrived;
    stand.shoot = stand.shoot || arrived;
    return stand;
}

float DeterrenceHeading(Player* bot, Unit* mark)
{
    float const towardMark = bot->GetAngle(mark);
    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    if (!yogg || !yogg->HasAura(SPELL_LUNATIC_GAZE_YS))
        return towardMark;

    std::optional<YoggSaronPile::Facing> const clear =
        YoggSaronPile::Best({towardMark}, std::nullopt, bot->GetAngle(yogg), towardMark);
    return clear && clear->covered > 0 ? Position::NormalizeOrientation(clear->heading) : towardMark;
}

Unit* DeterrenceMark(Player* bot)
{
    if (bot->getClass() != CLASS_HUNTER || !YoggSaronBeaconDragging(bot) || bot->HasAura(SPELL_DETERRENCE))
        return nullptr;

    Creature* mark = YoggSaronMarkToDrag(bot, false);
    bool const comes = mark && mark->IsAlive() && mark->GetVictim() == bot &&
                       mark->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()) &&
                       bot->GetExactDist2d(mark) <=
                           mark->GetMeleeRange(bot) + ULDUAR_YOGG_SARON_BEACON_DETERRENCE_LEAD;
    return comes && AiOf(bot)->CanCastSpell(SPELL_DETERRENCE, bot) ? mark : nullptr;
}

bool ShootMark(Player* bot, Unit* mark, Aura const* beacon, uint32 leftMs)
{
    if (!beacon || beacon->GetDuration() < 0 || leftMs > ULDUAR_YOGG_SARON_BEACON_SHOT_LEFT_MS ||
        mark->GetVictim() == bot || mark->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()) ||
        !bot->IsWithinDistInMap(mark, ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE) || !bot->IsWithinLOSInMap(mark) ||
        !AiOf(bot)->CastSpell("distracting shot", mark))
        return false;

    NoteYoggSaronBeaconTaunt(bot);
    return true;
}

bool HunterDrag(YoggSaronFighter& legs, Player* bot, Unit* mark)
{
    if (bot->GetVictim() == mark)
    {
        bot->AttackStop();
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
    }

    StopMinionsOn(bot, mark);

    Aura const* beacon = mark->GetAura(SPELL_SHADOW_BEACON);
    uint32 const leftMs = beacon ? static_cast<uint32>(std::max(0, beacon->GetDuration())) : 0;
    HunterStand const stand = StandFor(bot, mark, leftMs);
    if (stand.shoot && ShootMark(bot, mark, beacon, leftMs))
        return true;

    if (bot->HasAura(SPELL_DETERRENCE) && mark->GetVictim() == bot)
        TurnTo(bot, DeterrenceHeading(bot, mark));
    else if (stand.walk && (!stand.lane || YoggSaronWalkMakingProgress(bot, "beacondrag", stand.spot)))
        return March(legs, bot, stand.lane ? YoggSaronBodyRoute(bot, stand.spot) : stand.spot);
    else if (!stand.lane && bot->isMoving())
    {
        bot->StopMoving();
        BookedWalk(bot).clear();
    }

    return true;
}

bool FeignOff(Player* bot, Unit* guardian)
{
    if (guardian->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()) || !AiOf(bot)->CanCastSpell("feign death", bot))
        return false;

    Aura const* heal = guardian->GetAura(SPELL_EMPOWERING_SHADOWS_25);
    if (!heal)
        heal = guardian->GetAura(SPELL_EMPOWERING_SHADOWS_10);

    bool const tooSoon = heal && heal->GetMaxDuration() - heal->GetDuration() <
                                     static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_FEIGN_DELAY_MS);
    return !tooSoon && AiOf(bot)->CastSpell("feign death", bot);
}

bool ReturnHealed(YoggSaronFighter& legs, Player* bot)
{
    Unit* guardian = YoggSaronBeaconReturning(bot);
    if (!guardian)
        return false;

    if (bot->getClass() == CLASS_HUNTER)
        return FeignOff(bot, guardian);

    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    if (NearEnough(bot, spot) || !YoggSaronWalkMakingProgress(bot, "beaconreturn", spot))
        return false;

    return legs.GoTo(YoggSaronBodyRoute(bot, spot), Phase2HazardNear(bot));
}

Player* ExternalVictim(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    bool const draggersOnly = YoggSaronSavesOwned(bot);
    auto const drags = [draggersOnly](Player* member)
    { return draggersOnly || YoggSaronBeaconDragging(member) || YoggSaronBeaconReturning(member); };
    auto const claimed = [state](Player* member)
    {
        if (!state)
            return false;

        auto const claim = state->beaconExternalClaims.find(member->GetGUID());
        return claim != state->beaconExternalClaims.end() &&
               getMSTimeDiff(claim->second, getMSTime()) < ULDUAR_YOGG_SARON_BEACON_EXTERNAL_CLAIM_MS;
    };

    return Lowest(
        LivingRaiders(bot),
        [&](Player* member)
        {
            if ((draggersOnly && !YoggSaronDraggerSaveOpen(member)) || !YoggSaronHealedGuardianOn(member) ||
                claimed(member))
                return false;

            if (PlayerbotAI::IsTank(member) && !drags(member) &&
                member->GetHealthPct() >= ULDUAR_YOGG_SARON_BEACON_TANK_EXTERNAL_PCT)
                return false;

            return !IsYoggSaronBot(member) ||
                   (!RunningTankDefensive(member, true, 0) && !ReadyTankDefensive(member, true));
        },
        [&](Player* member) { return std::make_pair(!drags(member), member->GetHealthPct()); });
}
}

bool YoggSaronDraggerWrathHeld(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && !PlayerbotAI::IsTank(bot) && YoggSaronMayDrag(bot) &&
           YoggSaronInPhase3(bot) && !YoggThorimKeeperActive(AiOf(bot)) &&
           ReadyTankDefensive(bot, true, ULDUAR_YOGG_SARON_TANK_WRATH_LOCK_MS);
}

bool YoggSaronBeaconImmunityHeld(Player* bot)
{
    return (bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_MAGE) && YoggSaronHealedGuardianOn(bot);
}

bool YoggSaronBeaconHunterHold(Player* bot) { return bot->getClass() == CLASS_HUNTER && YoggSaronBeaconDragging(bot); }

bool YoggSaronBeaconBearHeld(Player* bot)
{
    if (bot->getClass() != CLASS_DRUID)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return ((state && state->beaconStages.count(bot->GetGUID())) || YoggSaronBeaconDragging(bot) ||
            YoggSaronBeaconReturning(bot)) &&
           YoggSaronInPhase3(bot);
}

bool BeaconDragDue(Player* bot)
{
    return YoggSaronMayDrag(bot) && !YoggSaronOnBrainLevel(bot) &&
           (YoggSaronBeaconReturning(bot) || (AiOf(bot)->CanMove() && YoggSaronMarkToDrag(bot, false)));
}

bool DragMark(YoggSaronFighter& legs, Player* bot)
{
    Creature* mark = YoggSaronMarkToDrag(bot, true);
    if (!mark)
        return ReturnHealed(legs, bot);

    if (bot->getClass() == CLASS_HUNTER)
        return HunterDrag(legs, bot, mark);

    if (mark->GetVictim() != bot)
    {
        if (CastYoggSaronTaunt(bot, mark))
        {
            NoteYoggSaronBeaconTaunt(bot);
            return true;
        }

        if (!YoggSaronBeaconTauntSent(bot))
        {
            Position const& reach = YoggSaronBeaconReachSpot(bot);
            if (bot->IsWithinCombatRange(mark, ULDUAR_YOGG_SARON_BEACON_TAUNT_RANGE) ||
                !YoggSaronWalkMakingProgress(bot, "beaconreach", reach))
                return false;

            return March(legs, bot, YoggSaronBodyRoute(bot, reach));
        }
    }

    Position const& spot = YoggSaronBeaconDragSpot(bot);
    if (!NearEnough(bot, spot) && YoggSaronWalkMakingProgress(bot, "beacondrag", spot))
        return March(legs, bot, YoggSaronBodyRoute(bot, spot));

    if (mark->GetVictim() == bot && CurrentTargetOf(bot) != mark)
        legs.Attack(mark);

    return true;
}

bool BeaconStageDue(Player* bot)
{
    return YoggSaronBeaconStageSpot(bot) && AiOf(bot)->CanMove() && !YoggSaronOnBrainLevel(bot);
}

bool WalkToBeaconStage(YoggSaronWalker& legs, Player* bot)
{
    Position const* spot = YoggSaronBeaconStageSpot(bot);
    if (!spot)
        return false;

    if (NearEnough(bot, *spot) || !YoggSaronWalkMakingProgress(bot, "beaconstage", *spot))
        return true;

    Position const step = YoggSaronBodyRoute(bot, *spot);
    TakeOverWalk(bot, step);
    legs.GoTo(step);
    return true;
}

bool BearFormDue(Player* bot)
{
    return !YoggSaronInBearForm(bot) &&
           ((YoggSaronBeaconBearHeld(bot) && YoggSaronBearReady(bot)) || YoggSaronTankRebirthOver(bot)) &&
           (AiOf(bot)->CanCastSpell("dire bear form", bot) || AiOf(bot)->CanCastSpell("bear form", bot));
}

bool TakeBearForm(Player* bot)
{
    if (bot->GetShapeshiftForm() != FORM_NONE)
        AiOf(bot)->RemoveShapeshift();

    return TryCast(bot, "dire bear form", bot) || TryCast(bot, "bear form", bot);
}

bool BeaconButtonDue(Player* bot)
{
    if (bot->getClass() == CLASS_HUNTER)
        return DeterrenceMark(bot);

    if (bot->getAttackers().empty())
        return false;

    if (PlayerbotAI::IsTank(bot) && !YoggSaronBeaconDragging(bot) && !YoggSaronBeaconReturning(bot))
        return YoggSaronPileHealedOn(bot) >= ULDUAR_YOGG_SARON_BEACON_PILE_RESET_GUARDIANS &&
               NextPhysicalDefensive(AiOf(bot), bot, 0);

    if (!YoggSaronHealedGuardianOn(bot))
        return false;

    uint32 const defensive = NextPhysicalDefensive(AiOf(bot), bot, 0);
    return defensive && !YoggSaronHoldsTankButton(bot, bot, defensive);
}

bool PressBeaconButton(Player* bot)
{
    if (Unit* mark = DeterrenceMark(bot))
    {
        bot->SetFacingTo(DeterrenceHeading(bot, mark));
        return AiOf(bot)->CastSpell(SPELL_DETERRENCE, bot);
    }

    uint32 const defensive = NextPhysicalDefensive(AiOf(bot), bot, 0);
    return defensive && !YoggSaronHoldsTankButton(bot, bot, defensive) && AiOf(bot)->CastSpell(defensive, bot);
}

bool BeaconExternalDue(Player* bot)
{
    if ((bot->getClass() != CLASS_PALADIN && !PlayerbotAI::IsHeal(bot)) || PlayerbotAI::IsTank(bot) ||
        !OnPlatformLevel(bot) || YoggSaronPaladinSacrificeHeld(bot))
        return false;

    Player* victim = ExternalVictim(bot);
    return victim && ReadyExternal(bot, victim);
}

bool CastBeaconExternal(Player* bot)
{
    Player* victim = ExternalVictim(bot);
    char const* external = victim ? ReadyExternal(bot, victim) : nullptr;
    return external && ClaimYoggSaronBeaconExternal(bot, victim) && AiOf(bot)->CastSpell(external, victim);
}
}
