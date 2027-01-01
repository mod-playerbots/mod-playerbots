/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaDodges.h"
#include "FreyaBurn.h"
#include "FreyaHazards.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Spell.h"
#include "Timer.h"

namespace UldFreya
{
namespace
{
constexpr float SEARCH = ULDUAR_FREYA_HAZARD_SEARCH_RADIUS;
constexpr float BLAST = ULDUAR_FREYA_NATURE_BOMB_BLAST_RADIUS;
constexpr float AVOID = ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS;
constexpr float CLEAR = ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS;

constexpr uint32 ULDUAR_FREYA_NATURE_BOMB_LATCH_MS = 7000;
constexpr uint32 ULDUAR_FREYA_MELEE_REACH_RETRY_MS = 500;
constexpr uint32 ULDUAR_FREYA_SUNBEAM_LATCH_MS = 1500;
constexpr float ULDUAR_FREYA_SUNBEAM_AVOID_RADIUS = 11.0f;
constexpr float ULDUAR_FREYA_SUNBEAM_CLEAR_RADIUS = 13.0f;

Position StepOffBombs(Player* bot, Hazards const& bombs)
{
    Point sum;
    uint32 covering = 0;
    for (auto const& [bomb, keep] : bombs)
    {
        if (bot->GetExactDist2d(bomb) >= keep)
            continue;

        sum = {sum.x + bomb.GetPositionX(), sum.y + bomb.GetPositionY()};
        ++covering;
    }

    if (!covering)
        return Position();

    Point const centre = {sum.x / covering, sum.y / covering};
    float const bearing =
        Distance(centre, At(bot)) > CONTACT_DISTANCE ? Bearing(centre, At(bot)) : bot->GetOrientation();
    auto [x, y] = Ahead(At(bot), bearing, CLEAR);
    float z = bot->GetPositionZ();
    bool const passable = bot->GetMap()->CheckCollisionAndGetValidCoords(
        bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z);
    return passable ? Position(x, y, z) : Position();
}

Position DragToward(Player* bot, Unit* freya)
{
    Position const burnSpore = BurnSpore(bot);
    if (burnSpore != Position())
        return burnSpore;

    Player* anchor = freya->GetExactDist2d(ULDUAR_FREYA_TANK_ANCHOR) <= ULDUAR_FREYA_TANK_LEASH ? CampAnchor(bot)
                                                                                               : nullptr;
    if (!anchor || Distance(At(anchor), At(freya)) <= 0.0f)
        return ULDUAR_FREYA_TANK_ANCHOR;

    Point const away = Ahead(At(freya), Bearing(At(anchor), At(freya)), SEARCH);
    return Position(away.x, away.y, freya->GetPositionZ());
}
}

bool NearNatureBomb(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    return view.freya && !view.tank && BombWithin(bot, bot, SEARCH);
}

bool LeaveNatureBomb(RaidWalkAction& walk, Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    FreyaHop& hop = MemoryOf(bot).bomb;
    bool const latched = Latched(hop, ULDUAR_FREYA_NATURE_BOMB_LATCH_MS);
    if (!NearNatureBomb(bot) || !(latched || BombWithin(bot, bot, AVOID)))
        return FinishHop(walk, bot, hop);

    Hazards const bombs = Bombs(bot, SEARCH, AVOID);
    if (CannotWalk(bot) || bombs.empty())
        return Drop(hop) || walk.LetGo();

    Hazards const hazards = EscapeHazards(bot);
    bool const spotClear = latched && Clear(hop.spot, hazards);
    if (spotClear && Hopping(bot, hop, ULDUAR_FREYA_NATURE_BOMB_LATCH_MS))
        return true;

    Position const from = bot->GetPosition();
    Unit* freya = view.melee ? view.freya : nullptr;
    float const reach = freya ? bot->GetMeleeRange(freya) - 1.0f : 0.0f;
    Hazards const walkBombs = Bombs(bot, SEARCH + AVOID, AVOID);
    auto const inReach = [&](float x, float y) { return freya->GetExactDist2d(x, y) <= reach; };
    auto const walkClear = [&](float x, float y) { return !WalkCrosses(from, Position(x, y), walkBombs); };
    auto const inReachWalkClear = [&](float x, float y) { return inReach(x, y) && walkClear(x, y); };

    FreyaSweep sweep(bot);
    if (Clear(from, bombs))
    {
        if (!view.melee || !spotClear || Clear(hop.origin, bombs))
            return Drop(hop) || FinishHop(walk, bot, hop);

        if (bot->IsWithinMeleeRange(freya))
            return false;

        if (!freya->isMoving() &&
            (!hop.retryMs || GetMSTimeDiffToNow(hop.retryMs) >= ULDUAR_FREYA_MELEE_REACH_RETRY_MS))
        {
            hop.retryMs = getMSTime();
            sweep.Or(hazards, freya, inReachWalkClear);
            if (sweep.spot != Position())
                StepTo(walk, bot, hop, sweep.spot, MovementPriority::MOVEMENT_FORCED);
        }
        return true;
    }

    if (freya)
        sweep.Or(hazards, freya, inReachWalkClear);

    sweep.Or(hazards, nullptr, walkClear);
    if (freya)
        sweep.Or(hazards, freya, inReach);

    sweep.Or(hazards);
    for (float const keep : {CLEAR, AVOID + 1.0f, BLAST})
        sweep.Or(Bombs(bot, SEARCH, keep));

    if (freya)
        sweep.OrStaticFloor(hazards, freya, inReachWalkClear);

    sweep.OrStaticFloor(hazards, nullptr, walkClear);
    sweep.OrStaticFloor(Bombs(bot, SEARCH, AVOID + 1.0f));
    return HopTo(walk, bot, hop, sweep.spot != Position() ? sweep.spot : StepOffBombs(bot, bombs));
}

bool TankByNatureBomb(Player* bot)
{
    Unit* freya = ViewOf(bot).freya;
    return freya && PlayerbotAI::IsMainTank(bot) &&
           (BombWithin(bot, bot, AVOID) || (freya->GetVictim() == bot && BombWithin(bot, freya, AVOID)));
}

bool DragOffNatureBomb(RaidWalkAction& walk, Player* bot)
{
    if (!TankByNatureBomb(bot))
        return false;

    FreyaHop& hop = MemoryOf(bot).tankBomb;
    Hazards const bombs = Bombs(bot, SEARCH);
    if (CannotWalk(bot) || bombs.empty())
        return Drop(hop) || walk.LetGo();

    if (Hopping(bot, hop) && Booked(walk, hop) && Clear(hop.spot, bombs))
        return true;

    Unit* freya = ViewOf(bot).freya;
    Position const toward = DragToward(bot, freya);
    Hazards const hazards = Pools(bot, SEARCH);
    FreyaSweep sweep(bot);
    if (freya->GetVictim() == bot)
    {
        float const gap = bot->GetExactDist2d(freya);
        Hazards const nearHer = Bombs(bot, SEARCH + gap + CLEAR);
        auto const freyaEndsClear = [&](float x, float y)
        {
            float const chase = freya->GetExactDist2d(x, y);
            float const keep = chase > gap ? gap / chase : 1.0f;
            return Clear(Position(x + (freya->GetPositionX() - x) * keep, y + (freya->GetPositionY() - y) * keep),
                         nearHer);
        };
        sweep.Or(hazards, &toward, freyaEndsClear);
    }

    if (sweep.spot == Position() && !BombWithin(bot, bot, AVOID))
        return Drop(hop) || walk.LetGo();

    sweep.Or(hazards, &toward);
    sweep.Or(bombs);
    sweep.Or(Bombs(bot, SEARCH, AVOID + 1.0f));
    sweep.OrStaticFloor(hazards, &toward);
    sweep.OrStaticFloor(Bombs(bot, SEARCH, AVOID + 1.0f));
    return HopTo(walk, bot, hop, sweep.spot);
}

bool InSunBeam(Player* bot)
{
    return SunBeamWithin(bot, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS) &&
           !Beams(bot, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS).empty();
}

bool LeaveSunBeam(RaidWalkAction& walk, Player* bot)
{
    if (!InSunBeam(bot))
        return false;

    FreyaHop& hop = MemoryOf(bot).sunBeam;
    if (CannotWalk(bot))
        return Drop(hop);

    Hazards const beams = Beams(bot, SEARCH);
    if (Hopping(bot, hop) && Booked(walk, hop) && Clear(hop.spot, beams))
        return true;

    Unit* freya = ViewOf(bot).freya;
    FreyaSweep sweep(bot);
    sweep.Or(EscapeHazards(bot), freya);
    sweep.Or(beams, freya);
    sweep.Or(Beams(bot, SEARCH, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS + 1.0f), freya);
    return HopTo(walk, bot, hop, sweep.spot);
}

Unit* SunbeamToLeave(Player* bot)
{
    FreyaView const& view = ViewOf(bot);
    if (!view.freya || view.tank || !(view.rangedDps || view.heal) || !view.freya->HasUnitState(UNIT_STATE_CASTING))
        return nullptr;

    Spell* spell = view.freya->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    uint32 const spellId = spell ? spell->m_spellInfo->Id : 0;
    if (spellId != SPELL_FREYA_SUNBEAM_10 && spellId != SPELL_FREYA_SUNBEAM_25)
        return nullptr;

    Unit* target = ObjectAccessor::GetUnit(*view.freya, spell->m_targets.GetUnitTargetGUID());
    return target && target != bot && bot->GetExactDist2d(target) <= ULDUAR_FREYA_SUNBEAM_AVOID_RADIUS ? target
                                                                                                       : nullptr;
}

bool LeaveSunbeamTarget(RaidWalkAction& walk, Player* bot)
{
    Unit* target = SunbeamToLeave(bot);
    if (!target)
        return false;

    FreyaHop& hop = MemoryOf(bot).sunbeam;
    if (CannotWalk(bot))
        return Drop(hop);

    Hazards const sunbeam = {{target->GetPosition(), ULDUAR_FREYA_SUNBEAM_CLEAR_RADIUS}};
    if (Hopping(bot, hop, ULDUAR_FREYA_SUNBEAM_LATCH_MS) && Clear(hop.spot, sunbeam))
        return true;

    Unit* freya = ViewOf(bot).freya;
    FreyaSweep sweep(bot);
    sweep.Or(Join(EscapeHazards(bot), sunbeam), freya);
    sweep.Or(Join(EscapeLashers(bot), sunbeam), freya);
    sweep.Or(sunbeam, freya);
    return HopTo(walk, bot, hop, sweep.spot);
}
}
