/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceHazards.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsBallKite.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsDefenceInterrupts.h"
#include "FactionChampionsTargets.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr int32 BLADESTORM_MIN_LEFT_MS = 300;
constexpr int32 HELLFIRE_KICK_WINDOW_MS = 2000;

constexpr float BLADESTORM_CLEARANCE = 12.0f;
constexpr float BLADESTORM_WALK_S = 1.5f;
constexpr float WALK_CIRCLE_STEP = 3.0f;
constexpr uint32 AOE_BREAK_HOLD_MS = 1000;
constexpr int32 AOE_BREAK_MIN_LEFT_MS = 300;
constexpr float HELLFIRE_RADIUS = 10.0f;
constexpr float HELLFIRE_CLEARANCE = 13.0f;
constexpr float IN_AOE_MARGIN = 1.0f;

constexpr float AOE_SEARCH_RADIUS = 30.0f;
constexpr float HEAL_REACH = 30.0f;

Position BladestormWalk(Unit* warrior, Unit* victim, Aura const* storm)
{
    float const gap = warrior->GetExactDist2d(victim);
    float const seconds = storm->GetDuration() < 0
                              ? BLADESTORM_WALK_S
                              : std::min(BLADESTORM_WALK_S, static_cast<float>(storm->GetDuration()) / 1000.0f);
    float const walk = std::min(gap, warrior->GetSpeed(MOVE_RUN) * seconds);
    if (walk <= 0.0f)
        return warrior->GetPosition();

    float const angle = warrior->GetAbsoluteAngle(victim);
    return Position(warrior->GetPositionX() + std::cos(angle) * walk, warrior->GetPositionY() + std::sin(angle) * walk,
                    warrior->GetPositionZ());
}

float WalkGap(HazardSource const& source, Player* bot)
{
    float const dx = source.walk.GetPositionX() - source.pos.GetPositionX();
    float const dy = source.walk.GetPositionY() - source.pos.GetPositionY();
    float const length = dx * dx + dy * dy;
    float along = 0.0f;
    if (length > 0.0f && source.victim != bot->GetGUID())
        along = std::clamp(((bot->GetPositionX() - source.pos.GetPositionX()) * dx +
                            (bot->GetPositionY() - source.pos.GetPositionY()) * dy) / length,
                           0.0f, 1.0f);

    return bot->GetExactDist2d(source.pos.GetPositionX() + dx * along, source.pos.GetPositionY() + dy * along);
}

void AddClearance(std::vector<EncounterHelpers::HazardCircle>& out, HazardSource const& source, Player* bot)
{
    out.emplace_back(source.pos, source.clearance);
    if (source.victim == bot->GetGUID())
        return;

    float const walk = source.pos.GetExactDist2d(source.walk);
    uint32 const steps = static_cast<uint32>(std::ceil(walk / WALK_CIRCLE_STEP));
    for (uint32 step = 1; step <= steps; ++step)
    {
        float const along = static_cast<float>(step) / static_cast<float>(steps);
        out.emplace_back(
            Position(source.pos.GetPositionX() + (source.walk.GetPositionX() - source.pos.GetPositionX()) * along,
                     source.pos.GetPositionY() + (source.walk.GetPositionY() - source.pos.GetPositionY()) * along,
                     source.pos.GetPositionZ()),
            source.clearance);
    }
}

bool CanLeave(Player* player)
{
    return !player->HasUnitState(UNIT_STATE_LOST_CONTROL) && !player->HasAuraType(SPELL_AURA_MOD_ROOT);
}

Unit* CurrentTarget(PlayerbotAI* botAI)
{
    return botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
}

std::vector<uint32> const& ScanEntries()
{
    static std::vector<uint32> const entries = {
        static_cast<uint32>(ToCFactionChampions::NPC_ALLIANCE_WARRIOR),
        static_cast<uint32>(ToCFactionChampions::NPC_HORDE_WARRIOR),
        static_cast<uint32>(ToCFactionChampions::NPC_ALLIANCE_WARLOCK),
        static_cast<uint32>(ToCFactionChampions::NPC_HORDE_WARLOCK),
        NPC_GROUNDING_TOTEM,
        NPC_WINDFURY_TOTEM,
        NPC_TREMOR_TOTEM,
    };

    return entries;
}

bool IsChampionTotem(Player* bot, Creature* totem)
{
    ObjectGuid const owner = totem->GetOwnerGUID();
    return owner.IsCreature() && IsFactionChampion(owner.GetEntry()) && bot->IsValidAttackTarget(totem);
}

bool IgnoredBy(HazardSource const& source, Player* bot) { return source.kicker == bot->GetGUID(); }

bool LeftToKite(HazardSource const& source, Player* bot)
{
    if (source.spellId != SPELL_BLADESTORM || !CanLeave(bot))
        return false;

    Unit* warrior = ObjectAccessor::GetUnit(*bot, source.guid);
    return warrior && FactionChampionsKitesFrom(bot, warrior);
}

bool DodgeSkips(HazardSource const& source, Player* bot) { return IgnoredBy(source, bot) || LeftToKite(source, bot); }

bool InAoeOf(HazardSource const& source, Player* bot)
{
    return CanLeave(bot) && !DodgeSkips(source, bot) && WalkGap(source, bot) <= source.radius + IN_AOE_MARGIN;
}

bool IsNoSpot(Position const& spot) { return !spot.GetPositionX() && !spot.GetPositionY(); }
}

void UpdateHazards(FactionChampionsDefenceState& state, Player* bot, std::vector<Member> const& members)
{
    static ToCEntrySet const scanSet(ScanEntries());
    std::vector<Creature*> creatures;
    GetCreatureListWithEntriesInGrid(bot, creatures, scanSet, CHAMPION_SEARCH_RADIUS);

    state.hazards.clear();
    state.totems.clear();
    std::unordered_map<ObjectGuid, KickDuty> kicks;
    for (Creature* creature : creatures)
    {
        if (!creature || !creature->IsAlive())
            continue;

        if (creature->IsTotem())
        {
            if (IsChampionTotem(bot, creature))
                state.totems.push_back(creature->GetGUID());

            continue;
        }

        HazardSource source;
        source.guid = creature->GetGUID();
        source.pos = creature->GetPosition();
        source.walk = source.pos;
        if (IsWarrior(creature->GetEntry()))
        {
            Aura const* storm = creature->GetAura(SPELL_BLADESTORM);
            if (!LastsAtLeast(storm, BLADESTORM_MIN_LEFT_MS))
                continue;

            if (Unit* victim = creature->GetVictim())
            {
                source.victim = victim->GetGUID();
                source.walk = BladestormWalk(creature, victim, storm);
            }

            source.spellId = SPELL_BLADESTORM;
            source.radius = BLADESTORM_RADIUS;
            source.clearance = BLADESTORM_CLEARANCE;
        }
        else
        {
            uint32 const hellfire = sSpellMgr->GetSpellIdForDifficulty(SPELL_HELLFIRE, creature);
            Aura const* aura = creature->GetAura(hellfire);
            if (!aura)
                continue;

            source.spellId = hellfire;
            source.radius = HELLFIRE_RADIUS;
            source.clearance = HELLFIRE_CLEARANCE;
            KickDuty const kick = KeepOrElectKicker(state, members, creature);
            if (!kick.bot.IsEmpty())
                kicks[creature->GetGUID()] = kick;

            if (kick.melee && aura->GetMaxDuration() >= 0 &&
                aura->GetMaxDuration() - aura->GetDuration() < HELLFIRE_KICK_WINDOW_MS)
                source.kicker = kick.bot;
        }

        state.hazards.push_back(source);
    }

    state.kicks = std::move(kicks);
    std::sort(state.totems.begin(), state.totems.end());
}

void BreakCastsInAoe(FactionChampionsDefenceState& state, std::vector<Member> const& members, uint32 now)
{
    if (state.hazards.empty())
        return;

    for (Member const& member : members)
    {
        Player* player = member.player;
        Spell* cast = player->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !player->IsMovementPreventedByCasting() ||
            cast->GetCastTimeRemaining() <= AOE_BREAK_MIN_LEFT_MS)
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(player);
        if (!memberAI)
            continue;

        auto const asked = state.aoeBreaks.find(player->GetGUID());
        if (asked != state.aoeBreaks.end() && getMSTimeDiff(asked->second, now) < AOE_BREAK_HOLD_MS)
            continue;

        if (std::none_of(state.hazards.begin(), state.hazards.end(),
                         [player](HazardSource const& source) { return InAoeOf(source, player); }))
            continue;

        state.aoeBreaks[player->GetGUID()] = now;
        memberAI->RequestSpellInterrupt();
    }
}

bool FactionChampionsInAoe(PlayerbotAI* botAI)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return false;

    Player* bot = botAI->GetBot();
    return std::any_of(state->hazards.begin(), state->hazards.end(),
                       [bot](HazardSource const& source) { return InAoeOf(source, bot); });
}

std::vector<EncounterHelpers::HazardCircle> FactionChampionsAoeClearances(PlayerbotAI* botAI)
{
    std::vector<EncounterHelpers::HazardCircle> clearances;
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return clearances;

    for (HazardSource const& source : state->hazards)
        if (!IgnoredBy(source, botAI->GetBot()))
            AddClearance(clearances, source, botAI->GetBot());

    return clearances;
}

bool FactionChampionsReachIntoAoe(PlayerbotAI* botAI)
{
    if (!botAI || !PlayerbotAI::IsMelee(botAI->GetBot()))
        return false;

    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* target = state ? CurrentTarget(botAI) : nullptr;
    if (!target)
        return false;

    Player* bot = botAI->GetBot();
    float const standOff = bot->GetMeleeRange(target);
    return std::any_of(state->hazards.begin(), state->hazards.end(),
                       [bot, target, standOff](HazardSource const& source)
                       {
                           return !IgnoredBy(source, bot) &&
                                  (target->GetGUID() == source.guid ||
                                   target->GetExactDist2d(source.pos) <= source.radius + IN_AOE_MARGIN + standOff);
                       });
}

Position FactionChampionsAoeDodgeSpot(PlayerbotAI* botAI)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return Position();

    Player* bot = botAI->GetBot();
    std::vector<EncounterHelpers::HazardCircle> clearances;
    std::vector<EncounterHelpers::HazardCircle> others;
    for (HazardSource const& source : state->hazards)
    {
        if (DodgeSkips(source, bot))
            continue;

        AddClearance(clearances, source, bot);
        if (bot->GetExactDist2d(source.pos) > source.radius + IN_AOE_MARGIN)
            others.emplace_back(source.pos, source.radius);
    }

    std::vector<Position> healers;
    for (Member const& member : MembersOnMap(bot))
        if (member.healer && member.player != bot)
            healers.push_back(member.player->GetPosition());

    EncounterHelpers::HazardSweepCache cache;
    if (healers.empty())
        return EncounterHelpers::FindNearestPositionClearOfHazards(bot, clearances, AOE_SEARCH_RADIUS, &cache);

    float x = 0.0f;
    float y = 0.0f;
    for (Position const& healer : healers)
    {
        x += healer.GetPositionX();
        y += healer.GetPositionY();
    }

    std::vector<std::pair<Position, float>> melee;
    for (Unit* champion : FactionChampionsInCombat(botAI))
        if (IsFactionChampionMelee(champion->GetEntry()))
            melee.emplace_back(champion->GetPosition(), FactionChampionsSwingReach(champion, bot));

    float const count = static_cast<float>(healers.size());
    Position const centre(x / count, y / count, bot->GetPositionZ());
    Position const from = bot->GetPosition();
    auto const accept = [&healers, &melee, &others, &from](float spotX, float spotY)
    {
        bool const reached = std::any_of(healers.begin(), healers.end(), [spotX, spotY](Position const& healer)
                                         { return healer.GetExactDist2d(spotX, spotY) <= HEAL_REACH; });
        bool const offMelee =
            std::none_of(melee.begin(), melee.end(), [spotX, spotY](std::pair<Position, float> const& champion)
                         { return champion.first.GetExactDist2d(spotX, spotY) < champion.second; });
        Position const spot(spotX, spotY, from.GetPositionZ());
        return reached && offMelee &&
               std::none_of(others.begin(), others.end(),
                            [&from, &spot](EncounterHelpers::HazardCircle const& circle)
                            { return EncounterHelpers::SegmentCrossesCircle(from, spot, circle); });
    };

    constexpr float ringStep = 2.0f;
    constexpr float angleStep = static_cast<float>(M_PI) / 8.0f;
    Position spot = EncounterHelpers::FindNearestPositionClearOfHazards(bot, clearances, AOE_SEARCH_RADIUS, ringStep,
                                                                        angleStep, &centre, accept, &cache);
    if (IsNoSpot(spot))
        spot = EncounterHelpers::FindNearestPositionClearOfHazards(bot, clearances, AOE_SEARCH_RADIUS, ringStep,
                                                                   angleStep, &centre, {}, &cache);

    return spot;
}
}
