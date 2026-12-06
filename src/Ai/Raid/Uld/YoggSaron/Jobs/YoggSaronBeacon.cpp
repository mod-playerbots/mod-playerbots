/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronBeacon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "Creature.h"
#include "DBCEnums.h"
#include "EncounterHelpers.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "RaidHumanTankCall.h"
#include "RaidInstanceState.h"
#include "RaidTankDefensive.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WorldSession.h"
#include "YoggSaronCommon.h"
#include "YoggSaronDragPairs.h"
#include "YoggSaronState.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronPile.h"
#include "YoggSaronTankSaves.h"

namespace UldYoggSaron
{
namespace
{
struct YoggSaronBeaconLane
{
    Position const* drag;
    Position const* stage;
    char const* name;
};

constexpr uint8 YOGG_SARON_BEACON_LANE_NORTHEAST = 2;
std::array<YoggSaronBeaconLane, 3> const YOGG_SARON_BEACON_LANES = {
    {{&ULDUAR_YOGG_SARON_BEACON_DRAG_NORTH, &ULDUAR_YOGG_SARON_BEACON_STAGE_NORTH, "north"},
     {&ULDUAR_YOGG_SARON_BEACON_DRAG_SOUTH, &ULDUAR_YOGG_SARON_BEACON_STAGE_SOUTH, "south"},
     {&ULDUAR_YOGG_SARON_BEACON_DRAG_NORTHEAST, &ULDUAR_YOGG_SARON_BEACON_STAGE_NORTHEAST, "northeast"}}};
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

namespace
{
enum class YoggSaronDragCover : uint8
{
    Tank,
    Covered,
    Bare
};

YoggSaronDragCover YoggSaronDraggerCover(Player* member, uint32 withinMs)
{
    if (PlayerbotAI::IsTank(member))
        return YoggSaronDragCover::Tank;

    if (member->getClass() == CLASS_HUNTER)
        return member->HasAura(SPELL_DETERRENCE) || member->GetSpellHistory()->GetRemainingCooldown(SPELL_DETERRENCE) <= withinMs
                   ? YoggSaronDragCover::Covered
                   : YoggSaronDragCover::Bare;

    return RunningTankDefensive(member, true, 0) || ReadyTankDefensive(member, true, withinMs)
               ? YoggSaronDragCover::Covered
               : YoggSaronDragCover::Bare;
}

std::vector<Player*> YoggSaronBeaconDraggerOrder(Player* bot, std::list<Creature*> const& unmarked,
                                                 uint32 tauntWithinMs)
{
    std::vector<Player*> tanks;
    Group* group = bot->GetGroup();
    if (!group)
        return tanks;

    std::unordered_set<ObjectGuid> held;
    for (Creature* guardian : unmarked)
        if (Unit* victim = guardian->IsAlive() ? guardian->GetVictim() : nullptr)
        {
            held.insert(victim->GetGUID());
            if (ObjectGuid const owner = victim->GetCharmerOrOwnerGUID(); owner.IsPlayer())
                held.insert(owner);
        }

    uint32 tanksAlive = 0;
    uint32 tanksDragging = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource(); member && member->IsAlive() && PlayerbotAI::IsTank(member))
        {
            ++tanksAlive;
            if (YoggSaronBeaconDragging(member))
                ++tanksDragging;
        }

    std::vector<Player*> backups;
    std::vector<Player*> bareBackups;
    std::vector<Player*> hunters;
    std::vector<Player*> coolingHunters;
    std::vector<Player*> bears;
    std::vector<Player*> away;
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsYoggSaronBot(member) || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            member->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT ||
            held.count(member->GetGUID()) || YoggSaronBeaconDragging(member))
            continue;

        uint32 const taunt = YoggSaronTauntSpellId(member);
        if (!taunt || !member->HasSpell(taunt) || member->GetSpellHistory()->GetRemainingCooldown(taunt) > tauntWithinMs)
            continue;

        bool const staged = state && state->beaconStages.count(member->GetGUID());
        if (PlayerbotAI::IsTank(member))
            tanks.push_back(member);
        else if (YoggSaronMayDrag(member) && !staged &&
                 member->GetExactDist2d(ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT) > ULDUAR_YOGG_SARON_BEACON_AWAY_YD)
        {
            if (member->getClass() != CLASS_DRUID || YoggSaronBearReady(member))
                away.push_back(member);
        }
        else if (!PlayerbotAI::IsHeal(member) &&
                 (member->getClass() == CLASS_PALADIN || member->getClass() == CLASS_DEATH_KNIGHT))
            (YoggSaronDraggerCover(member, tauntWithinMs) == YoggSaronDragCover::Covered ? backups : bareBackups)
                .push_back(member);
        else if (member->getClass() == CLASS_HUNTER && member->GetSpellHistory()->GetRemainingCooldown(SPELL_DETERRENCE) > tauntWithinMs)
            coolingHunters.push_back(member);
        else if (member->getClass() == CLASS_HUNTER)
            hunters.push_back(member);
        else if (member->getClass() == CLASS_DRUID && !PlayerbotAI::IsHeal(member) &&
                 !PlayerbotAI::IsRanged(member) && YoggSaronBearReady(member))
            bears.push_back(member);
    }

    auto const byGuid = [](Player* left, Player* right) { return left->GetGUID() < right->GetGUID(); };
    std::sort(tanks.begin(), tanks.end(), byGuid);
    uint32 const tankSlots = tanksAlive > tanksDragging + 1 ? tanksAlive - tanksDragging - 1 : 0;
    if (tanks.size() > tankSlots)
        tanks.resize(tankSlots);
    std::sort(backups.begin(), backups.end(), byGuid);
    std::sort(bareBackups.begin(), bareBackups.end(), byGuid);
    std::sort(hunters.begin(), hunters.end(), byGuid);
    std::sort(coolingHunters.begin(), coolingHunters.end(), byGuid);
    std::sort(bears.begin(), bears.end(), byGuid);
    std::sort(away.begin(), away.end(), byGuid);
    tanks.insert(tanks.end(), backups.begin(), backups.end());
    tanks.insert(tanks.end(), hunters.begin(), hunters.end());
    tanks.insert(tanks.end(), bareBackups.begin(), bareBackups.end());
    tanks.insert(tanks.end(), coolingHunters.begin(), coolingHunters.end());
    tanks.insert(tanks.end(), bears.begin(), bears.end());
    tanks.insert(tanks.end(), away.begin(), away.end());

    return tanks;
}

bool YoggSaronMarkInShot(YoggSaronEncounterState const& state, Player* hunter, Creature* mark)
{
    auto const staged = state.beaconStages.find(hunter->GetGUID());

    return staged == state.beaconStages.end() ||
           mark->GetExactDist2d(*YOGG_SARON_BEACON_LANES[staged->second].drag) <=
               ULDUAR_YOGG_SARON_BEACON_SHOT_FIT_YD;
}

unsigned YoggSaronDragRank(YoggSaronEncounterState const& state, Player* member, YoggSaronDragCover cover,
                           Creature* mark)
{
    YoggSaronDragPairs::Dragger dragger;
    dragger.tank = cover == YoggSaronDragCover::Tank;
    dragger.covered = cover == YoggSaronDragCover::Covered;
    dragger.hunter = member->getClass() == CLASS_HUNTER;
    dragger.paladin = member->getClass() == CLASS_PALADIN;

    return YoggSaronDragPairs::Rank(dragger, dragger.hunter && YoggSaronMarkInShot(state, member, mark));
}

int32 YoggSaronDrainLifeElapsed(Unit* guardian)
{
    Spell* channel = guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE);
    if (!channel)
        channel = guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE_H);

    return channel ? std::max(0, channel->GetSpellInfo()->GetDuration() - channel->GetCastTimeRemaining()) : -1;
}
}

bool YoggSaronDrainLifeChannelling(Unit* guardian)
{
    return guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE) ||
           guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE_H);
}

Spell* YoggSaronDrainLifeKickable(Unit* guardian)
{
    Spell* channel = guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE);
    if (!channel)
        channel = guardian->FindCurrentSpellBySpellId(SPELL_GUARDIAN_DRAIN_LIFE_H);

    return channel && channel->getState() == SPELL_STATE_CASTING ? channel : nullptr;
}

bool YoggSaronHealingCut(Unit* guardian)
{
    return guardian->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_HEALING_PCT) <= ULDUAR_YOGG_SARON_HEALING_CUT_PCT;
}

bool YoggSaronBeaconHealOn(Unit* guardian)
{
    return guardian->HasAura(SPELL_EMPOWERING_SHADOWS_25) || guardian->HasAura(SPELL_EMPOWERING_SHADOWS_10);
}

bool YoggSaronMayDrag(Player* bot)
{
    return PlayerbotAI::IsTank(bot) || bot->getClass() == CLASS_HUNTER ||
           (!PlayerbotAI::IsHeal(bot) &&
            (bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_DEATH_KNIGHT ||
             (bot->getClass() == CLASS_DRUID && !PlayerbotAI::IsRanged(bot))));
}

bool YoggSaronDraggerWrathHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    return bot->getClass() == CLASS_PALADIN && !PlayerbotAI::IsTank(bot) && YoggSaronMayDrag(bot) &&
           YoggSaronInPhase3(botAI) && !YoggThorimKeeperActive(botAI) &&
           ReadyTankDefensive(bot, true, ULDUAR_YOGG_SARON_TANK_WRATH_LOCK_MS);
}

void UpdateYoggSaronBeaconDrags(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    if (!YoggSaronInPhase3(botAI) || YoggThorimKeeperActive(botAI))
    {
        state.beaconDrags.clear();
        state.beaconReturns.clear();
        state.beaconExternalClaims.clear();
        return;
    }

    uint32 const now = getMSTime();
    for (auto it = state.beaconDrags.begin(); it != state.beaconDrags.end();)
    {
        Creature* guardian = ObjectAccessor::GetCreature(*bot, it->first);
        Player* dragger = ObjectAccessor::GetPlayer(*bot, it->second.dragger);
        bool done = !guardian || !guardian->IsAlive() || !dragger || !dragger->IsAlive();

        int32 const channelMs = done ? -1 : YoggSaronDrainLifeElapsed(guardian);
        uint32 const sinceTaunt = getMSTimeDiff(it->second.tauntMs, now);
        bool const switchHidden = it->second.tauntMs && channelMs >= 0 &&
                                  sinceTaunt <= static_cast<uint32>(channelMs) + ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS;
        if (switchHidden)
            it->second.hiddenMs = now;

        bool const victimSettled =
            !switchHidden && (!it->second.hiddenMs ||
                              getMSTimeDiff(it->second.hiddenMs, now) >= ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS);
        bool const strayed = !done && it->second.tauntMs && guardian->GetVictim() != dragger;
        bool const bounced = strayed && dragger->getClass() != CLASS_HUNTER &&
                             sinceTaunt >= ULDUAR_YOGG_SARON_BEACON_TAUNT_BOUNCE_MS &&
                             sinceTaunt < ULDUAR_YOGG_SARON_BEACON_TAUNT_CHECK_MS &&
                             !guardian->HasAura(YoggSaronTauntSpellId(dragger), dragger->GetGUID());
        if (bounced || (strayed && sinceTaunt >= ULDUAR_YOGG_SARON_BEACON_TAUNT_CHECK_MS && victimSettled))
        {
            it = state.beaconDrags.erase(it);
            continue;
        }

        if (!done && guardian->GetEntry() != NPC_MARKED_IMMORTAL_GUARDIAN)
        {
            if (!it->second.markEndedMs)
                it->second.markEndedMs = now;

            done = guardian->HasAura(SPELL_EMPOWERING_SHADOWS_25) ||
                   guardian->HasAura(SPELL_EMPOWERING_SHADOWS_10) ||
                   getMSTimeDiff(it->second.markEndedMs, now) >= ULDUAR_YOGG_SARON_BEACON_HEAL_WAIT_MS;

            if (done && dragger)
                state.beaconReturns[it->first] = {dragger->GetGUID(), now};
        }

        it = done ? state.beaconDrags.erase(it) : std::next(it);
    }

    for (auto it = state.beaconReturns.begin(); it != state.beaconReturns.end();)
        it = getMSTimeDiff(it->second.releasedMs, now) > ULDUAR_YOGG_SARON_BEACON_RETURN_MS
                 ? state.beaconReturns.erase(it)
                 : std::next(it);
}

Unit* YoggSaronBeaconDragGuardian(PlayerbotAI* botAI, bool claim)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || !YoggSaronInPhase3(botAI) || YoggThorimKeeperActive(botAI))
        return nullptr;

    for (auto const& [guid, drag] : state->beaconDrags)
        if (drag.dragger == bot->GetGUID())
            return ObjectAccessor::GetCreature(*bot, guid);

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg)
        return nullptr;

    std::list<Creature*> found;
    yogg->GetCreatureListWithEntryInGrid(found, NPC_MARKED_IMMORTAL_GUARDIAN,
                                         ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);

    std::vector<Creature*> marked;
    for (Creature* guardian : found)
        if (guardian->IsAlive() && !state->beaconDrags.count(guardian->GetGUID()))
            marked.push_back(guardian);

    if (marked.empty())
        return nullptr;

    std::list<Creature*> unmarked;
    yogg->GetCreatureListWithEntryInGrid(unmarked, NPC_IMMORTAL_GUARDIAN, ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);

    std::vector<Player*> const order = YoggSaronBeaconDraggerOrder(bot, unmarked, 0);
    std::vector<std::pair<YoggSaronDragCover, Player*>> draggers;
    for (size_t i = 0; i < order.size() && i < marked.size(); ++i)
        draggers.emplace_back(YoggSaronDraggerCover(order[i], 0), order[i]);

    std::sort(marked.begin(), marked.end(),
              [](Creature* left, Creature* right)
              {
                  if (left->GetHealth() != right->GetHealth())
                      return left->GetHealth() > right->GetHealth();

                  return left->GetGUID() < right->GetGUID();
              });

    std::vector<std::vector<unsigned>> ranks;
    for (Creature* mark : marked)
    {
        std::vector<unsigned>& row = ranks.emplace_back();
        for (auto const& [cover, dragger] : draggers)
            row.push_back(YoggSaronDragRank(*state, dragger, cover, mark));
    }

    std::vector<size_t> const pairs = YoggSaronDragPairs::Pair(ranks);
    for (size_t i = 0; i < pairs.size(); ++i)
    {
        if (pairs[i] == YoggSaronDragPairs::NOBODY || draggers[pairs[i]].second != bot)
            continue;

        if (claim)
        {
            std::array<bool, YOGG_SARON_BEACON_LANES.size()> taken{};
            for (auto const& [guid, drag] : state->beaconDrags)
                taken[drag.lane] = true;

            auto const clearance = [&unmarked](Position const& spot)
            {
                float nearest = std::numeric_limits<float>::max();
                for (Creature* guardian : unmarked)
                    if (guardian->IsAlive())
                        nearest = std::min(nearest, guardian->GetExactDist2d(spot));

                return nearest;
            };

            uint8 lane = 0;
            auto const staged = state->beaconStages.find(bot->GetGUID());
            if (staged != state->beaconStages.end() && !taken[staged->second])
                lane = staged->second;
            else
            {
                std::tuple<bool, float, bool, float> best;
                for (uint8 index = 0; index < YOGG_SARON_BEACON_LANES.size(); ++index)
                {
                    Position const& spot = *YOGG_SARON_BEACON_LANES[index].drag;
                    auto const key = std::make_tuple(taken[index], -clearance(spot),
                                                     index == YOGG_SARON_BEACON_LANE_NORTHEAST,
                                                     bot->GetExactDist2d(spot));
                    if (!index || key < best)
                    {
                        lane = index;
                        best = key;
                    }
                }
            }

            ClaimYoggSaronBeaconDrag(bot, marked[i]->GetGUID(), lane);
        }

        return marked[i];
    }

    return nullptr;
}

bool YoggSaronBeaconDragging(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    for (auto const& [guid, drag] : state->beaconDrags)
        if (drag.dragger == bot->GetGUID())
            return true;

    return false;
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

Position const* YoggSaronBeaconStageSpot(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || state->markWindow)
        return nullptr;

    auto const it = state->beaconStages.find(bot->GetGUID());
    if (it == state->beaconStages.end())
        return nullptr;

    YoggSaronBeaconLane const& lane = YOGG_SARON_BEACON_LANES[it->second];

    return bot->getClass() == CLASS_HUNTER ? lane.drag : lane.stage;
}

bool YoggSaronBeaconStageWalking(Player* bot)
{
    Position const* spot = YoggSaronBeaconStageSpot(bot);

    return spot && bot->GetExactDist2d(*spot) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS;
}

namespace
{
YoggSaronBeaconLane const& YoggSaronBeaconLaneOf(Player* bot)
{
    if (YoggSaronEncounterState const* state = YoggSaronStateOf(bot))
        for (auto const& [guid, drag] : state->beaconDrags)
            if (drag.dragger == bot->GetGUID())
                return YOGG_SARON_BEACON_LANES[drag.lane];

    return YOGG_SARON_BEACON_LANES.front();
}
}

Position const& YoggSaronBeaconDragSpot(Player* bot) { return *YoggSaronBeaconLaneOf(bot).drag; }

Position const& YoggSaronBeaconReachSpot(Player* bot)
{
    Position const& stage = *YoggSaronBeaconLaneOf(bot).stage;

    return bot->GetExactDist2d(stage) > ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS
               ? stage
               : ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT;
}

bool YoggSaronBeaconTauntSent(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    return std::any_of(state->beaconDrags.begin(), state->beaconDrags.end(), [bot](auto const& drag)
                       { return drag.second.dragger == bot->GetGUID() && drag.second.tauntMs; });
}

namespace
{
std::vector<EncounterHelpers::HazardCircle> YoggSaronHealableGuardians(PlayerbotAI* botAI)
{
    std::vector<EncounterHelpers::HazardCircle> circles;
    YoggSaronEncounterState const* state = YoggSaronStateOf(botAI->GetBot());
    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!state || !yogg)
        return circles;

    std::list<Creature*> unmarked;
    yogg->GetCreatureListWithEntryInGrid(unmarked, NPC_IMMORTAL_GUARDIAN, ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);
    for (Creature* guardian : unmarked)
        if (guardian->IsAlive() && guardian->GetHealthPct() < ULDUAR_YOGG_SARON_BEACON_HEALABLE_PCT &&
            !state->beaconDrags.count(guardian->GetGUID()))
            circles.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_RADIUS);

    return circles;
}

bool YoggSaronOutsideCircles(std::vector<EncounterHelpers::HazardCircle> const& circles, Position const& spot)
{
    return std::none_of(circles.begin(), circles.end(), [&spot](EncounterHelpers::HazardCircle const& circle)
                        { return circle.first.GetExactDist2d(spot) < circle.second; });
}

uint32 YoggSaronMarkRunMs(Unit* mark, Position const& to)
{
    return ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS +
           static_cast<uint32>(mark->GetExactDist2d(to) / ULDUAR_YOGG_SARON_MARK_RUN_SPEED * IN_MILLISECONDS);
}

std::optional<Position> YoggSaronShotSpot(Player* bot, Unit* mark,
                                          std::vector<EncounterHelpers::HazardCircle> const& circles,
                                          Position const& lane, bool held)
{
    YoggSaronMine& mine = Mine(bot);
    uint32 const now = getMSTime();
    auto const inRange = [mark, held](float x, float y)
    { return held || mark->GetExactDist2d(x, y) <= ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE; };

    bool const searched = mine.shotSpotMark == mark->GetGUID() &&
                          getMSTimeDiff(mine.shotSpotMs, now) < ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_MS;
    if (searched && !mine.shotSpot)
        return std::nullopt;

    bool const stands = searched && YoggSaronOutsideCircles(circles, *mine.shotSpot) &&
                        inRange(mine.shotSpot->GetPositionX(), mine.shotSpot->GetPositionY());
    mine.shotSpotMark = mark->GetGUID();
    mine.shotSpotMs = now;
    if (stands)
        return mine.shotSpot;

    std::vector<EncounterHelpers::HazardCircle> wider = circles;
    for (EncounterHelpers::HazardCircle& circle : wider)
        circle.second += ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_SLACK;

    auto const accept = [bot, &inRange](float x, float y)
    { return inRange(x, y) && YoggSaronRouteClearOfBody(bot, x, y); };

    Position const found = EncounterHelpers::FindNearestPositionClearOfHazards(
        bot, wider, ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_RADIUS, ULDUAR_YOGG_SARON_SWEEP_STEP,
        ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &lane, accept);
    mine.shotSpot.reset();
    if (found != Position())
        mine.shotSpot = found;

    return mine.shotSpot;
}
}

YoggSaronHunterStand YoggSaronBeaconHunterStand(PlayerbotAI* botAI, Unit* mark, uint32 leftMs)
{
    Player* bot = botAI->GetBot();
    bool const held = mark->GetVictim() == bot || mark->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID());
    std::vector<EncounterHelpers::HazardCircle> const circles = YoggSaronHealableGuardians(botAI);

    Position const& full = *YoggSaronBeaconLaneOf(bot).drag;
    Position lane = full;
    float const reach = mark->GetExactDist2d(full);
    bool const shortened = !held && reach > ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE;
    if (shortened)
    {
        float const share = (ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE - 2.0f) / reach;
        lane.Relocate(mark->GetPositionX() + (full.GetPositionX() - mark->GetPositionX()) * share,
                      mark->GetPositionY() + (full.GetPositionY() - mark->GetPositionY()) * share,
                      full.GetPositionZ());
    }

    float const laneYd = bot->GetExactDist2d(lane);
    bool const arrived = laneYd <= ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS;
    uint32 const walkMs = static_cast<uint32>(laneYd / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS);
    bool const laneClear = !shortened || YoggSaronOutsideCircles(circles, lane);
    bool const laneInTime = laneClear && (arrived || walkMs + (held ? 0 : YoggSaronMarkRunMs(mark, lane)) <= leftMs);
    bool const clear = YoggSaronOutsideCircles(circles, bot->GetPosition());
    bool const inRange = held || mark->GetExactDist2d(bot) <= ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE;

    YoggSaronHunterStand stand;
    if (arrived && laneClear)
        stand.shot = "spot";
    else if (clear)
        stand.shot = "clear";
    else if (leftMs <= YoggSaronMarkRunMs(mark, bot->GetPosition()))
        stand.shot = "late";

    if (clear && inRange && (held || !laneInTime))
        return stand;

    if (!laneInTime)
        if (std::optional<Position> const spot = YoggSaronShotSpot(bot, mark, circles, full, held))
        {
            stand.spot = *spot;
            stand.walk = true;
            return stand;
        }

    if (!stand.shot && arrived)
        stand.shot = "lane";

    stand.spot = lane;
    stand.lane = true;
    stand.walk = !arrived;

    return stand;
}

Unit* YoggSaronBeaconReturning(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return nullptr;

    uint32 const now = getMSTime();
    for (auto const& [guid, release] : state->beaconReturns)
    {
        if (release.dragger != bot->GetGUID() ||
            getMSTimeDiff(release.releasedMs, now) > ULDUAR_YOGG_SARON_BEACON_RETURN_MS)
            continue;

        Creature* guardian = ObjectAccessor::GetCreature(*bot, guid);
        if (guardian && guardian->IsAlive() && guardian->GetVictim() == bot)
            return guardian;
    }

    return nullptr;
}

uint8 YoggSaronLooseGuardianTier(Player* bot, Unit* guardian)
{
    Player* victim = guardian->GetVictim() ? guardian->GetVictim()->ToPlayer() : nullptr;
    if (!victim)
        return 1;

    if (victim->getClass() == CLASS_HUNTER)
        return guardian->HasAura(SPELL_DISTRACTING_SHOT, victim->GetGUID()) ? 2 : 1;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return 1;

    auto const& returns = state->beaconReturns;
    auto const release = returns.find(guardian->GetGUID());
    bool const dragged = release != returns.end() && release->second.dragger == victim->GetGUID() &&
                         getMSTimeDiff(release->second.releasedMs, getMSTime()) <= ULDUAR_YOGG_SARON_BEACON_RETURN_MS;

    return dragged ? 0 : 1;
}

namespace
{
bool IsYoggSaronHealedGuardian(Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->GetHealthPct() < ULDUAR_YOGG_SARON_BEACON_DANGER_HEALTH_PCT)
        return false;

    uint32 const entry = unit->GetEntry();
    if (entry == NPC_MARKED_IMMORTAL_GUARDIAN)
        return true;

    return entry == NPC_IMMORTAL_GUARDIAN &&
           (unit->HasAura(SPELL_EMPOWERING_SHADOWS_25) || unit->HasAura(SPELL_EMPOWERING_SHADOWS_10));
}
}

Unit* YoggSaronHealedGuardianOn(PlayerbotAI* /*botAI*/, Player* victim)
{
    if (!victim)
        return nullptr;

    for (Unit* attacker : victim->getAttackers())
        if (attacker->GetVictim() == victim && IsYoggSaronHealedGuardian(attacker))
            return attacker;

    return nullptr;
}

Player* YoggSaronBeaconExternalVictim(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    uint32 const now = getMSTime();
    bool const draggersOnly = YoggSaronSavesOwned(botAI);

    Player* best = nullptr;
    bool bestDragger = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            (draggersOnly && !YoggSaronDraggerSaveOpen(member)) || !YoggSaronHealedGuardianOn(botAI, member))
            continue;

        bool const dragger =
            draggersOnly || YoggSaronBeaconDragging(member) || YoggSaronBeaconReturning(member);
        if (PlayerbotAI::IsTank(member) && !dragger &&
            member->GetHealthPct() >= ULDUAR_YOGG_SARON_BEACON_TANK_EXTERNAL_PCT)
            continue;

        if (state)
        {
            auto const claim = state->beaconExternalClaims.find(member->GetGUID());
            if (claim != state->beaconExternalClaims.end() &&
                getMSTimeDiff(claim->second, now) < ULDUAR_YOGG_SARON_BEACON_EXTERNAL_CLAIM_MS)
                continue;
        }

        if (IsYoggSaronBot(member) && (RunningTankDefensive(member, true, 0) || ReadyTankDefensive(member, true)))
            continue;

        if (!best || (dragger && !bestDragger) ||
            (dragger == bestDragger && member->GetHealthPct() < best->GetHealthPct()))
        {
            best = member;
            bestDragger = dragger;
        }
    }

    return best;
}

bool YoggSaronBeaconImmunityHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN && bot->getClass() != CLASS_MAGE)
        return false;

    return YoggSaronHealedGuardianOn(botAI, bot) != nullptr;
}

bool YoggSaronPaladinSacrificeHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    return bot->getClass() == CLASS_PALADIN && (YoggSaronBeaconDragging(bot) || YoggSaronBeaconReturning(bot) ||
                                                YoggSaronHealedGuardianOn(botAI, bot));
}

bool YoggSaronBeaconHunterHold(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    return bot->getClass() == CLASS_HUNTER && YoggSaronBeaconDragging(bot);
}

namespace
{
Unit* YoggSaronHunterShotMark(Player* bot)
{
    YoggSaronEncounterState const* state = bot->getClass() == CLASS_HUNTER ? YoggSaronStateOf(bot) : nullptr;
    if (!state)
        return nullptr;

    for (auto const& [guid, drag] : state->beaconDrags)
    {
        if (drag.dragger != bot->GetGUID())
            continue;

        Creature* guardian = ObjectAccessor::GetCreature(*bot, guid);
        if (guardian && guardian->IsAlive() && guardian->GetVictim() == bot &&
            guardian->HasAura(SPELL_DISTRACTING_SHOT, bot->GetGUID()))
            return guardian;
    }

    return nullptr;
}
}

Unit* YoggSaronHunterDeterrenceMark(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Unit* mark = YoggSaronHunterShotMark(bot);
    if (!mark || bot->HasAura(SPELL_DETERRENCE) ||
        bot->GetExactDist2d(mark) > mark->GetMeleeRange(bot) + ULDUAR_YOGG_SARON_BEACON_DETERRENCE_LEAD)
        return nullptr;

    return botAI->CanCastSpell(SPELL_DETERRENCE, bot) ? mark : nullptr;
}

float YoggSaronHunterDeterrenceHeading(PlayerbotAI* botAI, Unit* mark)
{
    Player* bot = botAI->GetBot();
    float const towardMark = bot->GetAngle(mark);
    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg || !yogg->HasAura(SPELL_LUNATIC_GAZE_YS))
        return towardMark;

    std::optional<YoggSaronPile::Facing> const clear =
        YoggSaronPile::Best({towardMark}, std::nullopt, bot->GetAngle(yogg), towardMark);

    return clear && clear->covered > 0 ? Position::NormalizeOrientation(clear->heading) : towardMark;
}

bool YoggSaronBeaconBearHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_DRUID)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    bool const held = (state && state->beaconStages.count(bot->GetGUID())) || YoggSaronBeaconDragging(bot) ||
                      YoggSaronBeaconReturning(bot);

    return held && YoggSaronInPhase3(botAI);
}

bool YoggSaronInBearForm(Player* druid)
{
    return druid->GetShapeshiftForm() == FORM_BEAR || druid->GetShapeshiftForm() == FORM_DIREBEAR;
}

bool YoggSaronBearReady(Player* druid)
{
    if (YoggSaronInBearForm(druid))
        return true;

    for (uint32 const spell : {SPELL_DRUID_DIRE_BEAR_FORM, SPELL_DRUID_BEAR_FORM})
    {
        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spell);
        if (!spellInfo || !druid->HasSpell(spell))
            continue;

        int32 const cost = spellInfo->CalcPowerCost(druid, spellInfo->GetSchoolMask());
        if (static_cast<int32>(druid->GetPower(POWER_MANA)) >= cost)
            return true;
    }

    return false;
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

    return state && state->markWindow &&
           std::find(state->markKickers.begin(), state->markKickers.end(), bot->GetGUID()) != state->markKickers.end();
}

namespace
{
bool YoggSaronBeaconLanesHealReach(Unit* unit, size_t lanes)
{
    float const reach =
        ULDUAR_YOGG_SARON_BEACON_HEAL_RADIUS + ULDUAR_YOGG_SARON_BEACON_HEAL_SLACK + unit->GetObjectSize();

    for (size_t index = 0; index < lanes && index < YOGG_SARON_BEACON_LANES.size(); ++index)
        if (unit->GetExactDist2d(*YOGG_SARON_BEACON_LANES[index].drag) <= reach)
            return true;

    return false;
}
}

bool YoggSaronBeaconHealReaches(Unit* unit)
{
    return YoggSaronBeaconLanesHealReach(unit, YOGG_SARON_BEACON_LANES.size());
}

bool YoggSaronStagedBeaconHealReaches(Unit* unit)
{
    return YoggSaronBeaconLanesHealReach(unit, unit->GetMap()->Is25ManRaid() ? ULDUAR_YOGG_SARON_BEACON_STAGERS_25
                                                                             : ULDUAR_YOGG_SARON_BEACON_STAGERS_10);
}

namespace
{
void YoggSaronPickMarkKickers(Player* bot, YoggSaronEncounterState& state, Unit* mark)
{
    state.markKickers.clear();

    using Rank = std::tuple<float, uint32, bool, ObjectGuid>;
    std::vector<std::pair<Rank, Player*>> ranked;
    for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = IsYoggSaronBot(member) ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!memberAI || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            member->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT ||
            YoggSaronBeaconDragging(member) || state.beaconStages.count(member->GetGUID()))
            continue;

        bool found = false;
        Rank best;
        for (char const* spell : YoggSaronInterruptSpellsFor(member, mark))
        {
            uint32 const id = memberAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
            SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
            if (!info || member->GetSpellHistory()->GetRemainingCooldown(id) > ULDUAR_YOGG_SARON_MARK_KICKER_READY_MS)
                continue;

            Rank const rank{-info->GetMaxRange(false), std::max(info->RecoveryTime, info->CategoryRecoveryTime),
                            PlayerbotAI::IsHeal(member), member->GetGUID()};
            if (!found || rank < best)
            {
                best = rank;
                found = true;
            }
        }

        if (found)
            ranked.emplace_back(best, member);
    }

    std::sort(ranked.begin(), ranked.end(),
              [](auto const& left, auto const& right) { return left.first < right.first; });

    for (size_t i = 0; i < ranked.size() && i < ULDUAR_YOGG_SARON_MARK_KICKERS; ++i)
        state.markKickers.push_back(ranked[i].second->GetGUID());
}
}

void YoggSaronTickBeacon(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || !bot->GetGroup() ||
        bot->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return;

    constexpr uint32 scanIntervalMs = 200;
    uint32 const now = getMSTime();
    if (getMSTimeDiff(state.beaconScanMs, now) < scanIntervalMs)
        return;

    state.beaconScanMs = now;

    if (!YoggSaronInPhase3(botAI) || YoggThorimKeeperActive(botAI))
    {
        state.beaconClockMs = 0;
        state.lastMarkMs = 0;
        state.stageDueMs = 0;
        state.markWindow = false;
        state.beaconStages.clear();
        state.markKickers.clear();
        return;
    }

    if (!state.beaconClockMs)
        state.beaconClockMs = now;

    Creature* yogg = YoggSaronNearestCreature(botAI, NPC_YOGG_SARON);
    if (!yogg)
        return;

    std::list<Creature*> found;
    yogg->GetCreatureListWithEntryInGrid(found, NPC_MARKED_IMMORTAL_GUARDIAN,
                                         ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);
    Unit* mark = nullptr;
    for (Creature* guardian : found)
        if (guardian->IsAlive())
            mark = guardian;

    bool const window = mark || !state.beaconDrags.empty();
    if (window && !state.markWindow && mark)
    {
        state.markWindow = true;
        state.lastMarkMs = now;
        YoggSaronPickMarkKickers(bot, state, mark);
    }
    else if (!window && state.markWindow)
    {
        state.markWindow = false;
        state.markKickers.clear();
        state.beaconStages.clear();
    }

    if (window)
        return;

    uint32 const due = (state.lastMarkMs ? state.lastMarkMs : state.beaconClockMs) + ULDUAR_YOGG_SARON_BEACON_PERIOD_MS;
    int32 const left = static_cast<int32>(due - now);
    if (left < -static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_STAGE_TIMEOUT_MS))
    {
        state.beaconStages.clear();
        return;
    }

    if (left > static_cast<int32>(ULDUAR_YOGG_SARON_BEACON_STAGE_LEAD_MS) || state.stageDueMs == due)
        return;

    state.stageDueMs = due;

    std::list<Creature*> unmarked;
    yogg->GetCreatureListWithEntryInGrid(unmarked, NPC_IMMORTAL_GUARDIAN, ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS);
    std::vector<Player*> const order =
        YoggSaronBeaconDraggerOrder(bot, unmarked, static_cast<uint32>(std::max(0, left)));

    size_t const stagers =
        bot->GetMap()->Is25ManRaid() ? ULDUAR_YOGG_SARON_BEACON_STAGERS_25 : ULDUAR_YOGG_SARON_BEACON_STAGERS_10;
    size_t const count = std::min<size_t>(stagers, YOGG_SARON_BEACON_LANES.size());
    std::array<Player*, YOGG_SARON_BEACON_LANES.size()> lanes{};
    std::copy(order.begin(), order.begin() + std::min(order.size(), count), lanes.begin());
    if (count > YOGG_SARON_BEACON_LANE_NORTHEAST && lanes[YOGG_SARON_BEACON_LANE_NORTHEAST])
    {
        auto const hunter = std::find_if(lanes.begin(), lanes.end(),
                                         [](Player* stager) { return stager->getClass() == CLASS_HUNTER; });
        if (hunter != lanes.end())
            std::swap(*hunter, lanes[YOGG_SARON_BEACON_LANE_NORTHEAST]);
    }

    std::string names;
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        if (!lanes[i])
            continue;

        state.beaconStages[lanes[i]->GetGUID()] = static_cast<uint8>(i);
        names += (names.empty() ? "" : " ") + lanes[i]->GetName();
    }
}
}
