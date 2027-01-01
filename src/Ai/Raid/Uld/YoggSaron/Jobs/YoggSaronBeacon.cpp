/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronBeacon.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "UldHardMode.h"
#include "YoggSaronDragPairs.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronState.h"
#include <algorithm>
#include <array>
#include <limits>
#include <tuple>
#include <utility>

namespace UldYoggSaron
{
namespace
{
using BeaconDrag = YoggSaronEncounterState::BeaconDrag;

struct Lane
{
    Position const* drag;
    Position const* stage;
};

constexpr uint8 LANE_NORTHEAST = 2;
std::array<Lane, 3> const LANES = {
    {{&ULDUAR_YOGG_SARON_BEACON_DRAG_NORTH, &ULDUAR_YOGG_SARON_BEACON_STAGE_NORTH},
     {&ULDUAR_YOGG_SARON_BEACON_DRAG_SOUTH, &ULDUAR_YOGG_SARON_BEACON_STAGE_SOUTH},
     {&ULDUAR_YOGG_SARON_BEACON_DRAG_NORTHEAST, &ULDUAR_YOGG_SARON_BEACON_STAGE_NORTHEAST}}};

enum class DraggerKind : uint8
{
    Tank,
    Covered,
    Hunter,
    Bare,
    CoolingHunter,
    Bear,
    Away,
};

enum class DragCover : uint8
{
    Tank,
    Covered,
    Bare,
};

enum class DragEnd : uint8
{
    None,
    Lost,
    Healed,
};

std::vector<Creature*> AroundYogg(Player* bot, Creature* yogg, uint32 entry)
{
    return LivingAround(bot, yogg, {entry}, ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);
}

bool BeaconPlayed(Player* bot) { return YoggSaronInPhase3(bot) && !YoggThorimKeeperActive(AiOf(bot)); }

std::size_t StagersOf(WorldObject* object)
{
    return object->GetMap()->Is25ManRaid() ? ULDUAR_YOGG_SARON_BEACON_STAGERS_25 : ULDUAR_YOGG_SARON_BEACON_STAGERS_10;
}

std::pair<ObjectGuid const, BeaconDrag> const* OwnDrag(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return nullptr;

    auto const own = std::ranges::find_if(
        state->beaconDrags, [bot](auto const& entry) { return entry.second.dragger == bot->GetGUID(); });
    return own != state->beaconDrags.end() ? &*own : nullptr;
}

Lane const& LaneOf(Player* bot)
{
    auto const* own = OwnDrag(bot);
    return own ? LANES[own->second.lane] : LANES.front();
}

uint32 CooldownOf(Player* member, uint32 spell) { return member->GetSpellHistory()->GetRemainingCooldown(spell); }

DragCover CoverOf(Player* member, uint32 withinMs)
{
    if (PlayerbotAI::IsTank(member))
        return DragCover::Tank;

    bool const covered = member->getClass() == CLASS_HUNTER
                             ? member->HasAura(SPELL_DETERRENCE) || CooldownOf(member, SPELL_DETERRENCE) <= withinMs
                             : RunningTankDefensive(member, true, 0) || ReadyTankDefensive(member, true, withinMs);
    return covered ? DragCover::Covered : DragCover::Bare;
}

std::optional<DraggerKind> KindOf(Player* member, bool staged, uint32 withinMs)
{
    if (PlayerbotAI::IsTank(member))
        return DraggerKind::Tank;

    if (!YoggSaronMayDrag(member))
        return std::nullopt;

    uint8 const playerClass = member->getClass();
    if (playerClass == CLASS_DRUID && !YoggSaronBearReady(member))
        return std::nullopt;

    if (!staged &&
        member->GetExactDist2d(ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT) > ULDUAR_YOGG_SARON_BEACON_AWAY_YD)
        return DraggerKind::Away;

    if (playerClass == CLASS_DRUID)
        return DraggerKind::Bear;

    if (playerClass == CLASS_HUNTER)
        return CooldownOf(member, SPELL_DETERRENCE) > withinMs ? DraggerKind::CoolingHunter : DraggerKind::Hunter;

    return CoverOf(member, withinMs) == DragCover::Covered ? DraggerKind::Covered : DraggerKind::Bare;
}

std::vector<Player*> DraggerOrder(Player* bot, std::vector<Creature*> const& unmarked, uint32 tauntWithinMs)
{
    GuidSet held;
    for (Creature* guardian : unmarked)
        if (Unit* victim = guardian->GetVictim())
        {
            held.insert(victim->GetGUID());
            held.insert(victim->GetCharmerOrOwnerGUID());
        }

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    std::size_t tanksAlive = 0;
    std::size_t tanksDragging = 0;
    std::vector<std::tuple<DraggerKind, ObjectGuid, Player*>> ranked;
    for (Player* member : Raiders(bot))
    {
        if (!member->IsAlive())
            continue;

        bool const dragging = YoggSaronBeaconDragging(member);
        if (PlayerbotAI::IsTank(member))
        {
            ++tanksAlive;
            tanksDragging += dragging;
        }

        ObjectGuid const guid = member->GetGUID();
        uint32 const taunt = YoggSaronTauntSpellId(member);
        if (dragging || !IsYoggSaronBot(member) || member->GetMap() != bot->GetMap() || !OnPlatformLevel(member) ||
            held.count(guid) || !taunt || !member->HasSpell(taunt) || CooldownOf(member, taunt) > tauntWithinMs)
            continue;

        if (std::optional<DraggerKind> const kind =
                KindOf(member, state && state->beaconStages.count(guid), tauntWithinMs))
            ranked.emplace_back(*kind, guid, member);
    }

    std::sort(ranked.begin(), ranked.end());
    std::size_t tankSlots = tanksAlive > tanksDragging + 1 ? tanksAlive - tanksDragging - 1 : 0;
    std::vector<Player*> order;
    for (auto const& [kind, guid, member] : ranked)
        if (kind != DraggerKind::Tank || (tankSlots && tankSlots--))
            order.push_back(member);

    return order;
}

bool MarkInShot(YoggSaronEncounterState const& state, Player* hunter, Creature* mark)
{
    auto const staged = state.beaconStages.find(hunter->GetGUID());
    return staged == state.beaconStages.end() ||
           mark->GetExactDist2d(*LANES[staged->second].drag) <= ULDUAR_YOGG_SARON_BEACON_SHOT_FIT_YD;
}

Creature* OfferFor(Player* bot, YoggSaronEncounterState const& state, std::vector<Creature*> marked,
                   std::vector<Creature*> const& unmarked)
{
    std::vector<Player*> draggers = DraggerOrder(bot, unmarked, 0);
    if (draggers.size() > marked.size())
        draggers.resize(marked.size());

    std::vector<DragCover> covers;
    for (Player* dragger : draggers)
        covers.push_back(CoverOf(dragger, 0));

    std::ranges::sort(marked, {},
                      [](Creature* mark) {
                          return std::make_pair(-static_cast<int64>(mark->GetHealth()), mark->GetGUID().GetRawValue());
                      });

    std::vector<std::vector<unsigned>> ranks;
    for (Creature* mark : marked)
    {
        std::vector<unsigned> row;
        for (std::size_t i = 0; i < draggers.size(); ++i)
        {
            uint8 const playerClass = draggers[i]->getClass();
            YoggSaronDragPairs::Dragger const dragger{covers[i] == DragCover::Tank, covers[i] == DragCover::Covered,
                                                      playerClass == CLASS_HUNTER, playerClass == CLASS_PALADIN};
            row.push_back(
                YoggSaronDragPairs::Rank(dragger, dragger.hunter && MarkInShot(state, draggers[i], mark)));
        }

        ranks.push_back(std::move(row));
    }

    std::vector<std::size_t> const pairs = YoggSaronDragPairs::Pair(ranks);
    for (std::size_t i = 0; i < pairs.size(); ++i)
        if (pairs[i] != YoggSaronDragPairs::NOBODY && draggers[pairs[i]] == bot)
            return marked[i];

    return nullptr;
}

uint8 FreeLane(Player* bot, YoggSaronEncounterState const& state, std::vector<Creature*> const& unmarked)
{
    std::array<bool, LANES.size()> taken{};
    for (auto const& [guid, drag] : state.beaconDrags)
        taken[drag.lane] = true;

    auto const staged = state.beaconStages.find(bot->GetGUID());
    if (staged != state.beaconStages.end() && !taken[staged->second])
        return staged->second;

    using Rank = std::tuple<bool, float, bool, float, uint8>;
    std::optional<Rank> best;
    for (uint8 index = 0; index < LANES.size(); ++index)
    {
        Position const& spot = *LANES[index].drag;
        float clearance = std::numeric_limits<float>::max();
        for (Creature* guardian : unmarked)
            clearance = std::min(clearance, guardian->GetExactDist2d(spot));

        Rank const rank{taken[index], -clearance, index == LANE_NORTHEAST, bot->GetExactDist2d(spot), index};
        if (!best || rank < *best)
            best = rank;
    }

    return std::get<4>(*best);
}

Spell* DrainLifeOf(Unit* guardian)
{
    Spell* channel = guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE);
    return channel ? channel : guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE_H);
}

DragEnd EndOf(Creature* guardian, Player* dragger, BeaconDrag& drag, uint32 now)
{
    if (!guardian || !guardian->IsAlive() || !dragger || !dragger->IsAlive())
        return DragEnd::Lost;

    if (drag.tauntMs)
    {
        uint32 const sinceTaunt = getMSTimeDiff(drag.tauntMs, now);
        Spell* drain = DrainLifeOf(guardian);
        uint32 const drainedMs =
            drain ? std::max(0, drain->GetSpellInfo()->GetDuration() - drain->GetCastTimeRemaining()) : 0;
        bool const hidden = drain && sinceTaunt <= drainedMs + ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS;
        if (hidden)
            drag.hiddenMs = now;

        bool const settled = !hidden && (!drag.hiddenMs || getMSTimeDiff(drag.hiddenMs, now) >=
                                                               ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS);
        bool const checked = sinceTaunt >= ULDUAR_YOGG_SARON_BEACON_TAUNT_CHECK_MS;
        bool const bounced = !checked && sinceTaunt >= ULDUAR_YOGG_SARON_BEACON_TAUNT_BOUNCE_MS &&
                             dragger->getClass() != CLASS_HUNTER &&
                             !guardian->HasAura(YoggSaronTauntSpellId(dragger), dragger->GetGUID());
        if (guardian->GetVictim() != dragger && (bounced || (checked && settled)))
            return DragEnd::Lost;
    }

    if (guardian->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN)
        return DragEnd::None;

    if (!drag.markEndedMs)
        drag.markEndedMs = now;

    return YoggSaronBeaconHealOn(guardian) ||
                   getMSTimeDiff(drag.markEndedMs, now) >= ULDUAR_YOGG_SARON_BEACON_HEAL_WAIT_MS
               ? DragEnd::Healed
               : DragEnd::None;
}

bool LanesHealReach(Unit* unit, std::size_t lanes)
{
    float const reach =
        ULDUAR_YOGG_SARON_BEACON_HEAL_RADIUS + ULDUAR_YOGG_SARON_BEACON_HEAL_SLACK + unit->GetObjectSize();
    return std::any_of(LANES.begin(), LANES.begin() + std::min(lanes, LANES.size()),
                       [&](Lane const& lane) { return unit->GetExactDist2d(*lane.drag) <= reach; });
}

bool HealedOrMarked(Unit* unit)
{
    return unit->IsAlive() && unit->GetHealthPct() >= ULDUAR_YOGG_SARON_BEACON_DANGER_HEALTH_PCT &&
           (unit->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN ||
            (unit->GetEntry() == NPC_IMMORTAL_GUARDIAN && YoggSaronBeaconHealOn(unit)));
}

using KickRank = std::tuple<float, uint32, bool, ObjectGuid>;

std::optional<KickRank> KickRankOf(Player* member, Unit* mark)
{
    std::optional<KickRank> best;
    for (char const* spell : YoggSaronInterruptSpellsFor(member, mark))
    {
        uint32 const id = SpellIdOf(member, spell);
        SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
        if (!info || CooldownOf(member, id) > ULDUAR_YOGG_SARON_MARK_KICKER_READY_MS)
            continue;

        KickRank const rank{-info->GetMaxRange(false), std::max(info->RecoveryTime, info->CategoryRecoveryTime),
                            PlayerbotAI::IsHeal(member), member->GetGUID()};
        if (!best || rank < *best)
            best = rank;
    }

    return best;
}

void PickMarkKickers(YoggSaronEncounterState& state, Player* bot, Unit* mark)
{
    std::vector<std::pair<KickRank, Player*>> ranked;
    for (Player* member : LivingRaiders(bot))
        if (IsYoggSaronBot(member) && AiOf(member) && OnPlatformLevel(member) && !YoggSaronBeaconDragging(member) &&
            !state.beaconStages.count(member->GetGUID()))
            if (std::optional<KickRank> const rank = KickRankOf(member, mark))
                ranked.emplace_back(*rank, member);

    std::sort(ranked.begin(), ranked.end());
    if (ranked.size() > ULDUAR_YOGG_SARON_MARK_KICKERS)
        ranked.resize(ULDUAR_YOGG_SARON_MARK_KICKERS);

    state.markKickers.clear();
    for (auto const& [rank, member] : ranked)
        state.markKickers.push_back(member->GetGUID());
}

void PickStagers(YoggSaronEncounterState& state, Player* bot, Creature* yogg, uint32 dueInMs)
{
    std::vector<Player*> const order = DraggerOrder(bot, AroundYogg(bot, yogg, NPC_IMMORTAL_GUARDIAN), dueInMs);
    std::size_t const count = std::min(StagersOf(bot), LANES.size());
    std::array<Player*, LANES.size()> lanes{};
    std::copy_n(order.begin(), std::min(order.size(), count), lanes.begin());

    if (Player*& northeast = lanes[LANE_NORTHEAST])
    {
        auto const hunter =
            std::ranges::find_if(lanes, [](Player* stager) { return stager->getClass() == CLASS_HUNTER; });
        if (hunter != lanes.end())
            std::swap(*hunter, northeast);
    }

    for (uint8 lane = 0; lane < lanes.size(); ++lane)
        if (lanes[lane])
            state.beaconStages[lanes[lane]->GetGUID()] = lane;
}
}

void YoggSaronTickBeacon(YoggSaronEncounterState& state, Player* bot)
{
    constexpr uint32 scanMs = 200;
    if (!bot->IsAlive() || !bot->GetGroup() || !OnPlatformLevel(bot) || !ScanDue(state.beaconScanMs, scanMs))
        return;

    if (!BeaconPlayed(bot))
    {
        state.beaconClockMs = 0;
        state.lastMarkMs = 0;
        state.stageDueMs = 0;
        state.markWindow = false;
        state.beaconStages.clear();
        state.markKickers.clear();
        return;
    }

    uint32 const now = getMSTime();
    if (!state.beaconClockMs)
        state.beaconClockMs = now;

    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    if (!yogg)
        return;

    std::vector<Creature*> const marked = AroundYogg(bot, yogg, NPC_MARKED_IMMORTAL_GUARDIAN);
    if (!marked.empty() && !state.markWindow)
    {
        state.markWindow = true;
        state.lastMarkMs = now;
        PickMarkKickers(state, bot, marked.back());
    }

    if (!marked.empty() || !state.beaconDrags.empty())
        return;

    if (state.markWindow)
    {
        state.markWindow = false;
        state.markKickers.clear();
        state.beaconStages.clear();
    }

    uint32 const due =
        (state.lastMarkMs ? state.lastMarkMs : state.beaconClockMs) + ULDUAR_YOGG_SARON_BEACON_PERIOD_MS;
    int32 const left = static_cast<int32>(due - now);
    if (left < -static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_STAGE_TIMEOUT_MS))
    {
        state.beaconStages.clear();
        return;
    }

    if (left > static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_STAGE_LEAD_MS) || state.stageDueMs == due)
        return;

    state.stageDueMs = due;
    PickStagers(state, bot, yogg, static_cast<uint32>(std::max(0, left)));
}

void UpdateYoggSaronBeaconDrags(YoggSaronEncounterState& state, Player* bot)
{
    if (!BeaconPlayed(bot))
    {
        state.beaconDrags.clear();
        state.beaconReturns.clear();
        state.beaconExternalClaims.clear();
        return;
    }

    uint32 const now = getMSTime();
    std::erase_if(state.beaconDrags,
                  [&](auto& entry)
                  {
                      Player* dragger = ObjectAccessor::GetPlayer(*bot, entry.second.dragger);
                      DragEnd const end =
                          EndOf(ObjectAccessor::GetCreature(*bot, entry.first), dragger, entry.second, now);
                      if (end == DragEnd::Healed)
                          state.beaconReturns[entry.first] = {dragger->GetGUID(), now};

                      return end != DragEnd::None;
                  });
    std::erase_if(state.beaconReturns, [now](auto const& entry)
                  { return getMSTimeDiff(entry.second.releasedMs, now) > ULDUAR_YOGG_SARON_BEACON_RETURN_MS; });
}

uint32 YoggSaronTauntSpellId(Player* player)
{
    switch (player->getClass())
    {
        case CLASS_WARRIOR:
            return SPELL_WARRIOR_TAUNT;
        case CLASS_PALADIN:
            return SPELL_PALADIN_HAND_OF_RECKONING;
        case CLASS_DEATH_KNIGHT:
            return SPELL_DEATH_KNIGHT_DARK_COMMAND;
        case CLASS_DRUID:
            return SPELL_DRUID_GROWL;
        case CLASS_HUNTER:
            return SPELL_DISTRACTING_SHOT;
        default:
            return 0;
    }
}

bool YoggSaronInBearForm(Player* druid)
{
    return druid->GetShapeshiftForm() == FORM_BEAR || druid->GetShapeshiftForm() == FORM_DIREBEAR;
}

bool YoggSaronBearReady(Player* druid)
{
    return YoggSaronInBearForm(druid) ||
           std::ranges::any_of(std::array{SPELL_DRUID_DIRE_BEAR_FORM, SPELL_DRUID_BEAR_FORM},
                               [druid](uint32 spell)
                               {
                                   SpellInfo const* info = sSpellMgr->GetSpellInfo(spell);
                                   return info && druid->HasSpell(spell) &&
                                          static_cast<int32>(druid->GetPower(POWER_MANA)) >=
                                              info->CalcPowerCost(druid, info->GetSchoolMask());
                               });
}

bool YoggSaronBeaconHealReaches(Unit* unit) { return LanesHealReach(unit, LANES.size()); }
bool YoggSaronStagedBeaconHealReaches(Unit* unit) { return LanesHealReach(unit, StagersOf(unit)); }

bool YoggSaronBeaconHealOn(Unit* guardian)
{
    return guardian->HasAura(SPELL_EMPOWERING_SHADOWS_25) || guardian->HasAura(SPELL_EMPOWERING_SHADOWS_10);
}

bool YoggSaronHealingCut(Unit* guardian)
{
    return guardian->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_HEALING_PCT) <= ULDUAR_YOGG_SARON_HEALING_CUT_PCT;
}

bool YoggSaronDrainLifeChannelling(Unit* guardian) { return DrainLifeOf(guardian) != nullptr; }

Spell* YoggSaronDrainLifeKickable(Unit* guardian)
{
    Spell* channel = DrainLifeOf(guardian);
    return channel && channel->getState() == SPELL_STATE_CASTING ? channel : nullptr;
}

bool YoggSaronMarkCaster(Unit* caster)
{
    if (caster->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN)
        return true;

    YoggSaronEncounterState const* state = YoggSaronStateOf(caster);
    return state && state->beaconDrags.count(caster->GetGUID());
}

bool YoggSaronMarkKicker(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    return state && state->markWindow && std::ranges::count(state->markKickers, bot->GetGUID());
}

bool YoggSaronMayDrag(Player* bot)
{
    uint8 const playerClass = bot->getClass();
    return PlayerbotAI::IsTank(bot) || playerClass == CLASS_HUNTER ||
           (!PlayerbotAI::IsHeal(bot) && (playerClass == CLASS_PALADIN || playerClass == CLASS_DEATH_KNIGHT ||
                                          (playerClass == CLASS_DRUID && !PlayerbotAI::IsRanged(bot))));
}

Creature* YoggSaronMarkToDrag(Player* bot, bool claim)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || !BeaconPlayed(bot))
        return nullptr;

    if (auto const* own = OwnDrag(bot))
        return ObjectAccessor::GetCreature(*bot, own->first);

    Creature* yogg = YoggSaronNearestCreature(bot, NPC_YOGG_SARON);
    if (!yogg)
        return nullptr;

    std::vector<Creature*> marked = AroundYogg(bot, yogg, NPC_MARKED_IMMORTAL_GUARDIAN);
    std::erase_if(marked, [state](Creature* mark) { return state->beaconDrags.count(mark->GetGUID()); });
    if (marked.empty())
        return nullptr;

    std::vector<Creature*> const unmarked = AroundYogg(bot, yogg, NPC_IMMORTAL_GUARDIAN);
    Creature* mark = OfferFor(bot, *state, marked, unmarked);
    if (mark && claim)
        ClaimYoggSaronBeaconDrag(bot, mark->GetGUID(), FreeLane(bot, *state, unmarked));

    return mark;
}

bool YoggSaronBeaconDragging(Player* bot) { return OwnDrag(bot) != nullptr; }

bool YoggSaronBeaconTauntSent(Player* bot)
{
    auto const* own = OwnDrag(bot);
    return own && own->second.tauntMs;
}

bool YoggSaronPullsMark(Player* member)
{
    if (IsYoggSaronBot(member))
        return YoggSaronBeaconDragging(member);

    bool marked = false;
    bool unmarked = false;
    for (Unit* attacker : member->getAttackers())
        if (attacker->IsAlive() && attacker->GetVictim() == member)
        {
            marked = marked || attacker->GetEntry() == NPC_MARKED_IMMORTAL_GUARDIAN;
            unmarked = unmarked || attacker->GetEntry() == NPC_IMMORTAL_GUARDIAN;
        }

    return marked && !(unmarked && PlayerbotAI::IsTank(member));
}

Unit* YoggSaronBeaconReturning(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return nullptr;

    for (auto const& [guid, release] : state->beaconReturns)
    {
        if (release.dragger != bot->GetGUID() ||
            getMSTimeDiff(release.releasedMs, getMSTime()) > ULDUAR_YOGG_SARON_BEACON_RETURN_MS)
            continue;

        Creature* guardian = ObjectAccessor::GetCreature(*bot, guid);
        if (guardian && guardian->IsAlive() && guardian->GetVictim() == bot)
            return guardian;
    }

    return nullptr;
}

bool YoggSaronBeaconBusy(Player* bot)
{
    return YoggSaronBeaconStageSpot(bot) || YoggSaronBeaconDragging(bot) || YoggSaronBeaconReturning(bot);
}

uint8 YoggSaronLooseGuardianTier(Player* bot, Unit* guardian)
{
    Player* victim = HeldBy(guardian);
    if (!victim)
        return 1;

    if (victim->getClass() == CLASS_HUNTER)
        return guardian->HasAura(SPELL_DISTRACTING_SHOT, victim->GetGUID()) ? 2 : 1;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return 1;

    auto const release = state->beaconReturns.find(guardian->GetGUID());
    bool const dragged = release != state->beaconReturns.end() && release->second.dragger == victim->GetGUID() &&
                         getMSTimeDiff(release->second.releasedMs, getMSTime()) <= ULDUAR_YOGG_SARON_BEACON_RETURN_MS;
    return dragged ? 0 : 1;
}

Unit* YoggSaronHealedGuardianOn(Player* victim)
{
    for (Unit* attacker : victim->getAttackers())
        if (attacker->GetVictim() == victim && HealedOrMarked(attacker))
            return attacker;

    return nullptr;
}

bool YoggSaronPaladinSacrificeHeld(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN &&
           (YoggSaronBeaconDragging(bot) || YoggSaronBeaconReturning(bot) || YoggSaronHealedGuardianOn(bot));
}

Position const* YoggSaronBeaconStageSpot(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || state->markWindow)
        return nullptr;

    auto const stage = state->beaconStages.find(bot->GetGUID());
    if (stage == state->beaconStages.end())
        return nullptr;

    Lane const& lane = LANES[stage->second];
    return bot->getClass() == CLASS_HUNTER ? lane.drag : lane.stage;
}

bool YoggSaronBeaconStageWalking(Player* bot)
{
    Position const* spot = YoggSaronBeaconStageSpot(bot);
    return spot && bot->GetExactDist2d(*spot) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS;
}

Position const& YoggSaronBeaconDragSpot(Player* bot) { return *LaneOf(bot).drag; }

Position const& YoggSaronBeaconReachSpot(Player* bot)
{
    Position const& stage = *LaneOf(bot).stage;
    return bot->GetExactDist2d(stage) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS
               ? stage
               : ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT;
}
}
