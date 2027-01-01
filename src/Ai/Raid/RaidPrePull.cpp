/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidPrePull.h"
#include "Chat.h"
#include "DBCStores.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RaidInstanceState.h"
#include "RaidWaitingPlaces.h"
#include "ServerFacade.h"
#include "Spell.h"
#include "Timer.h"
#include "WorldPacket.h"
#include <map>
#include <utility>

using namespace RaidPrePullSchedule;

namespace
{
constexpr float READY_HEALTH_PCT = 80.0f;
constexpr float READY_MANA_PCT = 80.0f;
constexpr uint32 REST_AFTER_REFUSAL_MS = 30 * IN_MILLISECONDS;
constexpr uint32 ENGAGED_PHASE_MS = 3000;
constexpr int32 ZERO_SETTLED_MS = REST_ENDS_MS + 1000;
constexpr size_t WHISPER_LINE_LENGTH = 240;

RaidInstanceState<RaidPrePullState> states;
std::unordered_map<uint32, RaidPrePullConfig> raidConfigs;

bool SharesInstance(Player* member, Player* other)
{
    return member && other && member->IsInWorld() && member->GetMapId() == other->GetMapId() &&
           member->GetInstanceId() == other->GetInstanceId();
}

template <class Visit>
void ForEachMember(Player* player, Visit&& visit)
{
    if (Group* group = player->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->GetSource())
                visit(member);
}

Player* AnyBotWith(Player* leader)
{
    Player* found = nullptr;
    ForEachMember(leader, [&](Player* member)
                  {
                      if (!found && SharesInstance(member, leader) && GET_PLAYERBOT_AI(member))
                          found = member;
                  });
    return found;
}

std::string Text(char const* name, char const* defaultText, std::map<std::string, std::string> placeholders = {})
{
    return PlayerbotTextMgr::instance().GetBotTextOrDefault(name, defaultText, std::move(placeholders));
}

void Send(Player* from, Player* to, ChatMsg type, std::string const& text)
{
    WorldPacket data;
    ChatHandler::BuildChatPacket(data, type, LANG_UNIVERSAL, from->GetGUID(), to->GetGUID(), text, CHAT_TAG_NONE,
                                 from->GetName());
    ServerFacade::instance().SendPacket(to, &data);
}

void Whisper(Player* from, Player* to, std::string text)
{
    while (text.size() > WHISPER_LINE_LENGTH)
    {
        size_t cut = text.rfind(' ', WHISPER_LINE_LENGTH);
        if (cut == std::string::npos || !cut)
            cut = WHISPER_LINE_LENGTH;

        Send(from, to, CHAT_MSG_WHISPER, text.substr(0, cut));
        text.erase(0, text.find_first_not_of(' ', cut));
    }

    if (!text.empty())
        Send(from, to, CHAT_MSG_WHISPER, text);
}

void WarnRaid(Player* bot, RaidPrePullState const& state, std::string const& text)
{
    Player* tank = state.tank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.tank);
    Player* speaker = tank && GET_PLAYERBOT_AI(tank) ? tank : bot;
    ForEachMember(bot, [&](Player* member)
                  {
                      if (SharesInstance(member, bot) && (!GET_PLAYERBOT_AI(member) || IsSelfBot(member)))
                          Send(speaker, member, CHAT_MSG_RAID_WARNING, text);
                  });
}

void SayNumber(Player* bot, RaidPrePullState& state, uint32 number)
{
    state.said = number;
    WarnRaid(bot, state,
             number ? Text("raid_prepull_count", "Pull in %seconds", {{"%seconds", std::to_string(number)}})
                    : Text("raid_prepull_now", "Pull now"));
}

void StopLongCast(Player* bot, ObjectGuid guid, RaidPrePullBot& record)
{
    uint32 const spellId = std::exchange(record.longCast, 0);
    Player* caster = spellId ? ObjectAccessor::GetPlayer(*bot, guid) : nullptr;
    Spell* spell = caster ? caster->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!spell || spell->GetSpellInfo()->Id != spellId || spell->getState() != SPELL_STATE_PREPARING)
        return;

    caster->InterruptSpell(CURRENT_GENERIC_SPELL);
}

void StopRun(Player* tank)
{
    PlayerbotAI* tankAI = GET_PLAYERBOT_AI(tank);
    if (!tankAI || IsSelfBot(tank) || !tank->IsAlive() || tank->IsInCombat())
        return;

    if (tank->GetVictim())
        tankAI->DoSpecificAction("drop target", Event(), true);

    tankAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().clear();
    tank->GetMotionMaster()->Clear(false);
    tank->StopMoving();
}

void StandDown(Player* bot, RaidPrePullState& state)
{
    for (auto& [guid, record] : state.bots)
        StopLongCast(bot, guid, record);

    for (auto const& [guid, record] : state.bots)
        if (Player* member = ObjectAccessor::GetPlayer(*bot, guid); member && PlayerbotAI::IsTank(member))
            StopRun(member);
}

void EndRest(Player* bot, RaidPrePullState& state)
{
    state.restEnded = true;
    ForEachMember(bot, [&](Player* member)
                  {
                      PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
                      if (!memberAI || IsSelfBot(member) || !SharesInstance(member, bot) ||
                          !member->IsAlive() || !member->IsSitState())
                          return;

                      member->SetStandState(UNIT_STAND_STATE_STAND);
                      memberAI->ResetActionDuration();
                  });
}

void Reset(RaidPrePullState& state)
{
    bool const memoValid = state.memoValid;
    uint32 const memoMs = state.memoMs;
    state = RaidPrePullState();
    state.memoValid = memoValid;
    state.memoMs = memoMs;
}

void Begin(RaidPrePullState& state, uint32 arrival, bool scripted, uint32 zeroMs)
{
    Reset(state);
    state.phase = RaidPrePullPhase::Counting;
    state.arrival = arrival;
    state.scripted = scripted;
    state.zeroMs = zeroMs;
}

uint32 ZeroInMs(RaidPrePullConfig const& config, Player* player, uint32 atLeastMs, uint32 otherwiseMs)
{
    return (config.zeroInMs ? config.zeroInMs(player, atLeastMs) : std::nullopt).value_or(otherwiseMs);
}

void Engage(RaidPrePullState& state, uint32 now)
{
    state.phase = RaidPrePullPhase::Engaged;
    state.engagedMs = now;
}

void Advance(PlayerbotAI* botAI, RaidPrePullConfig const& config, RaidPrePullState& state, uint32 now)
{
    Player* bot = botAI->GetBot();
    RaidPrePullArrival const arrival = config.arrival(botAI);
    switch (state.phase)
    {
        case RaidPrePullPhase::Idle:
        {
            int32 const until = arrival.id && arrival.scriptZeroMs ? UntilZeroMs(now, *arrival.scriptZeroMs) : 0;
            if (until > 0 && until <= static_cast<int32>(MAX_SECONDS * IN_MILLISECONDS))
                Begin(state, arrival.id, true, *arrival.scriptZeroMs);
            return;
        }
        case RaidPrePullPhase::Counting:
        {
            int32 const until = UntilZeroMs(now, state.zeroMs);
            if (arrival.id != state.arrival)
            {
                Engage(state, now);
                return;
            }

            if (until < -EXPIRE_AFTER_ZERO_MS)
            {
                StandDown(bot, state);
                Reset(state);
                return;
            }

            if (!state.scripted && until > ZERO_SETTLED_MS)
                state.zeroMs = now + ZeroInMs(config, bot, until - REST_ENDS_MS, until);

            if (!state.restEnded && until <= REST_ENDS_MS)
                EndRest(bot, state);

            for (auto& [guid, record] : state.bots)
                if (record.longCast && StopDue(now, record.launchMs))
                    StopLongCast(bot, guid, record);

            if (state.scripted)
                return;

            Player* tank = state.tank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.tank);
            if (tank && !tank->IsAlive())
            {
                StandDown(bot, state);
                WarnRaid(bot, state, Text("raid_prepull_tank_dead", "Pull cancelled, the tank is dead"));
                Reset(state);
                return;
            }

            if (std::optional<uint32> const number = DueNumber(until, state.said))
                SayNumber(bot, state, *number);
            return;
        }
        case RaidPrePullPhase::Engaged:
            if (getMSTimeDiff(state.engagedMs, now) > ENGAGED_PHASE_MS)
                Reset(state);
            return;
    }
}

bool IsLowOnHealth(Player* bot) { return bot->GetHealthPct() < READY_HEALTH_PCT; }

bool IsLowOnMana(Player* bot)
{
    return bot->getPowerType() == POWER_MANA && bot->GetPowerPct(POWER_MANA) < READY_MANA_PCT;
}

std::string NotReadyReason(RaidPrePullConfig const& config, uint32 arrival, Player* leader, Player* member)
{
    if (!SharesInstance(member, leader))
        return Text("raid_prepull_not_here", "not here");

    if (!member->IsAlive())
        return Text("raid_prepull_dead", "dead");

    if (!config.job(GET_PLAYERBOT_AI(member), arrival, leader->GetTarget()).ready)
        return Text("raid_prepull_not_in_place", "not in place");

    if (IsLowOnHealth(member))
        return Text("raid_prepull_health", "%percent% health",
                    {{"%percent", std::to_string(static_cast<uint32>(member->GetHealthPct()))}});

    if (IsLowOnMana(member))
        return Text("raid_prepull_mana", "%percent% mana",
                    {{"%percent", std::to_string(static_cast<uint32>(member->GetPowerPct(POWER_MANA)))}});

    return {};
}

std::string NotReadyList(RaidPrePullConfig const& config, uint32 arrival, Player* leader)
{
    std::string list;
    ForEachMember(leader, [&](Player* member)
                  {
                      if (!GET_PLAYERBOT_AI(member) || IsSelfBot(member))
                          return;

                      std::string const reason = NotReadyReason(config, arrival, leader, member);
                      if (reason.empty())
                          return;

                      list += list.empty() ? "" : ", ";
                      list += member->GetName() + " (" + reason + ")";
                  });
    return list;
}
}  // namespace

bool IsRaidPrePullOn(uint32 instanceId)
{
    return sPlayerbotAIConfig.RaidPrePull && instanceId;
}

void RegisterRaidPrePull(RaidPrePullConfig const& config) { raidConfigs.insert_or_assign(config.mapId, config); }

RaidPrePullConfig const* RaidPrePullConfigFor(uint32 mapId)
{
    if (auto const own = raidConfigs.find(mapId); own != raidConfigs.end())
        return &own->second;

    MapEntry const* map = sMapStore.LookupEntry(mapId);
    return map && map->IsRaid() ? &RAID_WAITING_PRE_PULL : nullptr;
}

RaidPrePullState* TickRaidPrePull(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    uint32 const instanceId = bot->GetInstanceId();
    if (!IsRaidPrePullOn(instanceId) || !bot->IsInWorld())
        return nullptr;

    RaidPrePullConfig const* config = RaidPrePullConfigFor(bot->GetMapId());
    if (!config)
        return nullptr;

    RaidPrePullState& state = states.For(instanceId);
    uint32 const now = getMSTime();
    if (!state.memoValid || state.memoMs != now)
    {
        state.memoValid = true;
        state.memoMs = now;
        Advance(botAI, *config, state, now);
    }

    if (state.phase == RaidPrePullPhase::Counting)
    {
        RaidPrePullBot& record = state.bots[bot->GetGUID()];
        record.job = config->job(botAI, state.arrival, state.selected);
        if (state.tank.IsEmpty())
            state.tank = record.job.tank;

        if (record.running && !record.job.ready)
        {
            record.running = false;
            StopRun(bot);
        }
    }

    return &state;
}

RaidPrePullState* FindRaidPrePull(Player* bot)
{
    uint32 const instanceId = bot ? bot->GetInstanceId() : 0;
    return IsRaidPrePullOn(instanceId) && RaidPrePullConfigFor(bot->GetMapId()) ? states.Find(instanceId) : nullptr;
}

std::optional<RaidPrePullClock> GetRaidPrePullClock(Player* bot)
{
    RaidPrePullState const* state = FindRaidPrePull(bot);
    if (!state || state->phase != RaidPrePullPhase::Counting)
        return std::nullopt;

    return RaidPrePullClock{UntilZeroMs(getMSTime(), state->zeroMs), state->selected};
}

bool IsRaidPrePullRestDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->IsInCombat() || (!IsLowOnHealth(bot) && !IsLowOnMana(bot)))
        return false;

    RaidPrePullState const* state = FindRaidPrePull(bot);
    bool const refused =
        state && state->refusedMs && getMSTimeDiff(state->refusedMs, getMSTime()) < REST_AFTER_REFUSAL_MS;
    return refused || IsRaidWaitingHeld(botAI);
}

std::string RaidPrePullStart(Player* leader, uint32 seconds, bool force)
{
    RaidPrePullConfig const* config =
        leader && IsRaidPrePullOn(leader->GetInstanceId()) ? RaidPrePullConfigFor(leader->GetMapId()) : nullptr;
    Player* bot = config ? AnyBotWith(leader) : nullptr;
    if (!bot)
        return Text("raid_prepull_off", "There is no pull countdown here");

    OpenRaidWaitingForCount(leader);
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    RaidPrePullArrival const arrival = config->arrival(botAI);
    if (!arrival.id)
        return config == &RAID_WAITING_PRE_PULL
                   ? Text("raid_prepull_no_places",
                          "No boss is waiting for a pull. Clear the other enemies around him, select him and do a "
                          "ready check near him, so the bots take their places. Some bosses have no countdown")
                   : Text("raid_prepull_no_boss", "No boss is waiting for a pull");

    if (arrival.scriptStarts)
        return Text("raid_prepull_script", "This boss starts by himself, the bots get ready for him without a count");

    std::string const missing =
        config->missing ? config->missing(botAI, arrival.id, leader->GetSelectedUnit()) : std::string();
    if (!missing.empty())
        return missing;

    if (std::optional<uint32> const stands = config->walksOff ? config->walksOff(leader, seconds) : std::nullopt)
        return Text("raid_prepull_walks_off",
                    "The boss would walk off before zero. Start the count right after he stops near the raid, he "
                    "stands there for %seconds seconds",
                    {{"%seconds", std::to_string(*stands)}});

    if (!force)
    {
        std::string const notReady = NotReadyList(*config, arrival.id, leader);
        if (!notReady.empty())
        {
            states.For(leader->GetInstanceId()).refusedMs = getMSTime();
            return Text("raid_prepull_not_ready", "Not ready: %bots. Say 'pull %seconds force' to pull anyway",
                        {{"%bots", notReady}, {"%seconds", std::to_string(seconds)}});
        }
    }

    RaidPrePullState& state = states.For(leader->GetInstanceId());
    if (state.phase == RaidPrePullPhase::Counting)
        StandDown(bot, state);

    uint32 const askedMs = seconds * IN_MILLISECONDS;
    uint32 const zeroInMs = ZeroInMs(*config, leader, askedMs, askedMs);
    Begin(state, arrival.id, false, getMSTime() + zeroInMs);
    state.selected = leader->GetTarget();
    state.tank = config->job(botAI, arrival.id, state.selected).tank;
    SayNumber(bot, state, zeroInMs / IN_MILLISECONDS);
    return {};
}

std::string RaidPrePullCancel(Player* leader)
{
    RaidPrePullState* state = FindRaidPrePull(leader);
    if (!state || state->phase != RaidPrePullPhase::Counting || state->scripted)
        return CloseRaidWaiting(leader) ? Text("raid_prepull_places_left", "The bots leave their places")
                                        : Text("raid_prepull_none", "No countdown is running");

    if (Player* bot = AnyBotWith(leader))
    {
        StandDown(bot, *state);
        WarnRaid(bot, *state, Text("raid_prepull_cancelled", "Pull cancelled"));
    }

    Reset(*state);
    return {};
}

bool HandleRaidPrePullChat(Player* sender, Group* group, std::string const& text)
{
    if (!sender || !group || !sender->GetMap()->IsRaid() || !IsRaidPrePullOn(sender->GetInstanceId()))
        return false;

    std::string const& prefix = sPlayerbotAIConfig.CommandPrefix;
    if (text.compare(0, prefix.size(), prefix) != 0)
        return false;

    Command const command = ParseCommand(std::string_view(text).substr(prefix.size()));
    if (command.kind == CommandKind::None)
        return false;

    if (!group->IsLeader(sender->GetGUID()) && !group->IsAssistant(sender->GetGUID()))
        return true;

    std::string answer;
    switch (command.kind)
    {
        case CommandKind::Start:
            answer = RaidPrePullStart(sender, command.seconds, command.force);
            break;
        case CommandKind::Cancel:
            answer = RaidPrePullCancel(sender);
            break;
        default:
            answer = Text("raid_prepull_usage",
                          "Say 'pull 10' to count down from 10 (3 to 30), 'pull 10 force' to pull with bots that "
                          "aren't ready, 'pull 0' to cancel");
            break;
    }

    if (Player* bot = answer.empty() ? nullptr : AnyBotWith(sender))
        Whisper(bot, sender, answer);

    return true;
}
