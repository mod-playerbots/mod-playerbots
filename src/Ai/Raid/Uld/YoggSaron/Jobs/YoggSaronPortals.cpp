/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronPortals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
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
#include "YoggSaronPortalRun.h"
#include "YoggSaronState.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
YoggSaronPortalWave YoggSaronPortalWaveState(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronPhase(botAI) != 2)
        return YoggSaronPortalWave();

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    uint32 const now = getMSTime();

    YoggSaronPortalWave answer;
    answer.active = true;
    answer.ordinal = state ? state->waveOrdinal : 0;
    answer.portalsUp =
        bot->FindNearestCreature(NPC_DESCEND_INTO_MADNESS, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS, true) != nullptr;

    int32 const remaining = static_cast<int32>((state ? state->nextWaveMs : 0) - now);
    answer.msToNextWave = remaining > 0 ? static_cast<uint32>(remaining) : 0;

    return answer;
}

namespace
{
YoggSaronPortalWave AdvanceYoggSaronPortalWave(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();

    if (YoggSaronPhase(botAI) != 2)
    {
        state.phase2StartMs = 0;
        state.lastWaveMs = 0;
        state.nextWaveMs = 0;
        state.slotWave = 0;
        state.returnPlanWave = 0;
        return YoggSaronPortalWave();
    }

    state.phase3StartMs = 0;
    state.lastRoarMs = 0;
    state.tankSwap = YoggSaronEncounterState::TankSwap();
    state.tankLohClaims.clear();
    state.kickNudges.clear();

    bool const portalsUp =
        bot->FindNearestCreature(NPC_DESCEND_INTO_MADNESS, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS, true) != nullptr;

    if (!state.phase2StartMs)
    {
        state.phase2StartMs = now;
        state.nextWaveMs = now + ULDUAR_YOGG_SARON_PORTAL_FIRST_WAVE_MS;
    }

    if (portalsUp &&
        (!state.lastWaveMs || getMSTimeDiff(state.lastWaveMs, now) > ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS))
    {
        state.lastWaveMs = now;
        state.nextWaveMs = now + ULDUAR_YOGG_SARON_PORTAL_WAVE_PERIOD_MS;
        ++state.waveOrdinal;
        state.wave = state.waveOrdinal;
    }
    // Signed on purpose: getMSTimeDiff reads a wave still ahead as a timer wrap, ~4.29e9 ms late.
    else if (!portalsUp && state.nextWaveMs &&
             static_cast<int32>(now - state.nextWaveMs) > static_cast<int32>(ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS))
    {
        state.nextWaveMs += ULDUAR_YOGG_SARON_PORTAL_WAVE_PERIOD_MS;
    }

    YoggSaronPortalWave answer;
    answer.active = true;
    answer.ordinal = state.waveOrdinal;
    answer.portalsUp = portalsUp;

    int32 const remaining = static_cast<int32>(state.nextWaveMs - now);
    answer.msToNextWave = remaining > 0 ? static_cast<uint32>(remaining) : 0;

    return answer;
}
}

std::vector<Player*> GetYoggSaronBrainTeam(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    Group* group = bot->GetGroup();
    if (!group)
        return {};

    uint32 size = IsRaid25Man(bot) ? ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN
                                  : ULDUAR_YOGG_SARON_PORTAL_SPOTS_10MAN;

    Player* master = botAI->GetMaster();
    bool const masterTakesOne = master && master->GetGroup() == group && !PlayerbotAI::IsTank(master);
    if (masterTakesOne && size)
        --size;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);

    std::vector<Player*> melee, healers, ranged;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || PlayerbotAI::IsTank(member))
            continue;

        if (masterTakesOne && member == master)
            continue;

        if (state && state->benched.count(member->GetGUID()))
            continue;

        if (PlayerbotAI::IsHeal(member))
            healers.push_back(member);
        else if (PlayerbotAI::IsMelee(member))
            melee.push_back(member);
        else
            ranged.push_back(member);
    }

    auto const byGuid = [](Player* left, Player* right) { return left->GetGUID() < right->GetGUID(); };
    std::sort(melee.begin(), melee.end(), byGuid);
    std::sort(ranged.begin(), ranged.end(), byGuid);

    auto const wieldsValanyr = [](Player* healer)
    {
        Item* mainHand = healer->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        return mainHand && mainHand->GetEntry() == ITEM_VALANYR;
    };
    auto const mobileRank = [](Player* healer)
    {
        switch (healer->getClass())
        {
            case CLASS_PRIEST:
                return 0;
            case CLASS_DRUID:
                return 1;
            case CLASS_SHAMAN:
                return 2;
            case CLASS_PALADIN:
                return 3;
            default:
                return 4;
        }
    };
    std::sort(healers.begin(), healers.end(),
              [&](Player* left, Player* right)
              {
                  bool const leftValanyr = wieldsValanyr(left);
                  if (leftValanyr != wieldsValanyr(right))
                      return leftValanyr;

                  int const leftRank = mobileRank(left);
                  int const rightRank = mobileRank(right);
                  return leftRank != rightRank ? leftRank < rightRank : left->GetGUID() < right->GetGUID();
              });

    bool const botHealerGoes = !healers.empty() && !(masterTakesOne && PlayerbotAI::IsHeal(master));
    if (botHealerGoes && size && melee.size() >= size)
        melee.resize(size - 1);

    std::vector<Player*> team = melee;
    auto otherHealers = healers.begin();
    if (botHealerGoes)
        team.push_back(*otherHealers++);
    team.insert(team.end(), ranged.begin(), ranged.end());
    team.insert(team.end(), otherHealers, healers.end());

    if (team.size() > size)
        team.resize(size);

    return team;
}

namespace
{
bool YoggSaronPortalOpen(Creature const* portal)
{
    return portal && portal->IsAlive() && portal->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
}

bool YoggSaronPortalClaimedByOther(Player* bot, YoggSaronEncounterState const& state, Creature const* portal,
                                   uint32 spotCount)
{
    for (auto const& [guid, slot] : state.portalSlot)
    {
        if (guid == bot->GetGUID() || slot >= spotCount ||
            portal->GetExactDist2d(ULDUAR_YOGG_SARON_PORTAL_SPOTS[slot]) > ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS)
            continue;

        Player* owner = ObjectAccessor::GetPlayer(*bot, guid);
        return owner && owner->IsAlive() && !YoggSaronOnBrainLevel(owner);
    }

    return false;
}

void YoggSaronBenchLowSanity(PlayerbotAI* botAI, YoggSaronEncounterState& state)
{
    Player* bot = botAI->GetBot();
    Creature* brain = YoggSaronNearestCreature(botAI, NPC_BRAIN);
    bool const lastTrip = brain && brain->GetHealthPct() <= ULDUAR_YOGG_SARON_LAST_TRIP_BRAIN_PCT;
    uint32 const line =
        lastTrip ? ULDUAR_YOGG_SARON_LAST_TRIP_MIN_SANITY : ULDUAR_YOGG_SARON_BRAIN_TEAM_MIN_SANITY;

    std::unordered_set<ObjectGuid> low;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && YoggSaronSanityOf(member) < line)
                low.insert(member->GetGUID());
        }
    }

    std::vector<ObjectGuid> const was(state.benched.begin(), state.benched.end());
    for (ObjectGuid const& guid : was)
        if (!low.count(guid))
            state.benched.erase(guid);

    for (ObjectGuid const& guid : low)
        state.benched.insert(guid);
}

std::vector<int> PairYoggSaronPortalSpots(std::vector<Player*> const& team,
                                          std::unordered_map<ObjectGuid, uint8> const& previous, uint32 spotCount)
{
    using YoggSaronPortalRun::NO_SPOT;
    using YoggSaronPortalRun::Point;

    std::vector<Point> walkers;
    for (Player* member : team)
        walkers.push_back({member->GetPositionX(), member->GetPositionY()});

    std::vector<Point> spots;
    for (uint32 spot = 0; spot < spotCount; ++spot)
        spots.push_back({ULDUAR_YOGG_SARON_PORTAL_SPOTS[spot].GetPositionX(),
                         ULDUAR_YOGG_SARON_PORTAL_SPOTS[spot].GetPositionY()});

    std::vector<int> slots(team.size(), NO_SPOT);
    std::vector<bool> fixed(team.size(), false);
    std::vector<bool> taken(spotCount, false);
    for (bool const holders : {true, false})
    {
        for (size_t i = 0; i < team.size(); ++i)
        {
            auto const held = previous.find(team[i]->GetGUID());
            if (slots[i] != NO_SPOT || held == previous.end() || held->second >= spotCount || taken[held->second])
                continue;

            bool const holding =
                YoggSaronPortalRun::Distance(walkers[i], spots[held->second]) <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS;
            if (holders && !holding)
                continue;

            slots[i] = held->second;
            fixed[i] = holding;
            taken[held->second] = true;
        }
    }

    while (true)
    {
        size_t pick = team.size();
        uint32 pickSlot = spotCount;
        float pickDistance = 0.0f;
        for (size_t i = 0; i < team.size(); ++i)
        {
            if (slots[i] != NO_SPOT)
                continue;

            for (uint32 candidate = 0; candidate < spotCount; ++candidate)
            {
                if (taken[candidate])
                    continue;

                float const distance = YoggSaronPortalRun::Distance(walkers[i], spots[candidate]);
                if (pick == team.size() || distance < pickDistance)
                {
                    pick = i;
                    pickSlot = candidate;
                    pickDistance = distance;
                }
            }
        }

        if (pick == team.size())
            break;

        taken[pickSlot] = true;
        slots[pick] = static_cast<int>(pickSlot);
    }

    YoggSaronPortalRun::Relieve(walkers, fixed, spots, slots);

    return slots;
}
}

void UpdateYoggSaronPortals(YoggSaronEncounterState& state, PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    YoggSaronPortalWave const wave = AdvanceYoggSaronPortalWave(state, botAI);
    if (!wave.active)
        return;

    uint32 const spotCount = IsRaid25Man(bot) ? ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN
                                             : ULDUAR_YOGG_SARON_PORTAL_SPOTS_10MAN;

    uint32 const assignmentWave = wave.ordinal + (wave.portalsUp ? 0 : 1);

    bool teamBack = false;
    if (!wave.portalsUp && state.returnPlanWave != assignmentWave)
    {
        Creature* brain = state.lastWaveMs ? YoggSaronNearestCreature(botAI, NPC_BRAIN) : nullptr;
        teamBack = state.lastWaveMs
                       ? brain && brain->IsAlive() && !brain->FindCurrentSpellBySpellId(SPELL_INDUCE_MADNESS)
                       : wave.msToNextWave <= ULDUAR_YOGG_SARON_PORTAL_FIRST_PLAN_MS;
    }

    bool const newWave = state.slotWave != assignmentWave;

    if (newWave || teamBack || (wave.portalsUp && !state.slotPortalsUp))
    {
        if (teamBack)
            state.returnPlanWave = assignmentWave;

        if (newWave || teamBack)
            YoggSaronBenchLowSanity(botAI, state);

        std::unordered_map<ObjectGuid, uint8> const previous = newWave || teamBack
                                                                    ? std::unordered_map<ObjectGuid, uint8>()
                                                                    : state.portalSlot;

        state.slotWave = assignmentWave;
        state.slotPortalsUp = wave.portalsUp;
        state.portalSlot.clear();

        std::vector<Player*> const team = GetYoggSaronBrainTeam(botAI);

        std::vector<int> const slots = PairYoggSaronPortalSpots(team, previous, spotCount);
        for (size_t i = 0; i < team.size(); ++i)
            if (slots[i] != YoggSaronPortalRun::NO_SPOT)
                state.portalSlot[team[i]->GetGUID()] = static_cast<uint8>(slots[i]);
    }
}

namespace
{
bool YoggSaronSpreadBegun(YoggSaronMine const& mine, YoggSaronEncounterState const& state)
{
    return mine.spreadWave == state.slotWave && static_cast<int32>(mine.spreadUntilMs - getMSTime()) > 0;
}

YoggSaronPortalIntent YoggSaronPortalPlanNow(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI->GetBot();

    YoggSaronPortalWave const wave = YoggSaronPortalWaveState(botAI);
    if (!wave.active)
        return YOGG_SARON_PORTAL_NOT_TEAM;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);

    uint32 const spotCount = IsRaid25Man(bot) ? ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN
                                             : ULDUAR_YOGG_SARON_PORTAL_SPOTS_10MAN;

    uint8 slot = 0;
    bool assigned = false;
    if (state)
    {
        auto const assignment = state->portalSlot.find(bot->GetGUID());
        if (assignment != state->portalSlot.end())
        {
            slot = assignment->second;
            assigned = true;
        }
    }

    YoggSaronPortalIntent intent = YOGG_SARON_PORTAL_NOT_TEAM;
    if (assigned)
    {
        spot = ULDUAR_YOGG_SARON_PORTAL_SPOTS[slot];

        if (wave.portalsUp)
        {
            std::list<Creature*> portals;
            bot->GetCreatureListWithEntryInGrid(portals, NPC_DESCEND_INTO_MADNESS,
                                                ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS);

            portals.remove_if([](Creature* portal) { return !YoggSaronPortalOpen(portal); });

            auto const atSpot = [&spot](Creature* portal)
            { return portal->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS; };
            if (std::none_of(portals.begin(), portals.end(), atSpot))
            {
                Creature* nearest = nullptr;
                for (Creature* portal : portals)
                    if (!YoggSaronPortalClaimedByOther(bot, *state, portal, spotCount) &&
                        (!nearest || bot->GetExactDist2d(portal) < bot->GetExactDist2d(nearest)))
                        nearest = portal;

                if (nearest)
                    spot = nearest->GetPosition();
            }
        }

        float const distance = bot->GetExactDist2d(spot);
        if (distance <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS)
            intent = YOGG_SARON_PORTAL_HOLDING;
        else if (wave.portalsUp)
            intent = YOGG_SARON_PORTAL_LATE;
        else
        {
            float const speed = bot->GetSpeed(MOVE_RUN);
            uint32 lead = ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_FLOOR_MS;
            if (speed > 0.0f)
                lead = std::max(lead, static_cast<uint32>(distance / speed *
                                                          ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_SAFETY *
                                                          IN_MILLISECONDS));

            YoggSaronMine& mine = Mine(bot);
            if (wave.msToNextWave <= lead)
            {
                mine.spreadWave = state->slotWave;
                mine.spreadUntilMs = state->nextWaveMs + ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS;
            }

            intent = YoggSaronSpreadBegun(mine, *state) ? YOGG_SARON_PORTAL_SPREADING : YOGG_SARON_PORTAL_WAITING;
        }
    }

    return intent;
}
}

YoggSaronPortalIntent YoggSaronPortalPlan(PlayerbotAI* botAI, Position& spot)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(botAI);
    if (!reads)
        return YoggSaronPortalPlanNow(botAI, spot);

    // keyed on the ms too: the wave clock decides when the spread starts
    uint32 const now = getMSTime();
    if (reads->portalPlanRead && reads->portalPlanMs == now)
    {
        YoggSaronPortalIntent const intent = static_cast<YoggSaronPortalIntent>(reads->portalIntent);
        if (intent != YOGG_SARON_PORTAL_NOT_TEAM)
            spot = reads->portalSpot;

        return intent;
    }

    YoggSaronPortalIntent const intent = YoggSaronPortalPlanNow(botAI, spot);
    reads->portalPlanRead = true;
    reads->portalPlanMs = now;
    reads->portalIntent = intent;
    reads->portalSpot = spot;

    return intent;
}

Creature* YoggSaronPlannedPortal(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA)
        return nullptr;

    Position spot;
    if (YoggSaronPortalPlan(botAI, spot) != YOGG_SARON_PORTAL_HOLDING)
        return nullptr;

    std::list<Creature*> portals;
    bot->GetCreatureListWithEntryInGrid(portals, NPC_DESCEND_INTO_MADNESS,
                                        ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS * 2.0f);
    for (Creature* portal : portals)
        if (YoggSaronPortalOpen(portal) &&
            portal->GetExactDist2d(spot) <= ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS)
            return portal;

    return nullptr;
}

bool YoggSaronPortalWalkSpot(PlayerbotAI* botAI, Position& spot)
{
    YoggSaronPortalIntent const intent = YoggSaronPortalPlan(botAI, spot);

    return intent == YOGG_SARON_PORTAL_SPREADING || intent == YOGG_SARON_PORTAL_HOLDING ||
           intent == YOGG_SARON_PORTAL_LATE;
}

bool YoggSaronPortalWalkPending(PlayerbotAI* botAI)
{
    Position spot;
    return YoggSaronPortalWalkSpot(botAI, spot);
}

bool YoggSaronPortalDash(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA || !YoggSaronPortalWaveState(botAI).portalsUp)
        return false;

    Position spot;
    YoggSaronPortalIntent const intent = YoggSaronPortalPlan(botAI, spot);
    if ((intent != YOGG_SARON_PORTAL_HOLDING && intent != YOGG_SARON_PORTAL_LATE) ||
        !YoggSaronRouteClearOfBody(bot, spot.GetPositionX(), spot.GetPositionY()))
        return false;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NPC_DEATH_RAY, ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS);

    std::vector<YoggSaronPortalRun::Point> rays;
    for (Creature* ray : found)
        if (ray->IsAlive())
            rays.push_back({ray->GetPositionX(), ray->GetPositionY()});

    return YoggSaronPortalRun::Outruns({bot->GetPositionX(), bot->GetPositionY()},
                                       {spot.GetPositionX(), spot.GetPositionY()}, bot->GetSpeed(MOVE_RUN), rays);
}

bool YoggSaronPortalSideLeg(PlayerbotAI* botAI, Position const& destination, Position& leg)
{
    Player* bot = botAI->GetBot();
    YoggSaronMine& mine = Mine(bot);
    uint32 const now = getMSTime();

    std::vector<Position> const wedges =
        GetYoggSaronCrushWedges(botAI, ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH + ULDUAR_YOGG_SARON_CRUSH_RANGE);
    std::vector<Position> const reaches = GetYoggSaronCrusherReaches(
        botAI, ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH + ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS);

    auto const open = [&](float x, float y)
    {
        if (ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y) > ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE ||
            !YoggSaronRouteClearOfBody(bot, x, y) || YoggSaronWalkMeetsDeathRay(bot, x, y) ||
            InYoggSaronCrushWedge(wedges, x, y, ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC))
            return false;

        return std::none_of(reaches.begin(), reaches.end(), [x, y](Position const& reach)
                            { return reach.GetExactDist2d(x, y) < ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS; });
    };

    if (mine.portalLeg && getMSTimeDiff(mine.portalLegMs, now) < ULDUAR_YOGG_SARON_PORTAL_LEG_HOLD_MS &&
        bot->GetExactDist2d(*mine.portalLeg) > ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS &&
        open(mine.portalLeg->GetPositionX(), mine.portalLeg->GetPositionY()))
    {
        leg = *mine.portalLeg;
        return true;
    }

    mine.portalLeg.reset();

    float const bearing = bot->GetAngle(destination.GetPositionX(), destination.GetPositionY());
    for (uint32 step = 1; step <= ULDUAR_YOGG_SARON_PORTAL_LEG_STEPS; ++step)
    {
        for (float const side : {1.0f, -1.0f})
        {
            float const heading = bearing + side * step * ULDUAR_YOGG_SARON_PORTAL_LEG_TURN;
            float const x = bot->GetPositionX() + std::cos(heading) * ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH;
            float const y = bot->GetPositionY() + std::sin(heading) * ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH;
            if (!open(x, y))
                continue;

            leg = Position(x, y, bot->GetPositionZ());
            mine.portalLeg = leg;
            mine.portalLegMs = now;
            return true;
        }
    }

    return false;
}

Player* YoggSaronHealerOnTheWayDown(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!group || !state)
        return nullptr;

    Player* const master = botAI->GetMaster();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !PlayerbotAI::IsHeal(member) ||
            YoggSaronRoomOf(member) != YOGG_SARON_ROOM_ARENA ||
            (member != master && !state->portalSlot.count(member->GetGUID())))
            continue;

        std::list<Creature*> portals;
        member->GetCreatureListWithEntryInGrid(portals, NPC_DESCEND_INTO_MADNESS,
                                               ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS);
        if (std::any_of(portals.begin(), portals.end(), [](Creature* portal) { return YoggSaronPortalOpen(portal); }))
            return member;
    }

    return nullptr;
}

bool YoggSaronHoldingPortalSpot(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetPositionZ() < ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT)
        return false;

    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return false;

    auto const assignment = state->portalSlot.find(bot->GetGUID());
    if (assignment == state->portalSlot.end() ||
        bot->GetExactDist2d(ULDUAR_YOGG_SARON_PORTAL_SPOTS[assignment->second]) > ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS)
        return false;

    Position spot;
    return YoggSaronPortalPlan(botAI, spot) == YOGG_SARON_PORTAL_HOLDING;
}

bool YoggSaronOwnsPortalWalk(PlayerbotAI* botAI)
{
    if (YoggSaronHoldingPortalSpot(botAI))
        return true;

    Player* bot = botAI->GetBot();
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state || YoggSaronRoomOf(bot) != YOGG_SARON_ROOM_ARENA || !state->portalSlot.count(bot->GetGUID()))
        return false;

    YoggSaronMine const* mine = MineOf(bot);
    uint32 const now = getMSTime();
    bool const open =
        state->lastWaveMs && getMSTimeDiff(state->lastWaveMs, now) < ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS;
    if (!open && (!mine || !YoggSaronSpreadBegun(*mine, *state)))
        return false;

    Position spot;
    YoggSaronPortalIntent const intent = YoggSaronPortalPlan(botAI, spot);

    return (intent == YOGG_SARON_PORTAL_SPREADING || intent == YOGG_SARON_PORTAL_LATE) &&
           !YoggSaronWalkGaveUp(bot, "enter", spot);
}
}
