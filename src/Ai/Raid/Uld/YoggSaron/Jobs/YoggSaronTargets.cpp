/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronTargets.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "UldHardMode.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronGaze.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronNova.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronPile.h"
#include "YoggSaronSara.h"
#include "YoggSaronShare.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTentacles.h"
#include <algorithm>
#include <limits>
#include <tuple>
#include <unordered_map>

namespace UldYoggSaron
{
namespace
{
constexpr std::size_t NO_TIER = std::numeric_limits<std::size_t>::max();
constexpr std::size_t TIERS = 8;

bool IsFocused(Unit* unit) { return unit->GetEntry() == NPC_GUARDIAN_OF_YS || IsImmortalGuardian(unit); }

struct Judge
{
    explicit Judge(Player* bot) : bot(bot), melee(PlayerbotAI::IsMelee(bot)) {}

    bool Thorim()
    {
        return Once(_thorim, [this] { return YoggThorimKeeperActive(AiOf(bot)); });
    }

    bool Gazing()
    {
        return Once(_gazing, [this] { return YoggSaronTurnedFromGaze(bot); });
    }

    bool Phase3Melee()
    {
        return Once(phase3Melee, [this] { return !below && melee && YoggSaronInPhase3(bot); });
    }

    std::size_t TierOf(Unit* unit);
    bool Allows(Unit* unit);
    bool AllowsNow(Unit* unit);

    Player* const bot;
    bool const melee;
    bool below = false;
    bool ranged = false;
    bool burn = false;
    std::optional<bool> phase3Melee;

private:
    bool StationReaches(Unit* tentacle);
    bool AllowsTentacle(Unit* tentacle);
    bool AllowsGuardian(Unit* guardian);
    bool AllowsEntry(Unit* unit);

    std::optional<bool> _thorim;
    std::optional<bool> _gazing;
    std::optional<bool> _approachable;
    std::optional<bool> _underBurnLine;
    std::optional<Position> _station;
    uint32 _knownMs = 0;
    std::vector<std::pair<Unit*, bool>> _known;
};

std::size_t Judge::TierOf(Unit* unit)
{
    uint32 const entry = unit->GetEntry();
    if (below)
    {
        if (IsIllusionMob(unit))
            return entry == NPC_INFLUENCE_TENTACLE ? 0 : 1;

        return entry == NPC_BRAIN ? 2 : NO_TIER;
    }

    switch (entry)
    {
        case NPC_GUARDIAN_OF_YS:
            return 0;
        case NPC_MARKED_IMMORTAL_GUARDIAN:
            return 1;
        case NPC_IMMORTAL_GUARDIAN:
            return 2;
        case NPC_CRUSHER_TENTACLE:
            return ranged ? 0 : 4;
        case NPC_CONSTRICTOR_TENTACLE:
        case NPC_CORRUPTOR_TENTACLE:
            if (ranged && !Thorim() && YoggSaronBeaconHealReaches(unit))
                return 0;

            if (entry == NPC_CORRUPTOR_TENTACLE)
                return 6;

            return YoggSaronConstrictorHolding(unit) ? 3 : 5;
        case NPC_YOGG_SARON:
            return 7;
        default:
            return NO_TIER;
    }
}

bool Judge::StationReaches(Unit* tentacle)
{
    return YoggSaronStationReaches(bot, Once(_station, [this] { return YoggSaronPhaseThreeSpot(bot); }), tentacle);
}

bool Judge::AllowsTentacle(Unit* tentacle)
{
    return !Phase3Melee() && (!ranged || YoggSaronConstrictorHolding(tentacle) || StationReaches(tentacle)) &&
           (tentacle->GetEntry() != NPC_CONSTRICTOR_TENTACLE || !melee ||
            bot->GetDistance(tentacle) <= ULDUAR_YOGG_SARON_CONSTRICTOR_MELEE_WALK);
}

bool Judge::AllowsGuardian(Unit* guardian)
{
    if (guardian->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN && !Thorim())
        return false;

    bool const strong = guardian->GetHealthPct() > ULDUAR_YOGG_SARON_GUARDIAN_WEAKENED_PCT;
    bool const overFloor = guardian->GetHealthPct() > ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT;
    auto const besideGaze = [&]
    {
        return strong && Gazing() &&
               YoggSaronOutsideGaze(bot, YoggSaronNearestCreature(bot, NPC_YOGG_SARON), guardian);
    };
    auto const staysOnYogg = [this]
    {
        return Once(_underBurnLine, [this] { return YoggSaronPhase3UnderBurnLine(bot); }) && !Gazing();
    };
    auto const healedOnTank = [guardian]
    {
        Player* victim = HeldBy(guardian);
        return YoggSaronBeaconHealOn(guardian) && victim && PlayerbotAI::IsTank(victim);
    };

    bool allowed;
    if (burn)
        allowed = besideGaze();
    else if (Thorim())
        allowed = strong;
    else if (Phase3Melee())
        allowed = (overFloor && healedOnTank() && !staysOnYogg()) || besideGaze();
    else
        allowed = overFloor || besideGaze();

    if (!allowed)
        return false;

    if (Phase3Melee() && (guardian->GetExactDist2d(ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT) >
                              ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE ||
                          (YoggSaronAreaTauntElected(bot) && !bot->IsWithinMeleeRange(guardian))))
        return false;

    return YoggSaronGuardianThreatAllows(bot, guardian, guardian->GetGUID() == bot->GetTarget());
}

bool Judge::AllowsEntry(Unit* unit)
{
    switch (unit->GetEntry())
    {
        case NPC_GUARDIAN_OF_YS:
            return YoggSaronLeftoverGuardianKillable(bot, unit);
        case NPC_BRAIN:
            return Once(_approachable, [this] { return below && YoggSaronBrainRoomApproachable(bot); }) &&
                   !YoggSaronBrainHeld(bot);
        case NPC_CRUSHER_TENTACLE:
            return !melee || YoggSaronCrusherStunHolds(bot, unit);
        case NPC_CONSTRICTOR_TENTACLE:
        case NPC_CORRUPTOR_TENTACLE:
            return AllowsTentacle(unit);
        case NPC_MARKED_IMMORTAL_GUARDIAN:
        case NPC_IMMORTAL_GUARDIAN:
            return AllowsGuardian(unit);
        case NPC_YOGG_SARON:
            return !unit->HasAura(SPELL_SHADOW_BARRIER);
        default:
            return true;
    }
}

bool Judge::AllowsNow(Unit* unit)
{
    return unit->IsAlive() && !(below && IsIllusionMob(unit) && !YoggSaronIllusionTentacleAllowed(bot, unit)) &&
           AllowsEntry(unit) && bot->IsWithinLOSInMap(unit);
}

// keyed on the ms too: the nova gap and brain hold windows read the clock
bool Judge::Allows(Unit* unit)
{
    if (uint32 const now = getMSTime(); _knownMs != now)
    {
        _known.clear();
        _knownMs = now;
    }

    auto const known = std::ranges::find(_known, unit, &std::pair<Unit*, bool>::first);
    if (known != _known.end())
        return known->second;

    bool const allowed = AllowsNow(unit);
    _known.emplace_back(unit, allowed);
    return allowed;
}

std::vector<Creature*> CandidatesOf(Player* bot, bool below)
{
    float const range = below ? ULDUAR_YOGG_SARON_SEARCH_RANGE : sPlayerbotAIConfig.SightDistance;
    std::vector<Creature*> found =
        LivingAround(bot, below ? YOGG_SARON_BRAIN_LEVEL_TARGETS : YOGG_SARON_PLATFORM_TARGETS, range);
    std::erase_if(found, [&](Creature* unit) { return !bot->IsWithinDistInMap(unit, range); });
    return found;
}

Unit* SpreadTarget(Judge& judge, std::vector<Creature*> const& candidates, Unit* current)
{
    Player* const bot = judge.bot;
    YoggSaronRoom const room = YoggSaronRoomOf(bot);
    std::vector<std::pair<ObjectGuid, ObjectGuid>> held;
    for (Player* member : LivingRaiders(bot))
        if (member != bot && !PlayerbotAI::IsHeal(member) && YoggSaronRoomOf(member) == room && member->GetTarget())
            held.emplace_back(member->GetGUID(), member->GetTarget());

    auto const heldBy = [&held](Unit* unit)
    { return std::ranges::count(held, unit->GetGUID(), &std::pair<ObjectGuid, ObjectGuid>::second); };

    using Ranked = std::tuple<std::ptrdiff_t, float, Unit*>;
    std::vector<Ranked> ranked;
    for (Creature* unit : candidates)
        if (IsIllusionMob(unit))
            ranked.emplace_back(heldBy(unit), unit->GetExactDist2d(bot), unit);

    std::ranges::sort(ranked, {},
                      [](Ranked const& one) { return std::make_pair(std::get<0>(one), std::get<1>(one)); });
    auto const first = std::ranges::find_if(ranked, [&](Ranked const& one) { return judge.Allows(std::get<2>(one)); });
    if (first == ranked.end())
        return nullptr;

    auto const& [bestHeld, distance, best] = *first;
    if (current && IsIllusionMob(current) && judge.Allows(current) &&
        (current == best || heldBy(current) <= bestHeld ||
         std::ranges::none_of(held, [&](auto const& entry)
                              { return entry.second == current->GetGUID() && entry.first < bot->GetGUID(); })))
        return current;

    return best;
}

struct Pick
{
    Unit* target = nullptr;
    std::size_t tier = NO_TIER;
};

Pick BestOf(Judge& judge, std::vector<Creature*> const& candidates, Unit* current, bool byPile)
{
    std::vector<std::size_t> tiers;
    for (Creature* unit : candidates)
        tiers.push_back(judge.TierOf(unit));

    std::unordered_map<Player*, uint32> weights;
    auto const pileWeightOf = [&weights](Unit* guardian) -> uint32
    {
        Player* tank = HeldBy(guardian);
        if (!tank || !PlayerbotAI::IsTank(tank))
            return 0;

        auto const [known, missing] = weights.try_emplace(tank, 0);
        if (missing)
            known->second = YoggSaronPileWeight(tank);

        return known->second;
    };

    Player* const bot = judge.bot;
    Pick pick;
    auto const better = [&](Unit* unit)
    {
        if (byPile && unit->GetEntry() == NPC_IMMORTAL_GUARDIAN)
            return YoggSaronPile::HitsFirst(pileWeightOf(unit), unit->GetHealth(), pileWeightOf(pick.target),
                                            pick.target->GetHealth());

        return IsFocused(unit) ? unit->GetHealth() < pick.target->GetHealth()
                               : unit->GetExactDist2d(bot) < pick.target->GetExactDist2d(bot);
    };

    std::size_t const heldTier =
        current && IsImmortalGuardian(current) && judge.Allows(current) ? judge.TierOf(current) : NO_TIER;
    for (std::size_t tier = 0; tier < TIERS && !pick.target; ++tier)
    {
        if (tier == heldTier)
            return {current, tier};

        for (std::size_t index = 0; index < candidates.size(); ++index)
        {
            Unit* unit = candidates[index];
            if (tiers[index] == tier && (!pick.target || better(unit)) && judge.Allows(unit))
                pick = {unit, tier};
        }
    }

    return pick;
}

bool StaysOn(Judge& judge, Pick const& pick, Unit* current)
{
    constexpr float switchDistance = 10.0f;
    std::size_t const tier = current && judge.Allows(current) ? judge.TierOf(current) : NO_TIER;
    if (tier == NO_TIER || tier > pick.tier)
        return false;

    if (tier < pick.tier)
        return true;

    if (pick.target->GetEntry() == NPC_GUARDIAN_OF_YS && current->GetEntry() == NPC_GUARDIAN_OF_YS &&
        YoggSaronLowGuardianTakesOver(pick.target, current))
        return false;

    return IsFocused(current) ||
           pick.target->GetExactDist2d(judge.bot) + switchDistance >= current->GetExactDist2d(judge.bot);
}

Unit* Fallback(Judge& judge)
{
    Unit* target = AiOf(judge.bot)->GetAiObjectContext()->GetValue<Unit*>("dps target")->Get();
    if (!target || YoggSaronAbovePlatform(target) ||
        (judge.below && IsIllusionMob(target) && !YoggSaronIllusionTentacleAllowed(judge.bot, target)))
        return nullptr;

    uint32 const entry = target->GetEntry();
    bool const judged = entry == NPC_CRUSHER_TENTACLE || entry == NPC_CONSTRICTOR_TENTACLE || entry == NPC_BRAIN ||
                        IsFocused(target);
    return !judged || judge.Allows(target) ? target : nullptr;
}

Unit* ResolveTarget(Player* bot, Unit* current)
{
    Judge judge(bot);
    judge.below = YoggSaronOnBrainLevel(bot);
    judge.ranged = !judge.below && PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot) && YoggSaronInPhase3(bot);
    judge.burn = judge.ranged && YoggSaronPhase3Burn(bot);
    std::vector<Creature*> const candidates = CandidatesOf(bot, judge.below);

    if (judge.below && YoggSaronRoomMiddle(bot))
        if (Unit* spread = SpreadTarget(judge, candidates, current))
            return spread;

    bool const byPile = judge.ranged && !judge.Thorim();
    Pick const pick = BestOf(judge, candidates, current, byPile);
    Unit* const target = StaysOn(judge, pick, current) ? current : pick.target;

    return target ? target : Fallback(judge);
}

bool CastingAt(Player* bot, Unit* target)
{
    return std::ranges::any_of(std::array{CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL},
                               [&](CurrentSpellTypes type)
                               {
                                   Spell* spell = bot->GetCurrentSpell(type);
                                   return spell && spell->m_targets.GetUnitTarget() == target;
                               });
}

void DropTarget(Player* bot, Unit* target, bool cutCast)
{
    bot->AttackStop();
    if (cutCast)
        bot->InterruptNonMeleeSpells(true);

    ClearTarget(bot);
    StopMinionsOn(bot, target);
}

bool LosesGuardian(Player* bot, Unit* guardian, bool phaseOne)
{
    if (phaseOne)
        return !YoggSaronPhase1GuardianKillable(bot, guardian);

    if (!guardian->IsAlive() || YoggSaronLeftoverGuardianKillable(bot, guardian))
        return false;

    return true;
}
}

Unit* YoggSaronGazeSideTarget(Player* bot)
{
    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    if (!yogg || YoggSaronOnBrainLevel(bot))
        return nullptr;

    bool const melee = PlayerbotAI::IsMelee(bot);
    float const range = sPlayerbotAIConfig.SpellDistance;
    Judge judge(bot);
    judge.ranged = !melee;
    judge.burn = !melee && YoggSaronPhase3Burn(bot);
    return Lowest(
        LivingAround(bot, {NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN},
                     range + 2.0f * ULDUAR_YOGG_SARON_GUARDIAN_COMBAT_REACH),
        [&](Creature* guardian)
        {
            bool const reached = melee ? bot->IsWithinMeleeRange(guardian) : bot->IsWithinCombatRange(guardian, range);
            return reached && YoggSaronOutsideGaze(bot, yogg, guardian) && judge.Allows(guardian);
        },
        [](Creature* guardian)
        {
            return std::make_tuple(guardian->GetHealthPct() <= ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT,
                                   guardian->GetHealth(), guardian->GetGUID());
        });
}

bool TargetPriorityDue(Player* bot)
{
    return (!PlayerbotAI::IsTank(bot) || YoggSaronInPhase2(bot)) && YoggSaronEncounterActive(bot);
}

bool SetTargetPriority(YoggSaronFighter& hands, Player* bot)
{
    YoggSaronReadOnce const reads(bot);
    Unit* current = CurrentTargetOf(bot);
    bool const below = YoggSaronOnBrainLevel(bot);
    bool const phaseOne = !below && YoggSaronInPhase1(bot);
    auto const drop = [&](bool cutCast)
    {
        DropTarget(bot, current, cutCast);
        current = nullptr;
    };

    if (!below)
    {
        if (current && current->GetEntry() == NPC_GUARDIAN_OF_YS && LosesGuardian(bot, current, phaseOne))
            drop(true);

        Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (channel && channel->GetSpellInfo()->IsAffectingArea() &&
            (phaseOne ? YoggSaronPhase1AoeHold(bot) : YoggSaronLeftoverAoeHold(bot)))
            bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    }

    if (YoggSaronReprisalHold(bot))
    {
        if (current)
            drop(CastingAt(bot, current));

        return false;
    }

    if (current && below && current->IsAlive() && IsIllusionMob(current) &&
        !YoggSaronIllusionTentacleAllowed(bot, current))
        drop(CastingAt(bot, current));

    if (PlayerbotAI::IsHeal(bot) && (YoggSaronRoomMiddle(bot) || (!below && YoggSaronInPhase3(bot))))
    {
        if (current)
            drop(false);

        return false;
    }

    if (current && current->GetEntry() == NPC_BRAIN && YoggSaronBrainHeld(bot))
        drop(true);

    if (current && YoggSaronAbovePlatform(current))
        drop(CastingAt(bot, current));

    Unit* target = phaseOne ? YoggSaronPhase1Focus(bot) : ResolveTarget(bot, current);
    if (!target)
    {
        if (current && current->GetEntry() == NPC_CRUSHER_TENTACLE && PlayerbotAI::IsMelee(bot) &&
            !YoggSaronCrusherStunHolds(bot, current))
            drop(false);

        return false;
    }

    if (current && target != current && current->GetEntry() == NPC_IMMORTAL_GUARDIAN)
        StopMinionsOn(bot, current);

    return (current != target || (PlayerbotAI::IsMelee(bot) && !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))) &&
           hands.Attack(target);
}
}
