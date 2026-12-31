/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PlayerbotRepository.h"
#include "PlayerbotsDatabase.h"
#include "AiObjectContext.h"

void PlayerbotRepository::Load(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ObjectGuid::LowType guid = bot->GetGUID().GetCounter();

    PlayerbotsDatabasePreparedStatement* stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_DB_STORE);
    stmt->SetData(0, guid);
    if (PreparedQueryResult result = PlayerbotsDatabase.Query(stmt))
    {
        std::vector<std::string> values;
        // Keep battleground strategies when selfbot is turned on in a battleground.
        bool const inBattleground = bot->InBattleground();
        do
        {
            Field* fields = result->Fetch();
            std::string const key = fields[0].Get<std::string>();
            std::string const value = fields[1].Get<std::string>();

            if (key == "value")
                values.push_back(value);
            else if (key == "co" && !inBattleground)
            {
                botAI->ClearStrategies(BOT_STATE_COMBAT);
                botAI->ChangeStrategy("+chat", BOT_STATE_COMBAT);
                botAI->ChangeStrategy(value, BOT_STATE_COMBAT);
            }
            else if (key == "nc" && !inBattleground)
            {
                botAI->ClearStrategies(BOT_STATE_NON_COMBAT);
                botAI->ChangeStrategy("+chat", BOT_STATE_NON_COMBAT);
                botAI->ChangeStrategy(value, BOT_STATE_NON_COMBAT);
            }
            else if (key == "dead")
                botAI->ChangeStrategy(value, BOT_STATE_DEAD);
        } while (result->NextRow());

        botAI->GetAiObjectContext()->GetUntypedValue("outfit list");

        botAI->GetAiObjectContext()->Load(values);
    }
}

void PlayerbotRepository::Save(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ObjectGuid::LowType guid = bot->GetGUID().GetCounter();

    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();
    // Battleground strategies do not replace saved strategies, which are restored after the bot leaves.
    bool const inBattleground = bot->InBattleground();

    PlayerbotsDatabasePreparedStatement* deleteStatement = PlayerbotsDatabase.GetPreparedStatement(
        inBattleground ? PLAYERBOTS_DEL_DB_STORE_KEEP_STRATEGIES : PLAYERBOTS_DEL_DB_STORE);
    deleteStatement->SetData(0, guid);
    trans->Append(deleteStatement);

    std::vector<std::string> data = botAI->GetAiObjectContext()->Save();
    for (std::vector<std::string>::iterator i = data.begin(); i != data.end(); ++i)
    {
        SaveValue(trans, guid, "value", *i);
    }

    if (!inBattleground)
    {
        SaveValue(trans, guid, "co", FormatStrategies("co", botAI->GetStrategies(BOT_STATE_COMBAT)));
        SaveValue(trans, guid, "nc", FormatStrategies("nc", botAI->GetStrategies(BOT_STATE_NON_COMBAT)));
    }
    SaveValue(trans, guid, "dead", FormatStrategies("dead", botAI->GetStrategies(BOT_STATE_DEAD)));

    PlayerbotsDatabase.DirectCommitTransaction(trans);
}

std::string const PlayerbotRepository::FormatStrategies(std::string const /*type*/, std::vector<std::string> strategies)
{
    std::ostringstream out;
    for (std::vector<std::string>::iterator i = strategies.begin(); i != strategies.end(); ++i)
        out << "+" << (*i).c_str() << ",";

    std::string const res = out.str();
    return res.substr(0, res.size() - 1);
}

void PlayerbotRepository::Reset(PlayerbotAI* botAI)
{
    ObjectGuid::LowType guid = botAI->GetBot()->GetGUID().GetCounter();

    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();

    PlayerbotsDatabasePreparedStatement* deleteStatement =
        PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_DB_STORE);
    deleteStatement->SetData(0, guid);
    trans->Append(deleteStatement);

    // Only the outfit command changes outfits, so a reset keeps them.
    if (UntypedValue* outfits = botAI->GetAiObjectContext()->GetUntypedValue("outfit list"))
    {
        std::string const data = outfits->Save();
        if (!data.empty())
            SaveValue(trans, guid, "value", "outfit list>" + data);
    }

    PlayerbotsDatabase.DirectCommitTransaction(trans);
}

void PlayerbotRepository::SaveValue(PlayerbotsDatabaseTransaction trans, uint32 guid, std::string const key,
                                    std::string const value)
{
    PlayerbotsDatabasePreparedStatement* stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_DB_STORE);
    stmt->SetData(0, guid);
    stmt->SetData(1, key);
    stmt->SetData(2, value);
    trans->Append(stmt);
}
