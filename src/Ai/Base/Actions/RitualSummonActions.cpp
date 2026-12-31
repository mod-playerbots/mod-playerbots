/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualSummonActions.h"

#include <algorithm>
#include <array>
#include <map>
#include <mutex>

#include "Event.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RitualStateValue.h"
#include "SpellHistory.h"

#include <mutex>
#include <unordered_map>

namespace
{
constexpr uint32 SPELL_RITUAL_OF_SUMMONING = 698;
constexpr uint32 SPELL_MEETING_STONE_SUMMON = 23598;
constexpr uint32 ITEM_SOUL_SHARD = 6265;
// Only portals that summon a player. A Ritual of Doom portal can kill one of its participants.
constexpr std::array<uint32, 3> SUMMON_PORTALS = {36727, 179944, 194108};
constexpr float RITUAL_PORTAL_RANGE = 30.0f;
constexpr time_t STONE_WALK_SECONDS = 60;
// The portal spell of a meeting stone has a cast time of 5 seconds before the channel starts.
constexpr time_t CHANNEL_START_SECONDS = 8;
constexpr time_t CLAIM_SECONDS = 10;
constexpr time_t REPLY_SECONDS = 5;

// A key that one bot holds for a short time. Bots on different maps update in parallel.
class Claims
{
public:
    bool IsHeldByOther(ObjectGuid key, ObjectGuid holder)
    {
        std::lock_guard<std::mutex> guard(_lock);
        auto const claim = _claims.find(key);
        return claim != _claims.end() && claim->second.first != holder && claim->second.second > time(nullptr);
    }

    bool Claim(ObjectGuid key, ObjectGuid holder, time_t seconds)
    {
        std::lock_guard<std::mutex> guard(_lock);
        auto const claim = _claims.find(key);
        time_t const now = time(nullptr);
        if (claim != _claims.end() && claim->second.first != holder && claim->second.second > now)
            return false;

        _claims[key] = {holder, now + seconds};
        return true;
    }

    void Release(ObjectGuid key, ObjectGuid holder)
    {
        std::lock_guard<std::mutex> guard(_lock);
        auto const claim = _claims.find(key);
        if (claim != _claims.end() && claim->second.first == holder)
            _claims.erase(claim);
    }

private:
    std::mutex _lock;
    std::map<ObjectGuid, std::pair<ObjectGuid, time_t>> _claims;
};

// One summoner for each target, so that a "ritual" in party chat starts one ritual only.
Claims targetClaims;
// One answer for each sender when the named target is wrong.
Claims replyClaims;

// The search includes the summoning stone that a filled Ritual of Summoning portal leaves.
GameObject* FindMeetingStone(PlayerbotAI* botAI, ObjectGuid owner = ObjectGuid::Empty)
{
    Player* bot = botAI->GetBot();
    GameObject* nearest = nullptr;
    for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest game objects")->Get())
    {
        GameObject* go = botAI->GetGameObject(guid);
        if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_MEETINGSTONE)
            continue;

        if (owner && go->GetOwnerGUID() != owner)
            continue;

        if (!nearest || bot->GetDistance(go) < bot->GetDistance(nearest))
            nearest = go;
    }

    return nearest;
}

// A cast or a game object channel needs a bot that stands still.
void StopForCast(Player* bot)
{
    if (bot->IsMounted())
        bot->RemoveAurasByType(SPELL_AURA_MOUNTED);

    // A follow generator moves the bot again after StopMoving(), and a move cancels the cast.
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        bot->GetMotionMaster()->Clear();

    bot->StopMoving();
    // CastSpell() only makes a seated bot stand up and returns false.
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
}
}  // namespace

namespace
{
// Portals that a player ended a walk to, with "follow" for example. Suppressed until the portal
// disappears, so the stopped bot does not turn around and walk to the very same one.
std::mutex s_suppressedPortalsMutex;
std::unordered_map<ObjectGuid, ObjectGuid> s_suppressedPortals;  // bot -> portal
}  // namespace

void AbandonRitual(PlayerbotAI* botAI)
{
    RitualState& state = botAI->GetAiObjectContext()->GetValue<RitualState&>("ritual state")->Get();
    // "follow" does not stop a channel, and the bot stays at the portal.
    if (state.ChannelSpell)
        botAI->GetBot()->CastStop();
    // A walk to a stone or a portal outranks follow, so end it.
    if (state.Stone || !state.Portal.IsEmpty())
    {
        botAI->GetBot()->StopMoving();
        botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get().clear();
    }

    if (!state.Portal.IsEmpty())
    {
        std::lock_guard<std::mutex> const guard(s_suppressedPortalsMutex);
        s_suppressedPortals[botAI->GetBot()->GetGUID()] = state.Portal;
    }

    targetClaims.Release(state.Target, botAI->GetBot()->GetGUID());
    state.Clear();
}

GameObject* FindRitualPortalToJoin(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    // Bots help only when they work for a player with a client, not in their own groups.
    Player* master = botAI->GetMaster();
    if (!bot->GetGroup() || !master || (!IsRealPlayer(master) && !IsSelfBot(master)))
        return nullptr;

    ObjectGuid suppressed;
    {
        std::lock_guard<std::mutex> const guard(s_suppressedPortalsMutex);
        auto const entry = s_suppressedPortals.find(bot->GetGUID());
        if (entry != s_suppressedPortals.end())
        {
            if (ObjectAccessor::GetGameObject(*bot, entry->second))
                suppressed = entry->second;
            else
                s_suppressedPortals.erase(entry);  // the portal went away, so the stop did its job
        }
    }

    for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest game objects")->Get())
    {
        if (guid == suppressed)
            continue;

        GameObject* go = botAI->GetGameObject(guid);
        if (!go || !go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_SUMMONING_RITUAL ||
            std::find(SUMMON_PORTALS.begin(), SUMMON_PORTALS.end(), go->GetEntry()) == SUMMON_PORTALS.end() ||
            !bot->IsWithinDistInMap(go, RITUAL_PORTAL_RANGE))
            continue;

        if (go->GetUniqueUseCount() >= go->GetGOInfo()->summoningRitual.reqParticipants)
            continue;

        // The core rejects the click when no group member channels the portal.
        Unit* owner = go->GetOwner();
        Player* ownerPlayer = owner ? owner->ToPlayer() : nullptr;
        if (!ownerPlayer || ownerPlayer == bot || !bot->IsInSameRaidWith(ownerPlayer) ||
            !ownerPlayer->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            continue;

        return go;
    }

    return nullptr;
}

bool RitualSummonAction::Execute(Event event)
{
    auto fail = [this](char const* key, char const* text, std::map<std::string, std::string> const& placeholders = {})
    {
        botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(key, text, placeholders));
        return false;
    };

    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    if (!requester)
        return false;

    GameObject* stone = FindMeetingStone(botAI);
    bool const warlock = bot->HasSpell(SPELL_RITUAL_OF_SUMMONING);
    // A bot that cannot lead a ritual stays quiet, so that only the others answer in party chat.
    if ((!stone && !warlock) || !bot->IsAlive() || bot->IsInFlight())
        return false;

    Player* target = requester;
    std::string name = event.getParam();
    if (!name.empty())
    {
        target = normalizePlayerName(name) ? ObjectAccessor::FindPlayerByName(name) : nullptr;
        if (!target)
        {
            if (!replyClaims.Claim(requester->GetGUID(), bot->GetGUID(), REPLY_SECONDS))
                return false;

            return fail("ritual_cannot_find", "I can't find %name", {{"%name", event.getParam()}});
        }
    }

    if (target == bot || targetClaims.IsHeldByOther(target->GetGUID(), bot->GetGUID()))
        return false;

    std::map<std::string, std::string> const named = {{"%name", target->GetName()}};
    bool const inGroup = bot->IsInSameRaidWith(target);
    // A bot has no client, so it cannot accept a summon.
    bool const canAccept = IsRealPlayer(target) || IsSelfBot(target);
    bool const isHere = target->GetMapId() == bot->GetMapId() && bot->IsWithinDistInMap(target, RITUAL_PORTAL_RANGE);
    if (!inGroup || !canAccept || isHere)
    {
        // All bots see the same fault, so one of them answers.
        if (!replyClaims.Claim(requester->GetGUID(), bot->GetGUID(), REPLY_SECONDS))
            return false;

        if (!inGroup)
            return fail("ritual_not_in_group", "%name is not in my group", named);

        if (!canAccept)
            return fail("ritual_target_is_bot", "%name is a bot and cannot accept a summon, use summon instead",
                        named);

        return fail("ritual_target_here", "%name is already here", named);
    }

    if (bot->IsInCombat())
        return fail("ritual_in_combat", "I am in combat");

    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    if (state.Stone || state.ChannelSpell)
        return fail("ritual_busy", "I am already in a ritual");

    time_t const now = time(nullptr);
    if (stone)
    {
        uint32 const minLevel = stone->GetGOInfo()->meetingstone.minLevel;
        if (bot->GetLevel() >= minLevel && target->GetLevel() >= minLevel)
        {
            if (!targetClaims.Claim(target->GetGUID(), bot->GetGUID(), STONE_WALK_SECONDS))
                return false;

            state.Clear();
            state.Target = target->GetGUID();
            state.Stone = stone->GetGUID();
            state.Until = now + STONE_WALK_SECONDS;
            botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "ritual_stone_summon", "Summoning %name at the meeting stone, one more of us has to click the portal",
                named));
            return true;
        }

        if (!warlock)
            return fail("ritual_stone_level", "The meeting stone needs level %level",
                        {{"%level", std::to_string(minLevel)}});
    }

    if (!bot->HasItemCount(ITEM_SOUL_SHARD, 1))
        return fail("ritual_no_soul_shard", "I need a Soul Shard");

    if (bot->GetSpellHistory()->HasCooldown(SPELL_RITUAL_OF_SUMMONING))
        return fail("ritual_cooldown", "Ritual of Summoning is on cooldown");

    if (!targetClaims.Claim(target->GetGUID(), bot->GetGUID(), CLAIM_SECONDS))
        return false;

    StopForCast(bot);

    if (!botAI->CastSpell(SPELL_RITUAL_OF_SUMMONING, bot))
    {
        targetClaims.Release(target->GetGUID(), bot->GetGUID());
        return fail("ritual_cast_failed", "I can't cast Ritual of Summoning here");
    }

    state.Clear();
    state.Target = target->GetGUID();
    state.ChannelSpell = SPELL_RITUAL_OF_SUMMONING;
    state.Since = now;
    botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "ritual_warlock_summon", "Summoning %name, two more of us have to click the portal", named));
    return true;
}

bool UseRitualStoneAction::Execute(Event /*event*/)
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    Player* target = ObjectAccessor::FindPlayer(state.Target);
    GameObject* stone = botAI->GetGameObject(state.Stone);
    if (!target || !stone || !bot->IsInSameRaidWith(target) || time(nullptr) > state.Until)
    {
        // Ends the walk first: its movement outranks follow while it lasts.
        AbandonRitual(botAI);
        botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "ritual_stone_failed", "I could not use the meeting stone", {}));
        return false;
    }

    if (!bot->IsWithinDistInMap(stone, stone->GetInteractionDistance()))
        // Above the priority of stay and follow. True while the bot walks, so that no lower action runs.
        return MoveTo(stone, INTERACTION_DISTANCE / 2, MovementPriority::MOVEMENT_COMBAT) || bot->isMoving();

    StopForCast(bot);
    // GameObject::Use() summons the player that the user has selected.
    bot->SetSelection(target->GetGUID());
    WorldPacket use(CMSG_GAMEOBJ_USE, 8);
    use << stone->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(use);

    state.Stone.Clear();
    state.ChannelSpell = SPELL_MEETING_STONE_SUMMON;
    state.Since = time(nullptr);
    return true;
}

bool UseRitualPortalAction::Execute(Event /*event*/)
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    GameObject* portal = botAI->GetGameObject(state.Portal);
    if (!portal)
    {
        // Not walking yet, or the cached portal went away: pick one and remember it for the walk.
        state.Portal.Clear();
        portal = FindRitualPortalToJoin(botAI);
        if (!portal)
            return false;

        state.Portal = portal->GetGUID();
    }

    if (!bot->IsWithinDistInMap(portal, portal->GetInteractionDistance()))
        return MoveTo(portal, INTERACTION_DISTANCE / 2, MovementPriority::MOVEMENT_COMBAT) || bot->isMoving();

    StopForCast(bot);
    WorldPacket use(CMSG_GAMEOBJ_USE, 8);
    use << portal->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(use);

    // GameObject::Use() keeps the bot in the ritual while it channels this spell.
    GameObjectTemplate const* info = portal->GetGOInfo();
    state.Clear();
    state.ChannelSpell = info->summoningRitual.animSpell ? info->summoningRitual.animSpell : portal->GetSpellId();
    state.Since = time(nullptr);
    return true;
}

bool HoldRitualChannelAction::Execute(Event /*event*/)
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    // A stone or a portal can start a different channel than the first spell, so take the first one seen.
    if (channel && time(nullptr) - state.Since <= CHANNEL_START_SECONDS)
    {
        state.ChannelSpell = channel->GetSpellInfo()->Id;
        state.ChannelSeen = true;
    }

    bool const channeling = channel && channel->GetSpellInfo()->Id == state.ChannelSpell;
    if (!channeling && time(nullptr) - state.Since > CHANNEL_START_SECONDS)
    {
        // A filled Ritual of Summoning portal leaves the caster a summoning stone, where the summon starts.
        GameObject* stone = state.ChannelSpell == SPELL_RITUAL_OF_SUMMONING && state.Target
                                ? FindMeetingStone(botAI, bot->GetGUID())
                                : nullptr;
        if (stone)
        {
            targetClaims.Claim(state.Target, bot->GetGUID(), STONE_WALK_SECONDS);
            state.ChannelSpell = 0;
            state.ChannelSeen = false;
            state.Stone = stone->GetGUID();
            state.Until = time(nullptr) + STONE_WALK_SECONDS;
            return true;
        }

        if (state.Target && !state.ChannelSeen)
            botAI->TellError(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "ritual_not_started", "The summon did not start", {}));

        targetClaims.Release(state.Target, bot->GetGUID());
        state.Clear();
        return false;
    }

    if (state.Target)
    {
        bot->SetSelection(state.Target);
        targetClaims.Claim(state.Target, bot->GetGUID(), CLAIM_SECONDS);
    }

    return true;
}
