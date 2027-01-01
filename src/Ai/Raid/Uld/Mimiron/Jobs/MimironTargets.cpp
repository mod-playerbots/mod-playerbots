/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironTargets.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Map.h"
#include "MimironApproach.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironSpread.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "UldHardMode.h"
#include <algorithm>
#include <utility>

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
constexpr float SWITCH_MARGIN = 10.0f;

struct Candidate
{
    uint32 entry;
    Unit* unit;
};

bool FireBotCullActive(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    MimironState const* state = view.firefighter && view.nearRoom ? MimironStateOf(bot) : nullptr;
    return state && !state->fight.culledFireBots.empty();
}

bool KeptFireBot(Player* bot, Unit* fireBot)
{
    return std::ranges::count(GetMimironKeptFireBots(AiOf(bot), bot), fireBot->GetGUID()) != 0;
}

bool Phase4Handover(Player* bot)
{
    Creature* acu = StagedUnit(bot, NPC_AERIAL_COMMAND_UNIT);
    return acu && !Selectable(acu) && acu->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT;
}

Unit* Highest(std::vector<Unit*> const& parts)
{
    return Lowest(parts, [](Unit*) { return true; }, [](Unit* part) { return -part->GetHealthPct(); });
}

Unit* PartOf(std::vector<Unit*> const& parts, uint32 entry)
{
    auto const part = std::ranges::find(parts, entry, [](Unit* unit) { return unit->GetEntry(); });
    return part != parts.end() ? *part : nullptr;
}

uint32 KeptOrHighest(std::vector<Unit*> const& parts, uint32 kept)
{
    Unit* const highest = Highest(parts);
    Unit* const current = PartOf(parts, kept);
    if (current && current->GetHealthPct() + ULDUAR_MIMIRON_PHASE4_FOCUS_BAND_PCT > highest->GetHealthPct())
        return kept;

    return highest ? highest->GetEntry() : 0;
}

std::vector<Unit*> PartsOf(MimironView const& view)
{
    std::vector<Unit*> parts = {view.mkII, view.vx001, view.acu};
    std::erase(parts, nullptr);
    return parts;
}

MimironRendezvous Weigh(std::vector<Unit*> const& parts, MimironRendezvous picks)
{
    bool const together = parts.size() == picks.held.size();
    float const leader = Highest(parts)->GetHealthPct();
    bool const waits = together && leader > ULDUAR_MIMIRON_PHASE4_HOLD_PCT;
    float const floorPct = std::max(ULDUAR_MIMIRON_PHASE4_HOLD_PCT, leader - ULDUAR_MIMIRON_PHASE4_CONVERGE_PCT);

    std::vector<Unit*> open;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        bool& held = picks.held[i];
        held = waits && parts[i]->GetHealthPct() <= floorPct + (held ? ULDUAR_MIMIRON_PHASE4_RELEASE_PCT : 0.0f);
        if (!held)
            open.push_back(parts[i]);
    }

    picks.flierPick = KeptOrHighest(open, picks.flierPick);
    if (together && !waits)
        picks.flierPick = NPC_AERIAL_COMMAND_UNIT;

    if (together)
        std::erase(open, parts.back());

    picks.groundPick = KeptOrHighest(open, picks.groundPick);
    return picks;
}

Candidate Pick(Player* bot, uint32 entry, std::vector<Unit*> const& candidates)
{
    Unit* const current = CurrentTargetOf(bot);
    Unit* selected = current && current->IsAlive() && current->GetEntry() == entry ? current : nullptr;
    for (Unit* candidate : candidates)
        if (!selected || candidate->GetExactDist2d(bot) + SWITCH_MARGIN < selected->GetExactDist2d(bot))
            selected = candidate;

    return {entry, selected};
}

std::vector<Unit*> HeldJunkBots(Player* bot, std::vector<Unit*> junkBots)
{
    Player* const mainTank =
        ViewOf(bot).Phase3() && !bot->GetMap()->Is25ManRaid() ? GetGroupMainTank(bot) : nullptr;
    std::erase_if(junkBots, [mainTank](Unit* junkBot) { return !mainTank || junkBot->GetVictim() != mainTank; });
    return junkBots;
}

bool AcuOpening(Player* bot)
{
    MimironState const* state = ViewOf(bot).Phase3() ? MimironStateOf(bot) : nullptr;
    if (!state || state->fight.acuLanded)
        return false;

    Unit* const firstBot = AiOf(bot)->GetUnit(state->fight.firstAssaultBot);
    return !ScanDue(state->fight.acuUpMs, ULDUAR_MIMIRON_ACU_OPENING_MS) || !firstBot || !firstBot->IsAlive();
}

std::vector<Candidate> KillOrder(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    Unit* const current = CurrentTargetOf(bot);
    bool const rangedDps = PlayerbotAI::IsRangedDps(bot);

    std::vector<Candidate> order;
    if (rangedDps)
    {
        std::vector<Unit*> bombBots = TargetsOf(bot, NPC_BOMB_BOT);
        std::erase_if(bombBots, [bot](Unit* bombBot)
                      { return bot->GetExactDist2d(bombBot) > sPlayerbotAIConfig.SpellDistance; });
        order.push_back(Pick(bot, NPC_BOMB_BOT, bombBots));
    }

    std::vector<Unit*> const junkBots = TargetsOf(bot, NPC_JUNK_BOT);
    std::vector<Unit*> const held = HeldJunkBots(bot, junkBots);
    if (((!view.ranged || rangedDps) && view.AcuGrounded() && !view.phase4) ||
        (rangedDps && held.empty() && AcuOpening(bot)))
        order.push_back({NPC_AERIAL_COMMAND_UNIT, view.acu});

    if (!view.ranged && (junkBots.size() >= ULDUAR_MIMIRON_JUNK_BOT_PILE || !held.empty() ||
                         (current && current->GetEntry() == NPC_JUNK_BOT)))
        order.push_back(Pick(bot, NPC_JUNK_BOT, held.empty() ? junkBots : held));

    order.push_back(Pick(bot, NPC_ASSAULT_BOT, TargetsOf(bot, NPC_ASSAULT_BOT)));
    order.push_back(Pick(bot, NPC_JUNK_BOT, junkBots));
    if (!PlayerbotAI::IsHeal(bot) && FireBotCullActive(bot))
        order.push_back(Pick(bot, NPC_EMERGENCY_FIRE_BOT, TargetsOf(bot, NPC_EMERGENCY_FIRE_BOT)));

    std::vector<Unit*> mechs = {view.mkII, view.vx001, view.acu};
    if (view.phase4)
        mechs = {Phase4Focus(bot, !view.ranged)};

    for (Unit* mech : mechs)
        if (mech)
            order.push_back({mech->GetEntry(), mech});

    return order;
}

bool Allowed(Player* bot, Unit* unit)
{
    if (!unit || !unit->IsAlive())
        return false;

    MimironView const& view = ViewOf(bot);
    if (!view.ranged && CoreLanding(bot))
        return false;

    switch (unit->GetEntry())
    {
        case NPC_BOMB_BOT:
            return view.ranged && (unit->GetExactDist2d(bot) >= ULDUAR_MIMIRON_BOMB_BOT_RADIUS ||
                                   ServerFacade::instance().GetChaseTarget(unit) == bot);

        case NPC_AERIAL_COMMAND_UNIT:
            if (view.ranged)
                return true;

            return view.phase4 ? !view.mkII || !view.vx001 || Phase4Focus(bot, true) == unit : view.AcuGrounded();

        case NPC_EMERGENCY_FIRE_BOT: return !KeptFireBot(bot, unit);
        default:                     return true;
    }
}

Unit* KillTarget(Player* bot, bool allowFallback)
{
    std::vector<Candidate> const order = KillOrder(bot);
    auto const first =
        std::ranges::find_if(order, [bot](Candidate const& candidate) { return Allowed(bot, candidate.unit); });
    auto const rank = [&](uint32 entry) { return std::ranges::find(order, entry, &Candidate::entry); };

    Unit* const current = CurrentTargetOf(bot);
    Unit* target = first != order.end() ? first->unit : nullptr;
    if (current && Allowed(bot, current) &&
        (!target || rank(current->GetEntry()) <= rank(target->GetEntry())))
        target = current;

    if (target)
        return target;

    if (!allowFallback)
        return nullptr;

    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(Unit*, "dps target");
}

bool StepIntoSight(MimironFighter& fighter, Player* bot, Unit* target)
{
    if (SlotOf(bot) || BarrageUp(ViewOf(bot).vx001) || NearFrostBomb(bot) || NearRocket(bot) || HeldByFire(bot))
        return false;

    std::optional<Position> const spot = SightApproach(bot, target);
    return spot && fighter.TryLeg(*spot) == MoveOutcome::Issued;
}

Unit* PetPrey(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (view.phase4)
        return Phase4Focus(bot, true);

    if (view.AcuGrounded())
        return view.acu;

    for (uint32 const entry : {NPC_ASSAULT_BOT, NPC_JUNK_BOT, NPC_BOMB_BOT})
        if (Unit* prey = NearestTo(bot, TargetsOf(bot, entry), [](Unit*) { return true; }))
            return prey;

    return nullptr;
}

Unit* WeighPhase4Focus(Player* bot, bool melee)
{
    MimironView const& view = ViewOf(bot);
    std::vector<Unit*> const parts = PartsOf(view);
    MimironState const* const state = MimironStateOf(bot);
    MimironRendezvous const picks = Weigh(parts, state ? state->fight.rendezvous : MimironRendezvous());
    bool const flier = !melee && PlayerbotAI::IsRangedDps(bot);
    if (Unit* pick = PartOf(parts, flier ? picks.flierPick : picks.groundPick))
        return pick;

    if (!melee || !view.acu || picks.held.back())
        return nullptr;

    float const pairLow = std::min(view.mkII->GetHealthPct(), view.vx001->GetHealthPct());
    return pairLow >= Highest(parts)->GetHealthPct() - 2.0f * ULDUAR_MIMIRON_PHASE4_CONVERGE_PCT ? view.acu : nullptr;
}

struct KillStep
{
    Unit* target = nullptr;
    bool holdsFire = false;
    bool outOfSight = false;
};

std::optional<KillStep> NextKillStep(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    bool const melee = !view.ranged;
    bool const healer = PlayerbotAI::IsHeal(bot);
    if (view.phase4 && !healer && !Phase4Focus(bot, melee))
        return KillStep{.holdsFire = true};

    bool const waits = melee && !healer && view.AcuAirborne();
    Unit* const target = KillTarget(bot, !waits);
    if (!target)
        return waits ? std::optional(KillStep{.holdsFire = true}) : std::nullopt;

    if (melee && !bot->IsWithinLOSInMap(target))
        return KillStep{.target = target, .outOfSight = true};

    bool const attacks =
        CurrentTargetOf(bot) == target && (!melee || bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING));
    return attacks ? std::nullopt : std::optional(KillStep{.target = target});
}

char const* SnareOf(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_HUNTER:  return "concussive shot";
        case CLASS_SHAMAN:  return "frost shock";
        case CLASS_WARLOCK: return "curse of exhaustion";
        default:            return nullptr;
    }
}
}

std::vector<ObjectGuid> GetMimironKeptFireBots(PlayerbotAI* botAI, Player* bot)
{
    MimironState const* state =
        IsMimironHardModeActive(botAI) && NearRoom(bot) ? MimironStateOf(bot) : nullptr;
    return state ? state->fight.keptFireBots : std::vector<ObjectGuid>();
}

void UpdateFireBots(MimironFightState& state, Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.firefighter || !view.nearRoom || !ScanDue(state.fireBotScanMs, ULDUAR_MIMIRON_SCAN_INTERVAL_MS))
        return;

    state.fireBotScanMs = getMSTime();
    state.keptFireBots.clear();
    state.culledFireBots.clear();

    std::vector<ObjectGuid> alive;
    for (Creature* fireBot : RoomUnits(bot, {NPC_EMERGENCY_FIRE_BOT}, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE))
        alive.push_back(fireBot->GetGUID());

    if (!alive.empty())
        (view.phase4 || Phase4Handover(bot) ? state.culledFireBots : state.keptFireBots) = std::move(alive);
}

bool VetoSplashNearFireBots(Player* bot, Action* action, RaidSplashCache& splash)
{
    PlayerbotAI* botAI = AiOf(bot);
    if (!action || !SpellSplashes(botAI, action, splash))
        return false;

    Unit* const target = CurrentTargetOf(bot);
    return std::ranges::any_of(GetMimironKeptFireBots(botAI, bot),
                               [&](ObjectGuid guid)
                               {
                                   Unit* fireBot = botAI->GetUnit(guid);
                                   auto const close = [&](Unit* unit)
                                   { return Within(At(unit), At(fireBot), ULDUAR_MIMIRON_FIREBOT_AOE_CLEARANCE); };
                                   return fireBot && fireBot->IsAlive() && (close(bot) || (target && close(target)));
                               });
}

bool OwnsTargets(Player* bot) { return ViewOf(bot).Engaged() || FireBotCullActive(bot); }

void UpdateRendezvous(MimironFightState& state, Player* bot)
{
    if (ViewOf(bot).phase4)
        state.rendezvous = Weigh(PartsOf(ViewOf(bot)), state.rendezvous);
}

Unit* Phase4Focus(Player* bot, bool melee)
{
    MimironView& view = ViewOf(bot);
    return view.phase4 ? Once(melee ? view.meleeFocus : view.rangedFocus, [&] { return WeighPhase4Focus(bot, melee); })
                       : nullptr;
}

bool DpsPriorityDue(Player* bot)
{
    return !PlayerbotAI::IsTank(bot) &&
           (ViewOf(bot).Engaged() || (!PlayerbotAI::IsHeal(bot) && FireBotCullActive(bot))) && NextKillStep(bot);
}

bool AttackKillTarget(MimironFighter& fighter, Player* bot)
{
    std::optional<KillStep> const step = NextKillStep(bot);
    if (!step)
        return false;

    if (step->holdsFire)
    {
        bot->AttackStop();
        return true;
    }

    return step->outOfSight ? StepIntoSight(fighter, bot, step->target) : fighter.Attack(step->target);
}

bool PetControlDue(Player* bot)
{
    return bot->GetGuardianPet() && (ViewOf(bot).phase4 || ViewOf(bot).Phase3());
}

bool CommandPet(Player* bot)
{
    if (!PetControlDue(bot))
        return false;

    if (Unit* prey = PetPrey(bot))
        CommandPetAttack(AiOf(bot), prey);
    else
        StopPet(AiOf(bot));

    return false;
}

float BombBotApproach(Player* bot, Unit* bombBot)
{
    Unit* const victim = ServerFacade::instance().GetChaseTarget(bombBot);
    return bombBot->GetExactDist2d(victim ? victim : bot);
}

bool SnareDue(Player* bot)
{
    char const* const snare = SnareOf(bot);
    Unit* const target = snare ? CurrentTargetOf(bot) : nullptr;
    return target && target->IsAlive() && target->GetEntry() == NPC_BOMB_BOT &&
           BombBotApproach(bot, target) >= ULDUAR_MIMIRON_BOMB_BOT_SNARE_MIN_APPROACH &&
           !AiOf(bot)->HasAura(snare, target);
}

bool SnareBombBot(Player* bot) { return SnareDue(bot) && AiOf(bot)->DoSpecificAction(SnareOf(bot), Event(), true); }
}
