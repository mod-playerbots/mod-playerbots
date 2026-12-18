/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AcceptInvitationAction.h"

#include "Event.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotSecurity.h"
#include "PlayerbotTextMgr.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "Playerbots.h"
#include "WorldPacket.h"
#include "WorldSession.h"

namespace
{
class AcceptInvitationOperation final : public PlayerbotOperation
{
public:
    AcceptInvitationOperation(ObjectGuid botGuid, ObjectGuid leaderGuid, ObjectGuid groupGuid, Seconds sessionCreated,
                              ObjectGuid replyTo, std::string reply)
        : _botGuid(botGuid),
          _leaderGuid(leaderGuid),
          _groupGuid(groupGuid),
          _sessionCreated(sessionCreated),
          _replyTo(replyTo),
          _reply(std::move(reply))
    {
    }

    ObjectGuid GetBotGuid() const override { return _botGuid; }
    std::string GetName() const override { return "Accept group invitation"; }

    bool Execute() override
    {
        Player* bot = ObjectAccessor::FindPlayer(_botGuid);
        WorldSession* session = bot ? bot->GetSession() : nullptr;
        if (!session || session->GetPlayer() != bot || session->IsLoggingOut() ||
            session->GetCreateTime() != _sessionCreated)
            return false;

        Group* group = bot->GetGroupInvite();
        if (!group || group->GetLeaderGUID() != _leaderGuid || (_groupGuid && group->GetGUID() != _groupGuid))
            return false;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI || botAI->GetBot() != bot)
            return false;

        Player* leader = ObjectAccessor::FindPlayer(_leaderGuid);
        if (!leader || !leader->GetSession() || leader->GetSession()->IsLoggingOut())
            return false;

        // The first accept can create the group before another invite is delivered.
        if (group->IsCreated() ? !group->IsMember(_leaderGuid) : leader->GetGroupInvite() != group)
            return false;

        WorldPacket packet;
        if (!botAI->GetSecurity()->CheckLevelFor(PLAYERBOT_SECURITY_INVITE, false, leader))
        {
            session->HandleGroupDeclineOpcode(packet);
            return false;
        }

        if (bot->isAFK() && !IsSelfBot(bot))
            bot->ToggleAFK();

        packet << uint32(0);  // Roles mask.
        session->HandleGroupAcceptOpcode(packet);

        Group* joinedGroup = bot->GetGroup();
        if (!joinedGroup || joinedGroup != group || !joinedGroup->IsMember(_leaderGuid))
            return false;

        if (sRandomPlayerbotMgr.IsRandomBot(bot))
            botAI->SetMaster(leader);

        botAI->ResetStrategies();
        botAI->ChangeStrategy("+follow,-lfg,-bg", BOT_STATE_NON_COMBAT);
        botAI->Reset();

        botAI->TellMaster(PlayerbotTextMgr::instance().GetBotTextOrDefault("hello", "Hello", {}));

        if (sPlayerbotAIConfig.SummonWhenGroup && bot->GetDistance(leader) > sPlayerbotAIConfig.SightDistance)
            SummonAction(botAI).Teleport(leader, bot, true);

        if (!_reply.empty())
        {
            Player* recipient = _replyTo ? ObjectAccessor::FindPlayer(_replyTo) : nullptr;
            if ((!_replyTo || recipient) && botAI->GetMaster() == recipient)
                botAI->TellMasterNoFacing(_reply);
        }

        return true;
    }

private:
    ObjectGuid const _botGuid;
    ObjectGuid const _leaderGuid;
    ObjectGuid const _groupGuid;
    Seconds const _sessionCreated;
    ObjectGuid const _replyTo;
    std::string const _reply;
};

bool QueueAccept(Player* bot, Group* group, PlayerbotAI* botAI, std::string reply = {})
{
    WorldSession* session = bot->GetSession();
    if (!group || !session)
        return false;

    ObjectGuid leaderGuid = group->GetLeaderGUID();
    if (!leaderGuid || leaderGuid == bot->GetGUID())
        return false;

    ObjectGuid replyTo;
    if (!reply.empty())
    {
        if (sRandomPlayerbotMgr.IsRandomBot(bot))
            replyTo = leaderGuid;
        else if (Player* master = botAI->GetMaster())
            replyTo = master->GetGUID();
    }

    return PlayerbotWorldThreadProcessor::instance().QueueOperation(std::make_unique<AcceptInvitationOperation>(
        bot->GetGUID(), leaderGuid, group->GetGUID(), session->GetCreateTime(), replyTo, std::move(reply)));
}
}  // namespace

bool AcceptInvitationAction::Execute(Event event)
{
    WorldPacket const& packet = event.getPacket();
    if (packet.GetOpcode() == SMSG_GROUP_INVITE && (packet.empty() || !packet[0]))
        return false;

    return QueueAccept(bot, bot->GetGroupInvite(), botAI);
}

bool AcceptInvitationAction::QueueLfgAccept(PlayerbotAI* botAI, Player* requester, std::string reply)
{
    Group* invite = botAI->GetBot()->GetGroupInvite();
    if (!invite || (invite != requester->GetGroup() && invite != requester->GetOriginalGroup() &&
                    invite != requester->GetGroupInvite()))
        return false;

    return QueueAccept(botAI->GetBot(), invite, botAI, std::move(reply));
}
