/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleCommon.h"
#include "Creature.h"
#include "Playerbots.h"

namespace UldRazorscale
{
namespace
{
constexpr float ARENA_LIST_RADIUS = 150.0f;
constexpr float SIGHT = 100.0f;

std::vector<uint32> const LISTED = {UNIT_DEVOURING_FLAME, UNIT_DARK_RUNE_SENTINEL, UNIT_DARK_RUNE_WATCHER,
                                    UNIT_DARK_RUNE_GUARDIAN};
RaidCreatureList arenaCreatures(Position(RAZORSCALE_ARENA_CENTER.x, RAZORSCALE_ARENA_CENTER.y, RAZORSCALE_LANDING_Z),
                                ARENA_LIST_RADIUS, LISTED);
}

bool RazorscaleBossHelper::IsGroundPhaseFor(Unit* boss)
{
    return boss && boss->IsAlive() && !IsAirborne(boss) &&
           boss->GetHealthPct() < RAZORSCALE_PERMANENT_GROUND_HEALTH_PCT && !boss->HasAura(SPELL_STUN_AURA);
}

bool RazorscaleBossHelper::IsFlyingPhaseFor(Unit* boss) { return boss && !IsGroundPhaseFor(boss); }

RazorscaleView& RazorscaleScan::View()
{
    if (_tick != WorldTick())
    {
        AiObjectContext* context = _botAI->GetAiObjectContext();
        Unit* boss = AI_VALUE2(Unit*, "find target", "razorscale");
        _view = RazorscaleView();
        _view.boss = boss && boss->IsAlive() ? boss : nullptr;
        _tick = WorldTick();
    }

    return _view;
}

RazorscaleView& ViewOf(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(RazorscaleScan*, "razorscale scan")->View();
}

bool IsAirborne(Unit* boss) { return boss->GetPositionZ() >= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD; }

std::vector<Creature*> const& CreaturesNear(Player* bot)
{
    return Once(ViewOf(bot).creatures, [bot] { return arenaCreatures.Near(bot, LISTED, SIGHT); });
}

std::vector<Creature*> CreaturesNear(Player* bot, uint32 entry)
{
    std::vector<Creature*> found = CreaturesNear(bot);
    std::erase_if(found, [entry](Creature* creature) { return creature->GetEntry() != entry; });
    return found;
}

std::vector<float> Fan(float middle, float step, int stepsPerSide)
{
    std::vector<float> bearings{middle};
    // Whole steps on purpose: summing the step as a float overshoots and drops the two widest bearings.
    for (int i = 1; i <= stepsPerSide; ++i)
        for (float sign : {1.0f, -1.0f})
            bearings.push_back(middle + sign * static_cast<float>(i) * step);

    return bearings;
}
}
