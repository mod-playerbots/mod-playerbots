/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "CharacterCache.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "Player.h"
#include "Playerbots.h"
#include "ScriptMgr.h"

namespace
{
    static Player* FindOnlineBotByGuid(ObjectGuid guid)
    {
        Player* player = ObjectAccessor::FindConnectedPlayer(guid);
        return player && player->GetSession()->IsHeadless() ? player : nullptr;
    }

    // a bot's master is not always the player whose manager holds it
    static PlayerbotHolder* FindHolder(ObjectGuid botGuid)
    {
        if (sRandomPlayerbotMgr.GetPlayerBot(botGuid))
            return &sRandomPlayerbotMgr;

        std::shared_lock<std::shared_mutex> lock(*HashMapHolder<Player>::GetLock());
        for (auto const& [guid, player] : ObjectAccessor::GetPlayers())
        {
            PlayerbotMgr* mgr = GET_PLAYERBOT_MGR(player);
            if (mgr && mgr->GetPlayerBot(botGuid))
                return mgr;
        }

        return nullptr;
    }

    static void ForceLogoutBot(Player* bot)
    {
        ObjectGuid const guid = bot->GetGUID();
        if (PlayerbotHolder* holder = FindHolder(guid))
        {
            holder->LogoutPlayerBot(guid);
            return;
        }

        // no manager holds the bot until its OnBotLogin has run
        WorldSession* botSession = bot->GetSession();
        botSession->LogoutPlayer(true);
        delete botSession;
    }
}

class PlayerbotsSecureLoginServerScript : public ServerScript
{
public:
    PlayerbotsSecureLoginServerScript()
        : ServerScript("PlayerbotsSecureLoginServerScript", { SERVERHOOK_CAN_PACKET_RECEIVE }) {}

    bool CanPacketReceive(WorldSession* session, WorldPacket const& packet) override
    {
        if (packet.GetOpcode() != CMSG_PLAYER_LOGIN)
            return true;

        WorldPacket pkt(packet);
        ObjectGuid loginGuid;
        pkt >> loginGuid;

        if (!sPlayerbotAIConfig.Enabled || !loginGuid ||
            sCharacterCache->GetCharacterAccountIdByGuid(loginGuid) != session->GetAccountId())
            return true;

        PlayerbotHolder::AbandonPendingLogin(loginGuid);

        if (Player* bot = FindOnlineBotByGuid(loginGuid))
            ForceLogoutBot(bot);

        return true;
    }
};

void AddPlayerbotsSecureLoginScripts()
{
    new PlayerbotsSecureLoginServerScript();
}
