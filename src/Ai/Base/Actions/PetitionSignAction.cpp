/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PetitionSignAction.h"
#include "ArenaTeam.h"
#include "Event.h"
#include "GuildValues.h"
#include "Playerbots.h"
#include "Timer.h"

namespace
{
constexpr uint32 PETITION_SNAPSHOT_RETRY_DELAY_MS = 150;
constexpr uint32 PETITION_SNAPSHOT_RETRY_WINDOW_MS = 1000;
constexpr uint8 PETITION_SNAPSHOT_MAX_RETRIES = 3;
}

bool PetitionSignAction::Execute(Event event)
{
    WorldPacket p(event.getPacket());
    p.rpos(0);
    ObjectGuid petitionGuid;
    ObjectGuid inviter;
    uint8 unk = 0;
    bool isArena = false;
    p >> petitionGuid >> inviter;

    uint8 type = 0;
    if (!PetitionSnapshot::Instance().GetPetitionType(petitionGuid, type))
    {
        if (_deferredPetition != petitionGuid ||
            GetMSTimeDiffToNow(_deferredSince) >= PETITION_SNAPSHOT_RETRY_WINDOW_MS)
        {
            _deferredPetition = petitionGuid;
            _deferredSince = getMSTime();
            _deferredAttempts = 0;
        }

        if (_deferredAttempts < PETITION_SNAPSHOT_MAX_RETRIES)
        {
            ++_deferredAttempts;
            WorldPacket packet(event.getPacket());
            ObjectGuid botGuid = bot->GetGUID();
            botAI->AddTimedEvent(
                [botGuid, packet]()
                {
                    if (Player* player = ObjectAccessor::FindPlayer(botGuid))
                    {
                        if (PlayerbotAI* ai = GET_PLAYERBOT_AI(player))
                        {
                            WorldPacket retryPacket = packet;
                            ai->DoSpecificAction("petition sign", Event("petition offer", retryPacket), true);
                        }
                    }
                },
                PETITION_SNAPSHOT_RETRY_DELAY_MS);
            return true;
        }

        _deferredPetition = ObjectGuid();
        return false;
    }
    _deferredPetition = ObjectGuid();

    bool accept = true;

    if (type != 9)
    {
        isArena = true;
        uint8 slot = ArenaTeam::GetSlotByType(ArenaType(type));
        if (bot->GetArenaTeamId(slot))
        {
            // player is already in an arena team
            botAI->TellError("Sorry, I am already in such team");
            accept = false;
        }
    }
    else
    {
        if (bot->GetGuildId())
        {
            botAI->TellError("Sorry, I am in a guild already");
            accept = false;
        }

        if (bot->GetGuildIdInvited())
        {
            botAI->TellError("Sorry, I am invited to a guild already");
            accept = false;
        }
    }

    Player* _inviter = ObjectAccessor::FindPlayer(inviter);
    if (!_inviter)
        return false;

    if (_inviter == bot)
        return false;

    if (!accept || !botAI->GetSecurity()->CheckLevelFor(PLAYERBOT_SECURITY_INVITE, false, _inviter, true))
    {
        // The petition handlers are not map-thread safe; the session queue runs
        // them on the world thread.
        WorldPacket data(MSG_PETITION_DECLINE);
        data << petitionGuid;
        bot->GetSession()->QueuePacket(new WorldPacket(data));
        LOG_INFO("playerbots", "Bot {} <{}> declines {} invite", bot->GetGUID().ToString().c_str(),
                 bot->GetName().c_str(), isArena ? "Arena" : "Guild");
        return false;
    }

    if (accept)
    {
        WorldPacket data(CMSG_PETITION_SIGN, 20);
        data << petitionGuid << unk;
        bot->GetSession()->QueuePacket(new WorldPacket(data));
        bot->Say("Thanks for the invite!", LANG_UNIVERSAL);
        LOG_INFO("playerbots", "Bot {} <{}> accepts {} invite", bot->GetGUID().ToString().c_str(),
                 bot->GetName().c_str(), isArena ? "Arena" : "Guild");
        return true;
    }

    return false;
}
