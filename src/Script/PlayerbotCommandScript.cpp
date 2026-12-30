/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BattleGroundTactics.h"
#include "Chat.h"
#include "ChatCommandTags.h"
#include "GuildTaskMgr.h"
#include "MapMgr.h"
#include "PerfMonitor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotMgr.h"
#include "PlayerbotsDatabase.h"
#include "QuestPoiZGeometryWorker.h"
#include "RandomPlayerbotMgr.h"
#include "ScriptMgr.h"
#include "StringConvert.h"
#include "Tokenize.h"
#include "TravelNode.h"
#include "WorldSession.h"
#include <mutex>
#include <shared_mutex>
#include <sstream>

using namespace Acore::ChatCommands;

class playerbots_commandscript : public CommandScript
{
public:
    playerbots_commandscript() : CommandScript("playerbots_commandscript") {}

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable playerbotsDebugCommandTable = {
            {"bg", HandleDebugBGCommand, SEC_GAMEMASTER, Console::Yes},
            {"zone", HandleDebugZoneCommand, SEC_GAMEMASTER, Console::No},
        };

        static ChatCommandTable playerbotsAccountCommandTable = {
            {"setKey", HandleSetSecurityKeyCommand, SEC_PLAYER, Console::No},
            {"link", HandleLinkAccountCommand, SEC_PLAYER, Console::No},
            {"linkedAccounts", HandleViewLinkedAccountsCommand, SEC_PLAYER, Console::No},
            {"unlink", HandleUnlinkAccountCommand, SEC_PLAYER, Console::No},
        };

        static ChatCommandTable playerbotsTravelCommandTable = {
            {"generatenode", HandleGenerateTravelNodesCommand, SEC_GAMEMASTER, Console::Yes},
            {"testpath", HandleTestTravelPathCommand, SEC_GAMEMASTER, Console::Yes},
            {"linkreport", HandleTravelLinkReportCommand, SEC_GAMEMASTER, Console::Yes},
        };

        static ChatCommandTable playerbotsPoiZCommandTable = {
            {"geom", HandleQuestPoiZGeomCommand, SEC_GAMEMASTER, Console::Yes},
            {"worker", HandleQuestPoiZWorkerCommand, SEC_GAMEMASTER, Console::Yes},
        };

        static ChatCommandTable playerbotsCommandTable = {
            {"bot", HandlePlayerbotCommand, SEC_PLAYER, Console::No},
            {"exec", HandleExecCommand, SEC_GAMEMASTER, Console::Yes},
            {"inspect", HandleInspectCommand, SEC_GAMEMASTER, Console::Yes},
            {"gtask", HandleGuildTaskCommand, SEC_GAMEMASTER, Console::Yes},
            {"pmon", HandlePerfMonCommand, SEC_GAMEMASTER, Console::Yes},
            {"rndbot", HandleRandomPlayerbotCommand, SEC_GAMEMASTER, Console::Yes},
            {"travel", playerbotsTravelCommandTable},
            {"poiz", playerbotsPoiZCommandTable},
            {"debug", playerbotsDebugCommandTable},
            {"account", playerbotsAccountCommandTable},
        };

        static ChatCommandTable commandTable = {
            {"playerbots", playerbotsCommandTable},
        };

        return commandTable;
    }

    static bool HandlePlayerbotCommand(ChatHandler* handler, char const* args)
    {
        return PlayerbotMgr::HandlePlayerbotMgrCommand(handler, args);
    }

    // Sends its own error so the core does not append its generic help text.
    static PlayerbotAI* GetOnlineBotAI(ChatHandler* handler, PlayerIdentifier const& target)
    {
        Player* player = target.GetConnectedPlayer();
        PlayerbotAI* botAI = player ? PlayerbotsMgr::instance().GetPlayerbotAI(player) : nullptr;
        if (!botAI)
            handler->SendErrorMessage("{} is not an online bot", target.GetName());
        return botAI;
    }

    // From the console or SOAP there is no player object to send the command, so the bot sends it to itself.
    // The bot's security check always lets a bot command itself.
    static bool HandleExecCommand(ChatHandler* handler, PlayerIdentifier target, Tail command)
    {
        PlayerbotAI* botAI = GetOnlineBotAI(handler, target);
        if (!botAI)
            return false;

        if (command.empty())
        {
            handler->SendErrorMessage("Usage: .playerbots exec <bot> <command> (state-changing commands; "
                                      "query replies go to the bot's master - use inspect)");
            return false;
        }

        Player* from = handler->GetSession() ? handler->GetSession()->GetPlayer() : botAI->GetBot();
        botAI->HandleCommand(CHAT_MSG_WHISPER, std::string(command), from);
        handler->PSendSysMessage("{}: '{}' sent", target.GetName(), std::string(command));
        return true;
    }

    static bool HandleInspectCommand(ChatHandler* handler, PlayerIdentifier target, Tail command)
    {
        PlayerbotAI* botAI = GetOnlineBotAI(handler, target);
        if (!botAI)
            return false;

        if (command.empty())
        {
            handler->SendErrorMessage("Usage: .playerbots inspect <bot> <query> (state, position, tpos, "
                                      "movement, target, hp, strategy, action, values, travel, budget)");
            return false;
        }

        std::string const result = botAI->HandleRemoteCommand(std::string(command));
        handler->PSendSysMessage("{}: {}", target.GetName(), result.empty() ? "<empty>" : result);
        return true;
    }

    static bool HandleRandomPlayerbotCommand(ChatHandler* handler, char const* args)
    {
        return RandomPlayerbotMgr::HandlePlayerbotConsoleCommand(handler, args);
    }

    static bool HandleGuildTaskCommand(ChatHandler* handler, char const* args)
    {
        return GuildTaskMgr::HandleConsoleCommand(handler, args);
    }

    static bool HandlePerfMonCommand(ChatHandler* /*handler*/, char const* args)
    {
        if (!strcmp(args, "reset"))
        {
            sPerfMonitor.Reset();
            return true;
        }

        if (!strcmp(args, "tick"))
        {
            sPerfMonitor.PrintStats(true, false);
            sPerfMonitor.DumpJson(true);
            return true;
        }

        if (!strcmp(args, "stack"))
        {
            sPerfMonitor.PrintStats(false, true);
            sPerfMonitor.DumpJson(false);
            return true;
        }

        if (!strcmp(args, "toggle"))
        {
            sPlayerbotAIConfig.PerfMonEnabled = !sPlayerbotAIConfig.PerfMonEnabled;
            if (sPlayerbotAIConfig.PerfMonEnabled)
                LOG_INFO("playerbots", "Performance monitor enabled");
            else
                LOG_INFO("playerbots", "Performance monitor disabled");
            return true;
        }

        sPerfMonitor.PrintStats();
        sPerfMonitor.DumpJson(false);
        return true;
    }

    static TravelNode* FindTravelNodeById(uint32 id)
    {
        QueryResult result = PlayerbotsDatabase.Query(
            Acore::StringFormat("SELECT map_id, x, y, z FROM playerbots_travelnode WHERE id = {}", id));
        if (!result)
            return nullptr;

        Field* fields = result->Fetch();
        WorldPosition const pos(fields[0].Get<uint32>(), fields[1].Get<float>(), fields[2].Get<float>(),
                                fields[3].Get<float>());
        return sTravelNodeMap.getNode(pos, nullptr, 0.5f);
    }

    static bool HandleTestTravelPathCommand(ChatHandler* handler, char const* args)
    {
        std::vector<std::string_view> const tokens = Acore::Tokenize(args ? args : "", ' ', false);
        if (tokens.size() != 2)
        {
            handler->PSendSysMessage("Usage: .playerbots travel testpath <fromNodeId|here> <toNodeId>");
            return true;
        }

        std::shared_lock<std::shared_timed_mutex> lock(sTravelNodeMap.m_nMapMtx);

        Optional<uint32> const toId = Acore::StringTo<uint32>(tokens[1]);
        TravelNode* to = toId ? FindTravelNodeById(*toId) : nullptr;
        if (!to)
        {
            handler->PSendSysMessage("There is no loaded travel node with the id {}.", std::string(tokens[1]));
            return true;
        }

        TravelNode* from = nullptr;
        WorldPosition fromPos;
        if (tokens[0] == "here")
        {
            Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
            if (!player)
            {
                handler->PSendSysMessage("Use 'here' only from a character in the game.");
                return true;
            }

            fromPos = WorldPosition(player);
        }
        else
        {
            Optional<uint32> const fromId = Acore::StringTo<uint32>(tokens[0]);
            from = fromId ? FindTravelNodeById(*fromId) : nullptr;
            if (!from)
            {
                handler->PSendSysMessage("There is no loaded travel node with the id {}.", std::string(tokens[0]));
                return true;
            }
        }

        for (std::string const& line : sTravelNodeMap.DescribeLinkProbe(from, fromPos, to))
            handler->PSendSysMessage("{}", line);

        return true;
    }

    static bool HandleTravelLinkReportCommand(ChatHandler* handler, char const* /*args*/)
    {
        if (!sPlayerbotAIConfig.HasLog("linkfail.csv"))
        {
            handler->PSendSysMessage("Add linkfail.csv to Playerbots.AllowedLogFiles, then do the command again.");
            return true;
        }

        std::shared_lock<std::shared_timed_mutex> lock(sTravelNodeMap.m_nMapMtx);
        uint32 const rows = sTravelNodeMap.WriteLinkFailReport();
        handler->PSendSysMessage(
            "The server wrote {} node(s) to linkfail.csv. The attempt counts are only from the last generation "
            "since the server started.",
            rows);
        return true;
    }

    static bool HandleGenerateTravelNodesCommand(ChatHandler* handler, char const* /*args*/)
    {
        if (!sPlayerbotAIConfig.EnableTravelNodes)
        {
            handler->PSendSysMessage(
                "Travel node generation refused: Playerbots.EnableTravelNodes is disabled, so the "
                "node store was never loaded and generating now would overwrite it.");
            return true;
        }

        handler->PSendSysMessage(
            "Regenerating travel node paths (all maps)... The world thread is blocked until this finishes.");
        LOG_INFO("playerbots", "Manual travel node regeneration started via console command.");
        {
            std::unique_lock<std::shared_timed_mutex> lock(sTravelNodeMap.m_nMapMtx);
            sTravelNodeMap.generateAll();
        }
        handler->PSendSysMessage("Travel node regeneration complete. Paths saved to database.");
        return true;
    }

    static bool HandleQuestPoiZGeomCommand(ChatHandler* handler, char const* args)
    {
        std::istringstream in(args ? args : "");
        std::string requestPath, responsePath;
        if (!(in >> requestPath >> responsePath))
        {
            handler->PSendSysMessage("Usage: .playerbots poiz geom <request.txt> <response.txt>");
            return false;
        }

        bool const ok = QuestPoiZGeometryWorker::Instance().ProcessFile(requestPath, responsePath);
        handler->PSendSysMessage("Quest POI Z geometry batch {} -> {}", ok ? "done" : "failed", requestPath);
        return ok;
    }

    static bool HandleQuestPoiZWorkerCommand(ChatHandler* handler, char const* args)
    {
        std::istringstream in(args ? args : "");
        std::string dir;
        if (!(in >> dir))
        {
            handler->PSendSysMessage(
                "Usage: .playerbots poiz worker <dir> | stop (watches <dir>/request.txt -> response.txt)");
            return false;
        }

        if (dir == "stop")
        {
            QuestPoiZGeometryWorker::Instance().Stop();
            handler->PSendSysMessage("Quest POI Z geometry worker stopped.");
            return true;
        }

        bool const ok = QuestPoiZGeometryWorker::Instance().StartFileWorker(dir);
        handler->PSendSysMessage("Quest POI Z geometry worker {} on {}", ok ? "started" : "failed", dir);
        return ok;
    }

    static bool HandleDebugBGCommand(ChatHandler* handler, char const* args)
    {
        return BGTactics::HandleConsoleCommand(handler, args);
    }

    // SHOWPATH_PATH_DISPLAY_ID must be a creature display ID. A spell-visual ID can make the markers invisible.
    static constexpr uint32 SHOWPATH_NODE_CREATURE = 15897;
    static constexpr uint32 SHOWPATH_PATH_CREATURE = 15631;
    static constexpr uint32 SHOWPATH_PATH_DISPLAY_ID = 0;       // 0 = the default model
    static constexpr uint32 SHOWPATH_DESPAWN_MS = 60000;

    static bool HandleDebugZoneCommand(ChatHandler* handler, char const* args)
    {
        Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!player)
        {
            handler->PSendSysMessage("Command requires an in-game player.");
            return false;
        }

        if (!args || !*args)
        {
            handler->PSendSysMessage("usage: .playerbots debug zone showpath=all|node|path");
            return false;
        }

        char* cmd = strtok(const_cast<char*>(args), " ");
        bool showNodes = false;
        bool showLinks = false;
        if (cmd && strcmp(cmd, "showpath=all") == 0)
        {
            showNodes = true;
            showLinks = true;
        }
        else if (cmd && strcmp(cmd, "showpath=node") == 0)
        {
            showNodes = true;
            showLinks = false;
        }
        else if (cmd && strcmp(cmd, "showpath=path") == 0)
        {
            showNodes = false;
            showLinks = true;
        }
        else
        {
            handler->PSendSysMessage("usage: .playerbots debug zone showpath=all|node|path");
            return false;
        }

        uint32 zoneId = player->GetZoneId();
        uint32 const phaseMask = player->GetPhaseMask();
        uint32 const mapId = player->GetMapId();

        std::shared_lock<std::shared_timed_mutex> guard(sTravelNodeMap.m_nMapMtx, std::try_to_lock);
        if (!guard.owns_lock())
        {
            handler->PSendSysMessage("Travel node map is being reloaded, try again later.");
            return true;
        }

        std::vector<TravelNode*> nodes;
        for (TravelNode* n : sTravelNodeMap.getNodes())
        {
            if (!n)
                continue;
            WorldPosition* pos = n->getPosition();
            if (!pos || pos->GetMapId() != mapId)
                continue;
            uint32 const nodeZone = sMapMgr->GetZoneId(phaseMask, mapId,
                                                       pos->GetPositionX(),
                                                       pos->GetPositionY(),
                                                       pos->GetPositionZ());
            if (nodeZone != zoneId)
                continue;
            nodes.push_back(n);
        }
        if (nodes.empty())
        {
            handler->PSendSysMessage("No travel nodes registered in zone {} (is the travel node system loaded?)",
                                     zoneId);
            return true;
        }

        // Node markers: one anchor at each travel node position.
        uint32 nodesPlaced = 0;
        if (showNodes)
        {
            for (TravelNode* node : nodes)
            {
                if (!node)
                    continue;
                WorldPosition* pos = node->getPosition();
                if (!pos || pos->GetMapId() != player->GetMapId())
                    continue;
                Creature* wp = player->SummonCreature(SHOWPATH_NODE_CREATURE,
                                                      pos->GetPositionX(), pos->GetPositionY(),
                                                      pos->GetPositionZ(), 0,
                                                      TEMPSUMMON_TIMED_DESPAWN, SHOWPATH_DESPAWN_MS);
                if (wp)
                {
                    wp->SetOwnerGUID(player->GetGUID());
                    ++nodesPlaced;
                }
            }
        }

        if (!showLinks)
        {
            handler->PSendSysMessage("Showing {} travel nodes in zone {} (60s)", nodesPlaced, zoneId);
            return true;
        }

        // Do not filter the destination node by zone. Some zones (Teldrassil) link only to adjacent zones.
        constexpr uint32 MAX_PATH_MARKERS = 500;
        uint32 pathPlaced = 0;
        uint32 linksDrawn = 0;
        bool capped = false;
        for (TravelNode* node : nodes)
        {
            if (!node)
                continue;
            auto* links = node->getLinks();
            if (!links)
                continue;
            for (auto const& kv : *links)
            {
                TravelNode* dst = kv.first;
                TravelNodePath* path = kv.second;
                if (!dst || !path)
                    continue;
                if (path->getPathType() != TravelNodePathType::walk)
                    continue;
                ++linksDrawn;
                for (WorldPosition const& wpPos : path->GetPath())
                {
                    if (wpPos.GetMapId() != player->GetMapId())
                        continue;
                    if (pathPlaced >= MAX_PATH_MARKERS)
                    {
                        capped = true;
                        break;
                    }
                    Creature* mk = player->SummonCreature(SHOWPATH_PATH_CREATURE,
                                                          wpPos.GetPositionX(),
                                                          wpPos.GetPositionY(), wpPos.GetPositionZ(),
                                                          0, TEMPSUMMON_TIMED_DESPAWN,
                                                          SHOWPATH_DESPAWN_MS);
                    if (mk)
                    {
                        mk->SetOwnerGUID(player->GetGUID());
                        if (SHOWPATH_PATH_DISPLAY_ID)
                            mk->SetDisplayId(SHOWPATH_PATH_DISPLAY_ID);
                        ++pathPlaced;
                    }
                }
                if (capped)
                    break;
            }
            if (capped)
                break;
        }

        handler->PSendSysMessage("Showing {} nodes + {} path waypoints across {} walk links in zone {}{} (60s)",
                                 nodesPlaced, pathPlaced, linksDrawn, zoneId,
                                 capped ? " — capped at 500 path markers" : "");
        return true;
    }

    static bool HandleSetSecurityKeyCommand(ChatHandler* handler, char const* args)
    {
        if (!args || !*args)
        {
            handler->PSendSysMessage("Usage: .playerbots account setKey <securityKey>");
            return false;
        }

        Player* player = handler->GetSession()->GetPlayer();
        std::string key = args;

        PlayerbotMgr* mgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);
        if (mgr)
        {
            mgr->HandleSetSecurityKeyCommand(player, key);
            return true;
        }
        else
        {
            handler->PSendSysMessage("PlayerbotMgr instance not found.");
            return false;
        }
    }

    static bool HandleLinkAccountCommand(ChatHandler* handler, char const* args)
    {
        if (!args || !*args)
            return false;

        char* accountName = strtok((char*)args, " ");
        char* key = strtok(nullptr, " ");

        if (!accountName || !key)
        {
            handler->PSendSysMessage("Usage: .playerbots account link <accountName> <securityKey>");
            return false;
        }

        Player* player = handler->GetSession()->GetPlayer();

        PlayerbotMgr* mgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);
        if (mgr)
        {
            mgr->HandleLinkAccountCommand(player, accountName, key);
            return true;
        }
        else
        {
            handler->PSendSysMessage("PlayerbotMgr instance not found.");
            return false;
        }
    }

    static bool HandleViewLinkedAccountsCommand(ChatHandler* handler, char const* /*args*/)
    {
        Player* player = handler->GetSession()->GetPlayer();

        PlayerbotMgr* mgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);
        if (mgr)
        {
            mgr->HandleViewLinkedAccountsCommand(player);
            return true;
        }
        else
        {
            handler->PSendSysMessage("PlayerbotMgr instance not found.");
            return false;
        }
    }

    static bool HandleUnlinkAccountCommand(ChatHandler* handler, char const* args)
    {
        if (!args || !*args)
            return false;

        char* accountName = strtok((char*)args, " ");
        if (!accountName)
        {
            handler->PSendSysMessage("Usage: .playerbots account unlink <accountName>");
            return false;
        }

        Player* player = handler->GetSession()->GetPlayer();

        PlayerbotMgr* mgr = PlayerbotsMgr::instance().GetPlayerbotMgr(player);
        if (mgr)
        {
            mgr->HandleUnlinkAccountCommand(player, accountName);
            return true;
        }
        else
        {
            handler->PSendSysMessage("PlayerbotMgr instance not found.");
            return false;
        }
    }
};

void AddPlayerbotsCommandscripts() { new playerbots_commandscript(); }
