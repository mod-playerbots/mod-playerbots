/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LockpickAction.h"
#include "CellImpl.h"
#include "DBCStores.h"
#include "Event.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "LockpickTargetValue.h"
#include "LootObjectStack.h"
#include "NearestGameObjects.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include <algorithm>
#include <list>
#include <string>
#include <vector>

namespace
{
constexpr uint32 SPELL_PICK_LOCK = 1804;
constexpr time_t LOCKPICK_SECONDS = 60;
constexpr float LOCKPICK_RANGE = 30.0f;
// The bot gives up farther away than this, for example after a summon.
constexpr float LOCKPICK_DROP_RANGE = 35.0f;

// A spawned, closed door or unopened chest with a Pick Lock slot in its lock, and the skill that slot needs.
bool IsClosedPickLock(GameObject const* go, Player* bot, uint32& requiredSkill)
{
    if (!go->isSpawned() || go->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        return false;

    // The client refuses to use hostile game objects.
    if (go->IsHostileTo(bot))
        return false;

    // The quest state gates a conditional object. ActivateToQuest checks it, as in LootAction.
    if (go->HasGameObjectFlag(GO_FLAG_INTERACT_COND) && !go->ActivateToQuest(bot))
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

// Bots leave a quest chest to the real players when quests are synced, as in LootObject::Refresh.
bool IsQuestObjectOf(GameObject const* go, Player* bot, std::vector<Player*> const& questLootReceivers)
{
    if (questLootReceivers.empty())
        return false;

    return go->ActivateToQuest(bot) || std::any_of(questLootReceivers.begin(), questLootReceivers.end(),
                                                   [go](Player* receiver) { return go->ActivateToQuest(receiver); });
}
}  // namespace

bool LockpickAction::Execute(Event event)
{
    // Only rogues out of combat answer, so "lockpick" in party chat is not answered by the whole group.
    if (!bot->HasSpell(SPELL_PICK_LOCK) || !bot->IsAlive() || bot->IsInCombat())
        return false;

    LockpickTarget& target = AI_VALUE(LockpickTarget&, "lockpick target");
    target.Clear();

    // The player stands at the lock that they want open.
    WorldObject* origin = event.getOwner();
    if (!origin || !origin->IsInMap(bot))
        origin = bot;

    // Not "nearest game objects": its range is SightDistance, which can be set below LOCKPICK_RANGE.
    std::list<GameObject*> objects;
    AnyGameObjectInObjectRangeCheck check(bot, LOCKPICK_RANGE);
    Acore::GameObjectListSearcher<AnyGameObjectInObjectRangeCheck> searcher(bot, objects, check);
    Cell::VisitObjects(bot, searcher, LOCKPICK_RANGE);

    std::vector<Player*> const questLootReceivers = LootObject::GetQuestLootReceivers(bot);
    GameObject* nearest = nullptr;
    uint32 requiredSkill = 0;
    for (GameObject* go : objects)
    {
        uint32 skill = 0;
        if (sPlayerbotAIConfig.DisallowedGameObjects.contains(go->GetEntry()) || !IsClosedPickLock(go, bot, skill) ||
            IsQuestObjectOf(go, bot, questLootReceivers))
            continue;

        if (!nearest || origin->GetExactDist(go) < origin->GetExactDist(nearest))
        {
            nearest = go;
            requiredSkill = skill;
        }
    }

    if (!nearest)
    {
        botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault("lockpick_nothing_to_pick",
                                                                                   "Nothing here I can pick.", {}));
        return false;
    }

    uint32 const skill = bot->GetSkillValue(SKILL_LOCKPICKING);
    if (skill < requiredSkill)
    {
        botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "lockpick_skill_too_low", "My Lockpicking is %skill, %object needs %required.",
            {{"%skill", std::to_string(skill)},
             {"%object", chat->FormatGameobject(nearest)},
             {"%required", std::to_string(requiredSkill)}}));
        return false;
    }

    target.Guid = nearest->GetGUID();
    target.MapId = bot->GetMapId();
    target.InstanceId = bot->GetInstanceId();
    target.Until = time(nullptr) + LOCKPICK_SECONDS;
    return true;
}

bool PickLockTargetAction::Execute(Event /*event*/)
{
    LockpickTarget& target = AI_VALUE(LockpickTarget&, "lockpick target");
    if (!target.Guid || bot->IsInCombat())
        return false;

    if (bot->GetMapId() != target.MapId || bot->GetInstanceId() != target.InstanceId)
        return GiveUp(target);

    // The lock is open, by this bot or by another player, or the object is gone.
    GameObject* go = botAI->GetGameObject(target.Guid);
    uint32 requiredSkill = 0;
    if (!go || !IsClosedPickLock(go, bot, requiredSkill))
    {
        target.Clear();
        return false;
    }

    SpellInfo const* spellInfo = SpellMgr::instance()->GetSpellInfo(SPELL_PICK_LOCK);
    if (!spellInfo || time(nullptr) > target.Until || !bot->IsWithinDistInMap(go, LOCKPICK_DROP_RANGE))
        return GiveUp(target);

    // The range Spell::CheckRange uses for a gameobject target.
    if (!go->IsAtInteractDistance(bot, spellInfo))
    {
        // MoveTo() also fails while the previous move is still under way, and during the hold of a mount cast.
        if (MoveTo(go, INTERACTION_DISTANCE / 2) || bot->isMoving() ||
            IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
            return true;

        return GiveUp(target);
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

    return GiveUp(target);
}

bool PickLockTargetAction::GiveUp(LockpickTarget& target)
{
    target.Clear();
    // Only a command sets a lockpick target, so this answers it.
    PlayerbotAI::ReplyScope const reply(botAI, GetMaster() && GetMaster() != bot);
    botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault("lockpick_failed",
                                                                               "I could not pick the lock.", {}));
    return false;
}
