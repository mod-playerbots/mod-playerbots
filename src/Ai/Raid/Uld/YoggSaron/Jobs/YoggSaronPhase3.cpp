/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPhase3.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainPace.h"
#include "YoggSaronGaze.h"
#include "YoggSaronPortals.h"
#include "YoggSaronState.h"
#include "YoggSaronTanks.h"
#include <algorithm>
#include <limits>

namespace UldYoggSaron
{
namespace
{
constexpr uint32 FULL_SANITY = 100;
constexpr float WELL_REACHED = 1.0f;
constexpr float STANDBY_REACH = 40.0f;
constexpr float STRIKE_SEARCH_RADIUS = 10.0f;

struct Dot
{
    char const* spell;
    bool refreshEarly;
};

bool IsRangedDealer(Player* bot)
{
    return PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot) && !PlayerbotAI::IsTank(bot);
}

bool StandsBeside(Player* bot) { return bot->getClass() != CLASS_HUNTER && IsRangedDealer(bot); }

std::size_t BesideIndex(Player* bot)
{
    std::vector<Player*> raiders = Raiders(bot);
    return std::count_if(raiders.begin(), std::ranges::find(raiders, bot), [bot](Player* member)
                         { return member->GetMap() == bot->GetMap() && StandsBeside(member); });
}

bool IsBesideSpot(Position const& spot)
{
    return std::ranges::any_of(ULDUAR_YOGG_SARON_PHASE_3_BESIDE_SPOTS,
                               [&spot](Position const& beside) { return &beside == &spot; });
}

bool AtStation(Player* bot, Position const& spot)
{
    if (IsBesideSpot(spot))
        return bot->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PHASE_3_BESIDE_RADIUS;

    return bot->GetDistance2d(spot.GetPositionX(), spot.GetPositionY()) <= ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS;
}

bool SanityWalkDue(Player* bot)
{
    uint32 const sanity = YoggSaronOnBrainLevel(bot) ? 0 : YoggSaronSanityOf(bot);
    Creature* well = sanity && sanity < FULL_SANITY ? YoggSaronNearestCreature(bot, NPC_SANITY_WELL) : nullptr;
    if (!well)
        return false;

    bool const topping = bot->GetDistance(well) < WELL_REACHED && !YoggSaronPortalWalkPending(bot);
    bool const wanted = topping || sanity < ULDUAR_YOGG_SARON_SANITY_LOW ||
                        (YoggSaronInPhase2(bot) && !YoggSaronPortalWalkPending(bot) &&
                         (sanity < ULDUAR_YOGG_SARON_BRAIN_TEAM_MIN_SANITY || YoggSaronPlatformIdle(bot)));
    return wanted && YoggSaronWalkMakingProgress(bot, "sanity", well->GetPosition());
}

bool SpotReachesTarget(Player* bot, Position const& spot)
{
    Unit* target = CurrentTargetOf(bot);
    if (!target || !target->IsAlive())
        return true;

    return IsBesideSpot(spot)
               ? spot.GetExactDist2d(target) <= sPlayerbotAIConfig.SpellDistance + target->GetCombatReach()
               : YoggSaronStationReaches(bot, spot, target);
}

bool LustFree(Player* bot)
{
    return bot->getClass() == CLASS_SHAMAN && !bot->HasAura(SPELL_SATED) && !bot->HasAura(SPELL_EXHAUSTION);
}

bool LustCastable(Player* bot)
{
    return (AiOf(bot)->CanCastSpell("heroism", bot) || AiOf(bot)->CanCastSpell("bloodlust", bot)) &&
           std::ranges::none_of(
               Raiders(bot), [](Player* member)
               { return member->HasAura(SPELL_HEROISM_SHAMAN) || member->HasAura(SPELL_BLOODLUST_SHAMAN); });
}

std::vector<Dot> DotsOf(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARLOCK:
            return {{"corruption", true},
                    {AiOf(bot)->HasSpell("unstable affliction") ? "unstable affliction" : "immolate", true}};
        case CLASS_PRIEST:
            return {{"vampiric touch", true}, {"shadow word: pain", true}, {"devouring plague", false}};
        case CLASS_DRUID:
            return {{"insect swarm", true}, {"moonfire", true}};
        case CLASS_HUNTER:
            return {{"serpent sting", true}};
        case CLASS_MAGE:
            return {{"living bomb", false}};
        case CLASS_SHAMAN:
            return {{"flame shock", true}};
        default:
            return {};
    }
}

bool DotWanted(Player* bot, Creature* yogg, Dot const& dot)
{
    uint32 const spellId = SpellIdOf(bot, dot.spell);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !bot->IsWithinCombatRange(yogg, info->GetMaxRange(false, bot)))
        return false;

    Aura const* aura = yogg->GetAura(spellId, bot->GetGUID());
    int32 const lead = static_cast<int32>(info->CalcCastTime(bot)) + ULDUAR_YOGG_SARON_PHASE_3_DOT_REFRESH_MS;
    return !aura || (dot.refreshEarly && aura->GetDuration() <= lead);
}

char const* DotForYogg(Player* bot)
{
    if (!IsRangedDealer(bot) || YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(bot))
        return nullptr;

    Creature* yogg = LivingYogg(bot);
    if (!yogg || YoggSaronTurnedFromGaze(bot))
        return nullptr;

    for (Dot const& dot : DotsOf(bot))
    {
        if (!DotWanted(bot, yogg, dot))
            continue;

        if (!bot->IsWithinLOSInMap(yogg))
            return nullptr;

        if (AiOf(bot)->CanCastSpell(dot.spell, yogg))
            return dot.spell;
    }

    return nullptr;
}

Creature* GuardianToStrike(Player* bot)
{
    if (YoggSaronOnBrainLevel(bot) || !YoggSaronInPhase3(bot) || YoggThorimKeeperActive(AiOf(bot)))
        return nullptr;

    bool const gaze = YoggSaronTurnedFromGaze(bot);
    Creature* yogg = gaze ? YoggSaronNearestCreature(bot, NPC_YOGG_SARON) : nullptr;
    Creature* best = nullptr;
    std::pair<std::size_t, uint32> bestRank;
    for (Creature* guardian : LivingAround(bot, {NPC_IMMORTAL_GUARDIAN}, STRIKE_SEARCH_RADIUS))
    {
        if (YoggSaronHealingCut(guardian) || !bot->IsWithinMeleeRange(guardian))
            continue;

        std::size_t const tier = YoggSaronBeaconHealOn(guardian) ? 0 : YoggSaronDrainLifeChannelling(guardian) ? 1 : 2;
        if ((tier == 2 && guardian->GetHealthPct() >= ULDUAR_YOGG_SARON_DRAIN_LIFE_HEALTH_PCT) ||
            (gaze && (!yogg || !YoggSaronOutsideGaze(bot, yogg, guardian))) ||
            !YoggSaronGuardianThreatAllows(bot, guardian, guardian->GetGUID() == bot->GetTarget()))
            continue;

        std::pair const rank(tier, guardian->GetHealth());
        if (!best || rank < bestRank)
        {
            best = guardian;
            bestRank = rank;
        }
    }

    return best;
}
}

Position const& YoggSaronPhaseThreeSpot(Player* bot)
{
    if (PlayerbotAI::IsTank(bot))
        return YoggSaronPileSpot(bot);

    if (!IsRangedDealer(bot))
        return ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT;

    Position const& station = ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT;
    std::vector<Creature*> const crushers =
        LivingAround(bot, {NPC_CRUSHER_TENTACLE}, bot->GetExactDist(&station) + STANDBY_REACH);
    auto const clearance = [&crushers](Position const& spot)
    {
        float nearest = std::numeric_limits<float>::max();
        for (Creature* crusher : crushers)
            nearest = std::min(nearest, crusher->GetExactDist2d(spot));

        return nearest;
    };

    if (StandsBeside(bot))
        for (std::size_t index = BesideIndex(bot), tried = 0; tried < ULDUAR_YOGG_SARON_PHASE_3_BESIDE_COUNT; ++tried)
        {
            Position const& spot =
                ULDUAR_YOGG_SARON_PHASE_3_BESIDE_SPOTS[(index + tried) % ULDUAR_YOGG_SARON_PHASE_3_BESIDE_COUNT];
            if (clearance(spot) >= ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS)
                return spot;
        }

    Position const* best = &station;
    float bestClearance = clearance(station);
    if (bestClearance >= ULDUAR_YOGG_SARON_PHASE_3_RANGED_CRUSHER_CLEARANCE)
        return station;

    for (Position const& spot : ULDUAR_YOGG_SARON_PHASE_3_RANGED_STANDBY_SPOTS)
    {
        float const spotClearance = clearance(spot);
        if (spotClearance >= ULDUAR_YOGG_SARON_PHASE_3_RANGED_CRUSHER_CLEARANCE)
            return spot;

        if (spotClearance > bestClearance)
        {
            best = &spot;
            bestClearance = spotClearance;
        }
    }

    return *best;
}

bool YoggSaronStationReaches(Player* bot, Position const& spot, Unit* target)
{
    float const reach = PlayerbotAI::IsMelee(bot)
                            ? sPlayerbotAIConfig.MeleeDistance + bot->GetCombatReach() + target->GetCombatReach()
                            : sPlayerbotAIConfig.SpellDistance;
    return spot.GetExactDist2d(target) - ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS <= reach;
}

bool YoggSaronBesideDealer(Player* bot)
{
    return StandsBeside(bot) && OnPlatformLevel(bot) && YoggSaronInPhase3(bot);
}

bool YoggSaronPhase3UnderBurnLine(Player* bot)
{
    Creature* yogg = YoggSaronInPhase3(bot) ? LivingYogg(bot) : nullptr;
    return yogg && yogg->GetHealthPct() < ULDUAR_YOGG_SARON_PHASE_3_BURN_PCT;
}

bool YoggSaronPhase3Burn(Player* bot)
{
    return IsRangedDealer(bot) && !YoggSaronOnBrainLevel(bot) && YoggSaronInPhase3(bot) &&
           YoggSaronPhase3UnderBurnLine(bot);
}

bool YoggSaronPhase3LustWanted(Player* bot) { return LustFree(bot) && YoggSaronInPhase3(bot) && LustCastable(bot); }

bool SanityDue(Player* bot)
{
    return InPass(bot, &YoggSaronPassReads::sanityDue, [bot] { return SanityWalkDue(bot); });
}

bool WalkToSanityWell(YoggSaronWalker& legs, Player* bot)
{
    Creature* well = YoggSaronNearestCreature(bot, NPC_SANITY_WELL);
    if (!well || !YoggSaronWalkMakingProgress(bot, "sanity", well->GetPosition()))
        return false;

    Position const spot = YoggSaronNearestCreature(bot, NPC_YOGG_SARON) ? YoggSaronBodyRoute(bot, well->GetPosition())
                                                                        : well->GetPosition();
    if (bot->GetDistance(well) >= WELL_REACHED && !YoggSaronGazeActive(bot) && !bot->IsMovementPreventedByCasting())
        YoggSaronReleaseStalledWalk(bot);

    return legs.GoTo(spot);
}

bool Phase3StationDue(Player* bot)
{
    if (!YoggSaronInPhase3(bot) || SanityDue(bot))
        return false;

    if (PlayerbotAI::IsTank(bot))
        return bot->GetDistance(YoggSaronPileSpot(bot)) > ULDUAR_YOGG_SARON_PHASE_3_TANK_LEASH;

    if (YoggSaronAreaTauntElected(bot) || YoggSaronAreaTauntHolder(bot))
        return false;

    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    return !AtStation(bot, spot) && SpotReachesTarget(bot, spot) &&
           YoggSaronWalkMakingProgress(bot, "station", spot);
}

bool WalkToPhase3Station(YoggSaronWalker& legs, Player* bot)
{
    Position const& spot = YoggSaronPhaseThreeSpot(bot);
    if (!PlayerbotAI::IsTank(bot) && !SpotReachesTarget(bot, spot))
        return false;

    if (bot->GetExactDist2d(spot) > ULDUAR_YOGG_SARON_NITRO_MIN_WALK &&
        !bot->HasAura(EncounterHelpers::NITRO_BOOSTS_SPEED_SPELL))
        EncounterHelpers::UseNitroBoosts(bot);

    return legs.GoTo(YoggSaronBodyRoute(bot, spot));
}

bool Phase3LustDue(Player* bot) { return YoggSaronPhase3LustWanted(bot) && YoggSaronPhase3UnderBurnLine(bot); }

bool BrainLustDue(Player* bot)
{
    YoggSaronEncounterState const* state = LustFree(bot) ? YoggSaronStateOf(bot) : nullptr;
    if (!state || !state->brainLust || YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_BRAIN || !YoggSaronInPhase2(bot))
        return false;

    Unit* target = CurrentTargetOf(bot);
    return target && target->GetEntry() == NPC_BRAIN &&
           bot->IsWithinDistInMap(target, sPlayerbotAIConfig.SpellDistance) &&
           YoggSaronBrainPace::LustWorth(YoggSaronInduceMadnessLeftMs(bot), YoggSaronExitLeadMs(bot)) &&
           LustCastable(bot);
}

bool CastLust(Player* bot) { return TryCast(bot, "heroism", bot) || TryCast(bot, "bloodlust", bot); }

bool YoggDotDue(Player* bot) { return DotForYogg(bot); }

bool CastYoggDot(Player* bot)
{
    char const* spell = DotForYogg(bot);
    return spell && AiOf(bot)->CastSpell(spell, LivingYogg(bot));
}

bool MortalStrikeDue(Player* bot)
{
    if (bot->getClass() != CLASS_WARRIOR)
        return false;

    uint32 const spellId = SpellIdOf(bot, "mortal strike");
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && !bot->GetSpellHistory()->HasCooldown(spellId) &&
           info->CalcPowerCost(bot, info->GetSchoolMask()) <= static_cast<int32>(bot->GetPower(POWER_RAGE)) &&
           GuardianToStrike(bot);
}

bool StrikeMortally(Player* bot)
{
    Creature* guardian = GuardianToStrike(bot);
    return guardian && TryCast(bot, "mortal strike", guardian);
}
}
