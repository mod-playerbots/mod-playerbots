/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PetitionSignAction.h"

#include "ArenaTeam.h"
#include "Battleground.h"
#include "Event.h"
#include "GuildValues.h"
#include "Playerbots.h"
#include "Timer.h"

namespace
{
constexpr uint32 PETITION_SNAPSHOT_RETRY_DELAY_MS = 150;
constexpr uint32 PETITION_SNAPSHOT_RETRY_WINDOW_MS = 1000;
constexpr uint8 PETITION_SNAPSHOT_MAX_RETRIES = 3;
}  // namespace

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
        bool const isRetry = event.GetSource() == "petition offer retry";
        auto itr = _deferredOffers.find(petitionGuid);
        if (isRetry)
        {
            if (itr == _deferredOffers.end())
                return false;

            if (GetMSTimeDiffToNow(itr->second.since) >= PETITION_SNAPSHOT_RETRY_WINDOW_MS)
            {
                _deferredOffers.erase(itr);
                return false;
            }
        }
        else
        {
            uint32 const now = getMSTime();
            if (itr == _deferredOffers.end() ||
                GetMSTimeDiffToNow(itr->second.since) >= PETITION_SNAPSHOT_RETRY_WINDOW_MS)
            {
                itr = _deferredOffers.insert_or_assign(petitionGuid, DeferredOffer{now, 0}).first;
            }
        }

        if (itr->second.attempts >= PETITION_SNAPSHOT_MAX_RETRIES)
        {
            _deferredOffers.erase(itr);
            return false;
        }

        ++itr->second.attempts;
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
                        ai->DoSpecificAction("petition sign", Event("petition offer retry", retryPacket), true);
                    }
                }
            },
            PETITION_SNAPSHOT_RETRY_DELAY_MS);
        return true;
    }
    _deferredOffers.erase(petitionGuid);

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
