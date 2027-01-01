/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaBurn.h"
#include "Creature.h"
#include "FreyaHazards.h"
#include "FreyaSpores.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "UldScripts.h"
#include <algorithm>
#include <cmath>

namespace UldFreya
{
namespace
{
constexpr uint32 ULDUAR_FREYA_STACKS_WITH_A_WAVE_TO_COME = 45;
constexpr uint32 BURN_SCAN_MS = 250;
constexpr float BURN_SEARCH_RADIUS = 80.0f;
constexpr float SPORE_PILE_RADIUS = 2.5f;

constexpr float TANK_PAST_SPORE = 5.0f;
constexpr float BOSS_PARKED_RANGE = 4.5f;
constexpr float SPORE_COVER_RANGE = 5.5f;
constexpr float COVER_STAND_RANGE = 5.0f;

constexpr float SPORE_SERVES_FREYA_RANGE = 12.0f;
constexpr uint32 SPORE_DRAG_MS = 6000;

constexpr float MELEE_FLANK_RANGE = 3.5f;
constexpr float MELEE_FLANK_ANGLE = static_cast<float>(M_PI) * 0.65f;

enum class SporeRank : uint8
{
    None,
    InBeam,
    Open
};

struct BurnField
{
    bool conservatorOnly = false;
    std::vector<Creature*> spores;
    Hazards beams;
    Hazards bombs;

    SporeRank Rank(Position const& spot) const
    {
        if (!Clear(spot, bombs))
            return SporeRank::None;

        return Clear(spot, beams) ? SporeRank::Open : SporeRank::InBeam;
    }
};

BurnField ReadBurnField(Player* bot, Unit* freya)
{
    BurnField field;
    bool otherAdds = false;
    for (Creature* add : CreaturesAround(bot, freya, BURN_SEARCH_RADIUS,
                                         {NPC_ANCIENT_CONSERVATOR, NPC_DETONATING_LASHER, NPC_SNAPLASHER,
                                          NPC_STORM_LASHER, NPC_ANCIENT_WATER_SPIRIT, NPC_HEALTHY_SPORE,
                                          NPC_FREYA_SUN_BEAM, NPC_FREYA_UNSTABLE_SUN_BEAM}))
        switch (add->GetEntry())
        {
            case NPC_ANCIENT_CONSERVATOR:
                field.conservatorOnly = true;
                break;
            case NPC_HEALTHY_SPORE:
                if (add->HasAura(SPELL_SPORE_AUTO_GROW))
                    field.spores.push_back(add);
                break;
            case NPC_FREYA_SUN_BEAM:
            case NPC_FREYA_UNSTABLE_SUN_BEAM:
                field.beams.emplace_back(add->GetPosition(), ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS);
                break;
            default:
                otherAdds = true;
                break;
        }

    field.conservatorOnly = field.conservatorOnly && !otherAdds;
    field.bombs = Bombs(bot, BURN_SEARCH_RADIUS, ULDUAR_FREYA_NATURE_BOMB_CLEAR_RADIUS, freya);
    return field;
}

bool FreyaServedBy(Unit* freya, Position const& spore)
{
    return !freya->isMoving() && freya->GetExactDist2d(spore) <= SPORE_SERVES_FREYA_RANGE;
}

void UpdateBurnSpore(FreyaBurnState& burn, Unit* freya, BurnField const& field)
{
    Position const& spore = burn.spore;
    bool const served = burn.sporeMs && FreyaServedBy(freya, spore);
    if (served)
        burn.apart = false;

    bool const leftBehind =
        burn.sporeMs && GetMSTimeDiffToNow(burn.sporeMs) >= SPORE_DRAG_MS && !freya->isMoving() && !served;
    bool const stillThere =
        burn.sporeMs && std::ranges::any_of(field.spores, [&spore](Creature* grown)
                                            { return grown->GetExactDist2d(spore) <= SPORE_PILE_RADIUS; });
    SporeRank const rank = stillThere ? field.Rank(spore) : SporeRank::None;
    if (rank == SporeRank::Open && !leftBehind)
        return;

    auto const key = [&field](Creature* grown)
    { return std::pair(-int32(field.Rank(*grown)), -int64(grown->GetGUID().GetCounter())); };
    Creature* best = Lowest(
        field.spores,
        [&](Creature* grown)
        {
            return field.Rank(*grown) != SporeRank::None &&
                   (!leftBehind || freya->GetExactDist2d(grown) <= SPORE_SERVES_FREYA_RANGE);
        },
        key);
    if (leftBehind && !best)
        burn.apart = true;

    if (best && (leftBehind || field.Rank(*best) > rank))
    {
        burn.spore = Position(best->GetPositionX(), best->GetPositionY(), best->GetPositionZ());
        burn.sporeMs = getMSTime();
    }
    else if (rank == SporeRank::None)
    {
        burn.spore = Position();
        burn.sporeMs = 0;
    }
}

FreyaBurnState const* BurnOf(Player* bot)
{
    FreyaBurnState const* burn = BurnStateOf(bot);
    return burn && burn->burning ? burn : nullptr;
}

Position FlankIn(Unit* freya, Position const& spore, float side)
{
    Point const flank = Ahead(At(freya), freya->GetOrientation() + side, MELEE_FLANK_RANGE);
    return SporeStand(Position(flank.x, flank.y), spore, COVER_STAND_RANGE);
}

std::optional<Position> MeleeSpotOn(Player* bot, Unit* freya, FreyaBurnState const& burn)
{
    Position const spore = burn.spore;
    if (!Clear(spore, Beams(bot, ULDUAR_FREYA_HAZARD_SEARCH_RADIUS, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS)))
        return std::nullopt;

    if (!FreyaServedBy(freya, spore))
    {
        if (GetMSTimeDiffToNow(burn.sporeMs) >= SPORE_DRAG_MS && !freya->isMoving())
            return std::nullopt;

        return SporeStand(*bot, spore, ULDUAR_FREYA_SPORE_STAND_RANGE);
    }

    float const off = freya->GetExactDist2d(spore);
    if (off > BOSS_PARKED_RANGE)
        return SporeStand(*freya, spore, std::min(COVER_STAND_RANGE, off - MELEE_FLANK_RANGE));

    Position const left = FlankIn(freya, spore, MELEE_FLANK_ANGLE);
    Position const right = FlankIn(freya, spore, -MELEE_FLANK_ANGLE);
    return bot->GetExactDist2d(right) < bot->GetExactDist2d(left) ? right : left;
}
}

void UpdateBurn(FreyaBurnState& burn, Player* bot)
{
    if (burn.scanMs && GetMSTimeDiffToNow(burn.scanMs) < BURN_SCAN_MS)
        return;

    burn.scanMs = getMSTime();
    Unit* freya = ViewOf(bot).freya;
    Aura const* attuned = freya->GetAura(SPELL_ATTUNED_TO_NATURE);
    burn.stacks = attuned ? attuned->GetStackAmount() : 0;
    if (burn.stacks < ULDUAR_FREYA_STACKS_WITH_A_WAVE_TO_COME)
    {
        BurnField const field = ReadBurnField(bot, freya);
        if (field.conservatorOnly)
        {
            burn.burning = true;
            UpdateBurnSpore(burn, freya, field);
            return;
        }
    }

    burn.burning = false;
    burn.apart = false;
    burn.spore = Position();
    burn.sporeMs = 0;
}

bool IsFreyaBurn(PlayerbotAI* botAI) { return Burning(botAI->GetBot()); }

bool Burning(Player* bot) { return BurnOf(bot); }

bool TakesFreyaInBurn(Player* bot)
{
    FreyaBurnState const* burn = BurnOf(bot);
    return burn && !(burn->apart && ViewOf(bot).melee);
}

Position BurnSpore(Player* bot)
{
    FreyaBurnState const* burn = BurnOf(bot);
    return burn ? burn->spore : Position();
}

bool BossParked(Player* tank, Unit* freya, Position const& spore)
{
    return freya->GetExactDist2d(spore) <= BOSS_PARKED_RANGE && tank->GetExactDist2d(spore) <= SPORE_COVER_RANGE;
}

Position BurnTankSpot(Player* tank, Unit* freya, Position const& spore)
{
    Point const at{spore.GetPositionX(), spore.GetPositionY()};
    Point const past = Ahead(at, Bearing(At(freya), at), TANK_PAST_SPORE);
    Position const floor =
        EncounterHelpers::ValidateStaticFloorPoint(tank, Position(past.x, past.y, spore.GetPositionZ()));
    return floor.GetExactDist2d(spore) <= SPORE_COVER_RANGE ? floor : spore;
}

bool BurnTankSpotOpen(Player* bot, Position const& spot)
{
    float const reach = bot->GetExactDist2d(spot) + ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS;
    return !WalkBombed(bot, spot) && Clear(spot, Beams(bot, reach, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS));
}

std::optional<Position> BurnMeleeSpot(Player* bot)
{
    FreyaBurnState const* burn = ViewOf(bot).melee && !ViewOf(bot).tank ? BurnOf(bot) : nullptr;
    if (!burn || !burn->sporeMs)
        return std::nullopt;

    Unit* freya = Hostile(bot, NPC_FREYA);
    if (!freya || freya->GetVictim() == bot || CurrentTargetOf(bot) != freya || bot->HasAura(SPELL_NATURES_FURY_10) ||
        bot->HasAura(SPELL_NATURES_FURY_25))
        return std::nullopt;

    return Once(ViewOf(bot).burnSpot, [&] { return MeleeSpotOn(bot, freya, *burn); });
}

bool OffBurnSpot(Player* bot, Position const& spot)
{
    if (WalkBombed(bot, spot))
        return false;

    Position const spore = BurnSpore(bot);
    if (bot->GetExactDist2d(spore) > SPORE_COVER_RANGE)
        return true;

    Unit* freya = Hostile(bot, NPC_FREYA);
    if (!freya || !FreyaServedBy(freya, spore))
        return false;

    return !bot->IsWithinMeleeRange(freya) ||
           (freya->GetExactDist2d(spore) <= BOSS_PARKED_RANGE && freya->HasInArc(static_cast<float>(M_PI), bot) &&
            bot->GetExactDist2d(spot) > 1.0f);
}

bool StandsInBurn(Player* bot) { return BurnMeleeSpot(bot).has_value(); }

bool HoldsBurnReach(Player* bot)
{
    std::optional<Position> const spot = BurnMeleeSpot(bot);
    return spot && (OffBurnSpot(bot, *spot) || !FreyaServedBy(Hostile(bot, NPC_FREYA), BurnSpore(bot)));
}

bool TanksBurn(Player* bot) { return BurnSpore(bot) != Position(); }
}
