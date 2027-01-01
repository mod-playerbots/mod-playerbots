/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualOfSoulsActions.h"
#include "GameObject.h"
#include "MotionMaster.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RitualOfSoulsValues.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <mutex>
#include <vector>

namespace
{
    constexpr uint32 RITUAL_SLOT_RESERVATION_MS = 10000;
    constexpr uint32 RITUAL_TRIGGER_INTERVAL_MS = 2000;
    // GetInteractionDistance() is too far for a soulwell, its healthstone spell only reaches 5 yards
    constexpr float SOULWELL_USE_RANGE = 5.0f;

    // One slot per helper, so a whole raid doesn't run at one portal. A slot runs out if
    // its bot never reaches the portal.
    struct RitualSlot
    {
        ObjectGuid warlock;  // not the portal, its GUID repeats in other copies of the map
        ObjectGuid bot;
        uint32 reservedMs;
    };

    std::vector<RitualSlot> ritualReservations;
    std::mutex ritualReservationsMutex;

    bool TryReserveRitualSlot(ObjectGuid warlockGuid, ObjectGuid botGuid, uint32 reqHelpers)
    {
        std::lock_guard<std::mutex> lock(ritualReservationsMutex);
        uint32 const now = getMSTime();
        std::erase_if(ritualReservations, [now](RitualSlot const& slot)
                      { return getMSTimeDiff(slot.reservedMs, now) >= RITUAL_SLOT_RESERVATION_MS; });

        uint32 active = 0;
        for (RitualSlot const& slot : ritualReservations)
        {
            if (slot.warlock != warlockGuid)
                continue;
            if (slot.bot == botGuid)
                return true;
            ++active;
        }

        if (active >= reqHelpers)
            return false;

        ritualReservations.push_back({warlockGuid, botGuid, now});
        return true;
    }

    float UseDistance(GameObject* go) { return fmaxf(go->GetInteractionDistance() - 1.0f, 0.0f); }

    // The same check as HandleGameObjectUseOpcode. IsAtInteractDistance reaches farther than the core permits.
    bool InUseRange(Player* bot, GameObject* go) { return go->IsWithinDistInMap(bot, go->GetInteractionDistance()); }

    float WalkHoldMs(Player* bot, GameObject* go)
    {
        float const leg = std::min(bot->GetDistance(go), sPlayerbotAIConfig.SpellDistance);
        return leg / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS + RITUAL_TRIGGER_INTERVAL_MS;
    }

    bool UseGameObject(Player* bot, GameObject* go)
    {
        bot->GetMotionMaster()->Clear();
        if (bot->isMoving())
            bot->StopMoving();

        WorldPacket data(CMSG_GAMEOBJ_USE);
        data << go->GetGUID();
        bot->GetSession()->HandleGameObjectUseOpcode(data);
        return true;
    }
}  // namespace

bool JoinRitualOfSoulsAction::Execute(Event /*event*/)
{
    GameObject* portal = botAI->GetGameObject(AI_VALUE(ObjectGuid, "ritual of souls portal"));
    if (!portal)
        return false;

    uint32 reqParticipants = 0;
    if (GameObjectTemplate const* info = portal->GetGOInfo())
        reqParticipants = info->summoningRitual.reqParticipants;

    // reqParticipants counts the channelling caster too
    uint32 reqHelpers = reqParticipants > 1 ? reqParticipants - 1 : 1;
    if (!TryReserveRitualSlot(portal->GetOwnerGUID(), bot->GetGUID(), reqHelpers))
        return false;

    if (!InUseRange(bot, portal))
    {
        if (!MoveTo(portal, UseDistance(portal)))
            return false;

        SetNextMovementDelay(WalkHoldMs(bot, portal), MovementPriority::MOVEMENT_NORMAL);
        return true;
    }

    SpellInfo const* ritual = sSpellMgr->GetSpellInfo(portal->GetSpellId());
    if (ritual && ritual->CheckShapeshift(bot->GetShapeshiftForm()) != SPELL_CAST_OK)
        botAI->RemoveShapeshift();

    return UseGameObject(bot, portal);
}

bool UseSoulwellAction::isUseful()
{
    GameObject* soulwell = botAI->GetGameObject(AI_VALUE(ObjectGuid, "ritual of souls soulwell"));
    if (!soulwell ||
        (soulwell->GetGUID() == _refusedSoulwell && soulwell->GetInstanceId() == _refusedSoulwellInstance))
        return false;

    Player* master = botAI->GetMaster();
    if (master && !master->IsWithinDistInMap(soulwell, RITUAL_OF_SOULS_GO_RANGE))
        return false;

    return AI_VALUE2(std::vector<Item*>, "inventory items", "healthstone").empty() &&
           AI_VALUE(uint8, "bag space") < 100;
}

bool UseSoulwellAction::Execute(Event /*event*/)
{
    GameObject* soulwell = botAI->GetGameObject(AI_VALUE(ObjectGuid, "ritual of souls soulwell"));
    if (!soulwell)
        return false;

    if (!soulwell->IsWithinDistInMap(bot, SOULWELL_USE_RANGE))
    {
        if (!MoveTo(soulwell, SOULWELL_USE_RANGE - 1.0f))
            return false;

        SetNextMovementDelay(WalkHoldMs(bot, soulwell), MovementPriority::MOVEMENT_NORMAL);
        return true;
    }

    ObjectGuid const soulwellGuid = soulwell->GetGUID();
    uint32 const instanceId = soulwell->GetInstanceId();
    UseGameObject(bot, soulwell);

    // A soulwell gives its stone at once. If the bot got none, do not try this soulwell again.
    if (AI_VALUE2(std::vector<Item*>, "inventory items", "healthstone").empty())
    {
        _refusedSoulwell = soulwellGuid;
        _refusedSoulwellInstance = instanceId;
    }

    return true;
}
