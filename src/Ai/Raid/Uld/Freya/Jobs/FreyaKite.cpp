/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaKite.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldFreya
{
namespace
{
constexpr uint32 ULDUAR_FREYA_SNAPLASHER_KITE_LATCH_MS = 1000;
constexpr float ULDUAR_FREYA_SNAPLASHER_KITE_CLEAR = 10.0f;
}

Unit* KitedSnaplasher(Player* bot)
{
    if (ViewOf(bot).tank)
        return nullptr;

    return Once(ViewOf(bot).kited,
                [bot]() -> Unit*
                {
                    std::vector<Unit*> const& hostiles = Hostiles(bot);
                    auto const found = std::ranges::find_if(
                        hostiles, [bot](Unit* unit)
                        { return unit->GetEntry() == NPC_SNAPLASHER && unit->GetVictim() == bot; });
                    Unit* chaser = found != hostiles.end() ? *found : nullptr;
                    return chaser && chaser->GetSpeed(MOVE_RUN) < bot->GetSpeed(MOVE_RUN) ? chaser : nullptr;
                });
}

Hazards KiteRing(Player* bot, float margin)
{
    Unit* snaplasher = KitedSnaplasher(bot);
    return snaplasher ? Hazards{{snaplasher->GetPosition(), snaplasher->GetMeleeRange(bot) + margin}} : Hazards();
}

bool InKiteRing(Player* bot) { return ViewOf(bot).freya && !Clear(*bot, KiteRing(bot)); }

bool RunFromSnaplasher(RaidWalkAction& walk, Player* bot)
{
    if (!InKiteRing(bot))
        return false;

    FreyaHop& hop = MemoryOf(bot).kite;
    if (CannotWalk(bot))
        return Drop(hop);

    Hazards const hazards = EscapeHazards(bot);
    if (Hopping(bot, hop, ULDUAR_FREYA_SNAPLASHER_KITE_LATCH_MS) && Clear(hop.spot, Join(hazards, KiteRing(bot))))
        return true;

    Unit* snaplasher = KitedSnaplasher(bot);
    Hazards const ring = KiteRing(bot, ULDUAR_FREYA_SNAPLASHER_KITE_CLEAR);
    float const gap = Distance(At(snaplasher), At(bot));
    float const away = gap > CONTACT_DISTANCE ? Bearing(At(snaplasher), At(bot)) : bot->GetOrientation() + RAID_PI;
    Point const run = Ahead(At(bot), away, ring.front().second);
    Position const ahead(run.x, run.y);
    HazardCircle const swing(snaplasher->GetPosition(),
                             std::max(0.0f, std::min(gap, snaplasher->GetMeleeRange(bot)) - CONTACT_DISTANCE));
    FreyaSweep sweep(bot);
    sweep.Or(Join(hazards, ring), &ahead,
             [&](float x, float y) { return !EncounterHelpers::SegmentCrossesCircle(*bot, Position(x, y), swing); });
    return HopTo(walk, bot, hop, sweep.spot);
}
}
