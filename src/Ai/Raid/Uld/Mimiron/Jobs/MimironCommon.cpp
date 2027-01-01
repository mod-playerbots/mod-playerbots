/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironCommon.h"
#include "Creature.h"
#include "Playerbots.h"
#include "Spell.h"
#include "UldHardMode.h"
#include "Vehicle.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace UldMimiron
{
const Position ULDUAR_MIMIRON_ROOM_CENTER = Position(2744.65f, 2569.46f, 364.32f);
const Position ULDUAR_MIMIRON_PHASE3_STAGE = Position(2762.65f, 2569.46f, 364.31f);
const Position ULDUAR_MIMIRON_PHASE4_TANK_SPOT = Position(2744.5754f, 2570.8657f, 364.3138f);
const Position ULDUAR_MIMIRON_PHASE1_TANK_SPOT = Position(2691.5762f, 2568.5315f, 364.3138f);
const Position ULDUAR_MIMIRON_POCKET_NORTH = Position(2776.1826f, 2620.5151f, 364.3138f);
const Position ULDUAR_MIMIRON_POCKET_SOUTH = Position(2776.1826f, 2518.4049f, 364.3138f);
const std::array<Position, 2> ULDUAR_MIMIRON_PHASE1_STACK_SPOTS = {
    Position(2716.0465f, 2579.9422f, 364.3138f),
    Position(2717.6562f, 2561.5434f, 364.3138f),
};
const std::array<Position, 3> ULDUAR_MIMIRON_ASSAULT_PADS = {
    Position(2715.5f, 2569.34f, 364.314f),
    Position(2765.33f, 2534.48f, 364.314f),
    Position(2765.11f, 2604.1f, 364.314f),
};

namespace
{
RaidTickViews<MimironView> tickViews;
RaidCreatureList roomCreatures(
    ULDUAR_MIMIRON_ROOM_CENTER, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE,
    {NPC_LEVIATHAN_MKII, NPC_VX001, NPC_AERIAL_COMMAND_UNIT, NPC_LEVIATHAN_MKII_CANNON, NPC_MIMIRON_DB_TARGET,
     NPC_BURST_TARGET, NPC_MAGNETIC_CORE, NPC_PROXIMITY_MINE, NPC_ROCKET_STRIKE_N, NPC_BOMB_BOT, NPC_JUNK_BOT,
     NPC_ASSAULT_BOT, NPC_BOT_SUMMON_TRIGGER, NPC_EMERGENCY_FIRE_BOT, NPC_FROST_BOMB, NPC_FLAMES_SPREAD,
     NPC_FLAMES_INITIAL});

Unit* FirstOf(std::vector<Unit*> const& units, uint32 entry)
{
    auto const found = std::ranges::find(units, entry, [](Unit* unit) { return unit->GetEntry(); });
    return found != units.end() ? *found : nullptr;
}

bool Joined(MimironView const& view)
{
    if (Unit* seated = view.vx001 ? view.vx001 : view.acu)
        return seated->GetVehicleBase() != nullptr;

    Vehicle* kit = view.mkII ? view.mkII->GetVehicleKit() : nullptr;
    Unit* passenger = kit ? kit->GetPassenger(3) : nullptr;
    return passenger && passenger->GetEntry() == NPC_VX001;
}

MimironView Look(Player* bot)
{
    PlayerbotAI* botAI = AiOf(bot);
    AiObjectContext* context = botAI->GetAiObjectContext();

    MimironView view;
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets no los"))
        if (Unit* unit = botAI->GetUnit(guid); unit && unit->IsAlive())
            view.targets.push_back(unit);

    view.mkII = FirstOf(view.targets, NPC_LEVIATHAN_MKII);
    view.vx001 = FirstOf(view.targets, NPC_VX001);
    view.acu = FirstOf(view.targets, NPC_AERIAL_COMMAND_UNIT);
    view.phase4 = Joined(view);
    view.firefighter = FirefighterOn(bot);
    view.nearRoom = NearRoom(bot);
    view.mainTank = PlayerbotAI::IsMainTank(bot);
    view.ranged = PlayerbotAI::IsRanged(bot);
    return view;
}
}

bool MimironView::Engaged() const
{
    return (mkII && mkII->IsInCombat()) || (vx001 && vx001->IsInCombat()) || (acu && acu->IsInCombat());
}

MimironView& ViewOf(Player* bot) { return tickViews.Of(bot, &Look); }

void ForgetView(Player* bot) { tickViews.Forget(bot); }

std::vector<Unit*> TargetsOf(Player* bot, uint32 entry)
{
    std::vector<Unit*> units;
    std::ranges::copy_if(ViewOf(bot).targets, std::back_inserter(units),
                         [entry](Unit* unit) { return unit->GetEntry() == entry; });
    return units;
}

std::vector<Creature*> RoomUnits(Player* bot, std::vector<uint32> const& entries, float range)
{
    return roomCreatures.Near(bot, entries, range);
}

Creature* NearestUnit(Player* bot, uint32 entry, float range)
{
    return Lowest(
        RoomUnits(bot, {entry}, range), [&](Creature* unit) { return bot->IsWithinDist(unit, range); },
        [&](Creature* unit) { return bot->GetDistance(unit); });
}

Creature* StagedUnit(Player* bot, uint32 entry)
{
    return NearestUnit(bot, entry, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
}

Creature* StagingFocus(Player* bot)
{
    Creature* vx001 = StagedUnit(bot, NPC_VX001);
    if (vx001 && vx001->GetVehicleBase())
        return vx001;

    Creature* acu = StagedUnit(bot, NPC_AERIAL_COMMAND_UNIT);
    return acu ? acu : vx001;
}

Creature* AssaultBeam(Player* bot)
{
    auto const onPad = [](Creature* beam)
    {
        return std::ranges::any_of(ULDUAR_MIMIRON_ASSAULT_PADS,
                                   [beam](Position const& pad)
                                   { return Within(At(beam), PointOf(pad), ULDUAR_MIMIRON_ASSAULT_PAD_RADIUS); });
    };
    return NearestTo(bot, RoomUnits(bot, {NPC_BOT_SUMMON_TRIGGER}, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE), onPad);
}

bool NearRoom(Player* bot)
{
    return bot->GetMapId() == ULDUAR_MAP_ID &&
           bot->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER) <= ULDUAR_MIMIRON_STAGING_SEARCH_RANGE;
}

bool InRoom(Player* player)
{
    return player->GetMapId() == ULDUAR_MAP_ID &&
           player->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER) <= ULDUAR_MIMIRON_ROOM_FLOOR_RADIUS &&
           std::fabs(player->GetPositionZ() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()) <=
               ULDUAR_MIMIRON_FLOOR_TOLERANCE;
}

bool FirefighterOn(Player* bot) { return IsMimironHardModeActive(AiOf(bot)); }

float SpinningUpSeconds(Unit* vx001)
{
    Spell* spinningUp = vx001->FindCurrentSpellBySpellId(SPELL_SPINNING_UP);
    return spinningUp ? std::max(0.0f, static_cast<float>(spinningUp->GetCastTimeRemaining()) / IN_MILLISECONDS)
                      : -1.0f;
}

bool BarrageUp(Unit* vx001)
{
    return vx001 && (SpinningUpSeconds(vx001) >= 0.0f || vx001->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1) ||
                     vx001->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_2));
}
}
