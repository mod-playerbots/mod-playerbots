/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LockpickAction.h"

#include <list>
#include <map>
#include <mutex>
#include <string>
#include <tuple>

#include "CellImpl.h"
#include "DBCStores.h"
#include "Event.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "LockpickTargetValue.h"
#include "NearestGameObjects.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "ServerFacade.h"

static constexpr uint32 SPELL_PICK_LOCK = 1804;
static constexpr time_t LOCKPICK_SECONDS = 60;

namespace
{
// One rogue per object.
using ClaimKey = std::tuple<uint32, uint32, ObjectGuid>;

std::mutex claimsLock;
std::map<ClaimKey, std::pair<ObjectGuid, time_t>> claims;

ClaimKey MakeKey(Player* bot, ObjectGuid object) { return {bot->GetMapId(), bot->GetInstanceId(), object}; }

bool IsClaimedByOther(Player* bot, ObjectGuid object)
{
    std::lock_guard<std::mutex> guard(claimsLock);
    auto const claim = claims.find(MakeKey(bot, object));
    return claim != claims.end() && claim->second.first != bot->GetGUID() && claim->second.second >= time(nullptr);
}

bool Claim(Player* bot, ObjectGuid object, time_t until)
{
    std::lock_guard<std::mutex> guard(claimsLock);
    time_t const now = time(nullptr);
    for (auto claim = claims.begin(); claim != claims.end();)
    {
        if (claim->second.second < now)
            claim = claims.erase(claim);
        else
            ++claim;
    }

    ClaimKey const key = MakeKey(bot, object);
    auto const claim = claims.find(key);
    if (claim != claims.end() && claim->second.first != bot->GetGUID())
        return false;

    claims[key] = {bot->GetGUID(), until};
    return true;
}

// The key comes from the target, because the bot may have changed map since it took the claim.
void Release(Player* bot, LockpickTarget const& target)
{
    std::lock_guard<std::mutex> guard(claimsLock);
    auto const claim = claims.find({target.MapId, target.InstanceId, target.Guid});
    if (claim != claims.end() && claim->second.first == bot->GetGUID())
        claims.erase(claim);
}
}  // namespace

bool IsClosedPickLock(GameObject const* go, Player* bot, uint32& requiredSkill)
{
    if (!go || !go->isSpawned() || go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_NOT_SELECTABLE))
        return false;

    // The quest state gates a conditional object. ActivateToQuest checks it, as in LootAction.
    if (go->HasFlag(GAMEOBJECT_FLAGS, GO_FLAG_INTERACT_COND) && !go->ActivateToQuest(bot))
        return false;

    switch (go->GetGoType())
    {
        case GAMEOBJECT_TYPE_DOOR:
            // Spell::CheckCast refuses to open a door that is not GO_STATE_READY.
            if (go->GetGoState() != GO_STATE_READY)
                return false;
            break;
        case GAMEOBJECT_TYPE_CHEST:
            if (go->getLootState() != GO_READY)
                return false;
            break;
        default:
            return false;
    }

    LockEntry const* lock = sLockStore.LookupEntry(go->GetGOInfo()->GetLockId());
    if (!lock)
        return false;

    // Spell::CanOpenLock uses the first skill slot of the spell's lock type.
    for (uint8 i = 0; i < MAX_LOCK_CASE; ++i)
    {
        if (lock->Type[i] == LOCK_KEY_SKILL && lock->Index[i] == LOCKTYPE_PICKLOCK)
        {
            requiredSkill = lock->Skill[i];
            return true;
        }
    }

    return false;
}

GameObject* FindLockpickTarget(PlayerbotAI* botAI, LockpickTarget const& target)
{
    Player* bot = botAI->GetBot();
    if (!target.Guid || time(nullptr) > target.Until || bot->GetMapId() != target.MapId ||
        bot->GetInstanceId() != target.InstanceId)
        return nullptr;

    if (botAI->GetState() != BOT_STATE_NON_COMBAT || !bot->IsAlive() || bot->IsInCombat())
        return nullptr;

    uint32 requiredSkill = 0;
    GameObject* go = botAI->GetGameObject(target.Guid);
    if (!IsClosedPickLock(go, bot, requiredSkill) || !bot->IsWithinDistInMap(go, LOCKPICK_DROP_RANGE))
        return nullptr;

    return go;
}

void DropLockpickTarget(Player* bot, LockpickTarget& target)
{
    if (target.Guid)
        Release(bot, target);

    target.Clear();
}

bool LockpickAction::Execute(Event /*event*/)
{
    // Only rogues out of combat answer, so "lockpick" in party chat is not answered by the whole group.
    if (!bot->HasSpell(SPELL_PICK_LOCK) || !bot->IsAlive() || bot->IsInCombat())
        return false;

    LockpickTarget& target = AI_VALUE(LockpickTarget&, "lockpick target");
    DropLockpickTarget(bot, target);

    // Not "nearest game objects": its range is SightDistance, which can be set below LOCKPICK_RANGE.
    std::list<GameObject*> objects;
    AnyGameObjectInObjectRangeCheck check(bot, LOCKPICK_RANGE);
    Acore::GameObjectListSearcher<AnyGameObjectInObjectRangeCheck> searcher(bot, objects, check);
    Cell::VisitObjects(bot, searcher, LOCKPICK_RANGE);

    GameObject* nearest = nullptr;
    uint32 requiredSkill = 0;
    bool claimedByOther = false;
    for (GameObject* go : objects)
    {
        uint32 skill = 0;
        if (!IsClosedPickLock(go, bot, skill))
            continue;

        if (IsClaimedByOther(bot, go->GetGUID()))
        {
            claimedByOther = true;
            continue;
        }

        if (!nearest || bot->GetDistance(go) < bot->GetDistance(nearest))
        {
            nearest = go;
            requiredSkill = skill;
        }
    }

    if (!nearest)
    {
        // Another rogue is already on its way to the only lock here.
        if (!claimedByOther)
            botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault("lockpick_nothing_to_pick",
                                                                                       "Nothing here I can pick.", {}));

        return false;
    }

    uint32 const skill = bot->GetSkillValue(SKILL_LOCKPICKING);
    if (skill < requiredSkill)
    {
        botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "lockpick_skill_too_low", "My Lockpicking is %skill, this needs %required.",
            {{"%skill", std::to_string(skill)}, {"%required", std::to_string(requiredSkill)}}));
        return false;
    }

    time_t const until = time(nullptr) + LOCKPICK_SECONDS;
    if (!Claim(bot, nearest->GetGUID(), until))
        return false;

    target.Guid = nearest->GetGUID();
    target.MapId = bot->GetMapId();
    target.InstanceId = bot->GetInstanceId();
    target.Until = until;
    return true;
}

bool PickLockTargetAction::Execute(Event /*event*/)
{
    LockpickTarget& target = AI_VALUE(LockpickTarget&, "lockpick target");
    GameObject* go = FindLockpickTarget(botAI, target);
    SpellInfo const* spellInfo = SpellMgr::instance()->GetSpellInfo(SPELL_PICK_LOCK);
    if (!go || !spellInfo)
    {
        DropLockpickTarget(bot, target);
        return false;
    }

    // The range Spell::CheckRange uses for a gameobject target.
    if (!go->IsAtInteractDistance(bot, spellInfo))
    {
        // MoveTo() also fails while the previous move is still under way, and during the hold of a mount cast.
        if (MoveTo(go, INTERACTION_DISTANCE / 2) || bot->isMoving() ||
            IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
            return true;

        DropLockpickTarget(bot, target);
        return false;
    }

    // A follow generator moves the bot again after StopMoving(), and a move cancels the cast.
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        bot->GetMotionMaster()->Clear();

    bot->StopMoving();

    if (bot->IsMounted())
        bot->RemoveAurasByType(SPELL_AURA_MOUNTED);

    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    ServerFacade::instance().SetFacingTo(bot, go);

    // As the client casts it, with the object as GO target, so the core checks skill, range and state.
    // PlayerbotAI::CastSpell takes its GO target from "loot target", which never holds a door.
    Spell* spell = new Spell(bot, spellInfo, TRIGGERED_NONE);
    SpellCastTargets targets;
    targets.SetGOTarget(go);
    SpellCastResult const result = spell->prepare(&targets);
    if (result == SPELL_CAST_OK)
        return true;

    // Stay at the object and try again next tick. Try again is the skill roll of Spell::CheckCast on a lock
    // near the bot's skill. A player casts again, and the 60 s limit stops the retries.
    if (result == SPELL_FAILED_TRY_AGAIN || result == SPELL_FAILED_MOVING || result == SPELL_FAILED_NOT_READY ||
        result == SPELL_FAILED_SPELL_IN_PROGRESS)
        return true;

    DropLockpickTarget(bot, target);
    return false;
}
